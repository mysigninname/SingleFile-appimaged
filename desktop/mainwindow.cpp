#include "mainwindow.h"
#include "browserpage.h"
#include "capturebridge.h"
#include "captureoptions.h"
#include "paths.h"
#include "theme.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QSystemTrayIcon>
#include <QToolBar>
#include <QUuid>
#include <QWebChannel>
#include <QWebEngineDownloadRequest>
#include <QWebEngineHistory>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineView>

namespace {
QString resourceText(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly)) {
		qFatal("Could not open required resource: %s", qPrintable(path));
	}
	return QString::fromUtf8(file.readAll());
}
}

MainWindow::MainWindow(QWidget *parent)
	: QMainWindow(parent),
	  m_profile(new QWebEngineProfile("SingleFile", this)),
	  m_browser(new QWebEngineView(this)),
	  m_page(new BrowserPage(m_profile, m_browser)),
	  m_capture(new CaptureBridge(m_profile, m_page)),
	  m_address(new QLineEdit(this)),
	  m_outputDirectory(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation))
{
	Q_INIT_RESOURCE(resources);
	setWindowTitle("SingleFile");
	setWindowIcon(QIcon(":/singlefile/icon.png"));
	resize(1200, 850);
	m_profile->setPersistentCookiesPolicy(QWebEngineProfile::AllowPersistentCookies);
	m_browser->setPage(m_page);
	setCentralWidget(m_browser);
	auto *channel = new QWebChannel(m_page);
	channel->registerObject("capture", m_capture);
	m_page->setWebChannel(channel, QWebEngineScript::ApplicationWorld);

	auto *toolbar = addToolBar("Browser");
	toolbar->setMovable(false);
	m_back = toolbar->addAction("Back", m_browser, &QWebEngineView::back);
	m_forward = toolbar->addAction("Forward", m_browser, &QWebEngineView::forward);
	m_reload = toolbar->addAction("Reload", m_browser, &QWebEngineView::reload);
	m_address->setPlaceholderText("https://example.com");
	m_address->setAccessibleName("Website URL");
	toolbar->addWidget(m_address);
	m_go = toolbar->addAction("Go", this, [this] { navigate(m_address->text()); });
	connect(m_address, &QLineEdit::returnPressed, this, [this] { navigate(m_address->text()); });
	m_save = toolbar->addAction("Save page...", this, [this] { savePage(); });
	m_save->setShortcuts({QKeySequence::Save, QKeySequence("Ctrl+Shift+Y")});
	m_browser->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_browser, &QWidget::customContextMenuRequested, this, [this](const QPoint &position) {
		auto *menu = m_browser->createStandardContextMenu();
		menu->removeAction(m_page->action(QWebEnginePage::SavePage));
		menu->addSeparator();
		menu->addAction(m_save);
		menu->exec(m_browser->mapToGlobal(position));
		delete menu;
	});
	auto *folder = toolbar->addAction("Output folder", this, [this] { openPath(m_outputDirectory); });
	auto *fileMenu = menuBar()->addMenu("File");
	fileMenu->addAction(m_save);
	fileMenu->addAction(folder);
	m_openLast = fileMenu->addAction("Open last saved page", this, [this] { openPath(m_lastSaved); });
	fileMenu->addSeparator();
	auto *options = fileMenu->addAction("Capture options...", this, [this] {
		CaptureOptionsDialog dialog(this);
		dialog.exec();
	});
	fileMenu->addSeparator();
	auto *quit = fileMenu->addAction("Quit", this, [this] {
		m_quitting = true;
		qApp->quit();
	});
	quit->setShortcut(QKeySequence::Quit);
	auto *theme = new ThemeController(this);
	auto *appearance = menuBar()->addMenu("Appearance");
	auto *themeActions = new QActionGroup(this);
	for (const auto mode : {ThemeController::System, ThemeController::Light, ThemeController::Dark}) {
		const QString label = mode == ThemeController::System ? "System" : mode == ThemeController::Light ? "Light" : "Dark";
		auto *action = appearance->addAction(label);
		action->setCheckable(true);
		action->setChecked(theme->mode() == mode);
		themeActions->addAction(action);
		connect(action, &QAction::triggered, theme, [theme, mode] { theme->setMode(mode); });
		connect(theme, &ThemeController::modeChanged, action, [action, mode](ThemeController::Mode selected) {
			action->setChecked(selected == mode);
		});
	}

	if (QSystemTrayIcon::isSystemTrayAvailable()) {
		m_tray = new QSystemTrayIcon(windowIcon(), this);
		auto *trayMenu = new QMenu(this);
		trayMenu->addAction("Show browser", this, &MainWindow::showBrowser);
		trayMenu->addAction("Hide browser", this, &QWidget::hide);
		trayMenu->addSeparator();
		trayMenu->addAction(m_save);
		trayMenu->addAction(m_openLast);
		trayMenu->addAction(folder);
		trayMenu->addAction(options);
		trayMenu->addMenu(appearance);
		trayMenu->addSeparator();
		trayMenu->addAction(quit);
		m_tray->setContextMenu(trayMenu);
		m_tray->setToolTip("SingleFile");
		connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
			if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
				showBrowser();
			}
		});
		m_tray->show();
		toolbar->addAction("Hide to tray", this, &QWidget::hide);
	}
	statusBar()->showMessage(m_tray ? "Enter a URL, browse, then save the page."
		: "Enter a URL, browse, then save the page. No system tray detected; closing will quit.");

	connect(m_browser, &QWebEngineView::urlChanged, this, [this](const QUrl &url) {
		m_address->setText(url.toString());
		updateActions();
	});
	connect(m_browser, &QWebEngineView::loadStarted, this, [this] {
		m_loading = true;
		updateActions();
	});
	connect(m_browser, &QWebEngineView::loadFinished, this, [this](bool ok) {
		m_loading = false;
		updateActions();
		if (!ok) {
			fail("The page could not be loaded.");
		}
	});
	connect(m_page, &BrowserPage::navigationBlocked, this, [this] {
		fail(m_saving ? "Wait until saving has finished before navigating." : "Only HTTP and HTTPS pages can be opened.");
	});
	connect(m_page, &QWebEnginePage::renderProcessTerminated, this,
		[this](QWebEnginePage::RenderProcessTerminationStatus, int) {
			if (m_saving) {
				resetCapture();
			}
			fail("The browser process stopped. Reload the page.");
		});
	connect(m_capture, &CaptureBridge::completed, this, &MainWindow::finishCapture);
	m_timeout.setSingleShot(true);
	connect(&m_timeout, &QTimer::timeout, this, [this] {
		resetCapture();
		fail("Saving timed out. The page may contain inaccessible resources.");
	});
	connect(m_profile, &QWebEngineProfile::downloadRequested, this, [this](QWebEngineDownloadRequest *download) {
		const QString filename = QFileDialog::getSaveFileName(this, "Download file",
			m_outputDirectory + '/' + download->downloadFileName());
		if (filename.isEmpty()) {
			download->cancel();
			return;
		}
		download->setDownloadDirectory(QFileInfo(filename).absolutePath());
		download->setDownloadFileName(QFileInfo(filename).fileName());
		connect(download, &QWebEngineDownloadRequest::stateChanged, this,
			[this, download](QWebEngineDownloadRequest::DownloadState state) {
				if (state == QWebEngineDownloadRequest::DownloadCompleted) {
					statusBar()->showMessage("Download completed.");
				} else if (state == QWebEngineDownloadRequest::DownloadInterrupted) {
					fail(download->interruptReasonString());
				}
			});
		download->accept();
	});
	updateActions();
}

MainWindow::~MainWindow()
{
	delete m_browser;
	delete m_profile;
}

void MainWindow::navigate(const QString &value)
{
	if (m_saving) {
		fail("Wait until saving has finished before navigating.");
		return;
	}
	const QUrl url = navigationUrl(value);
	if (url.isEmpty()) {
		fail("Enter an HTTP or HTTPS URL without embedded credentials.");
		return;
	}
	m_browser->load(url);
}

void MainWindow::savePage(const QString &filename)
{
	if (m_saving || m_loading || navigationUrl(m_browser->url().toString()).isEmpty()
		|| m_browser->url().isEmpty()) {
		fail("Load an HTTP or HTTPS page before saving.");
		return;
	}
	m_saving = true;
	m_page->setSaving(true);
	updateActions();
	m_targetFile = filename;
	if (m_targetFile.isEmpty()) {
		showBrowser();
		m_targetFile = QFileDialog::getSaveFileName(this, "Save page",
			m_outputDirectory + '/' + archiveFilename(m_browser->title()), "HTML page (*.html)");
	}
	if (m_targetFile.isEmpty()) {
		resetCapture();
		statusBar()->showMessage("Save canceled.");
		return;
	}
	const QString token = QUuid::createUuid().toString(QUuid::WithoutBraces);
	m_capture->begin(token);
	m_timeout.start(120000);
	statusBar()->showMessage("Saving page...");
	const QByteArray tokenJson = QJsonDocument(QJsonArray{token}).toJson(QJsonDocument::Compact);
	QSettings settings;
	settings.sync();
	if (settings.status() != QSettings::NoError) {
		resetCapture();
		fail("Could not read capture options.");
		return;
	}
	const QByteArray optionsJson = QJsonDocument(loadCaptureOptions(settings)).toJson(QJsonDocument::Compact);
	QString script = resourceText(":/singlefile/capture.js");
	script.replace("CAPTURE_TOKEN", QString::fromUtf8(tokenJson.mid(1, tokenJson.size() - 2)));
	script.replace("CAPTURE_OPTIONS", QString::fromUtf8(optionsJson));
	m_page->runJavaScript(resourceText(":/singlefile/core.js") + '\n'
		+ resourceText(":/qtwebchannel/qwebchannel.js") + '\n' + script, QWebEngineScript::ApplicationWorld);
}

void MainWindow::finishCapture(const QString &content, const QString &error)
{
	if (!m_saving) {
		return;
	}
	const QString filename = m_targetFile;
	resetCapture();
	if (!error.isEmpty() || content.isEmpty()) {
		fail(error.isEmpty() ? "SingleFile returned an empty archive." : error);
		return;
	}
	QSaveFile file(filename);
	const QByteArray bytes = content.toUtf8();
	if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
		fail("Could not save the archive: " + file.errorString());
		return;
	}
	m_lastSaved = filename;
	m_outputDirectory = QFileInfo(filename).absolutePath();
	updateActions();
	statusBar()->showMessage("Saved: " + filename);
	emit saved(filename);
}

void MainWindow::resetCapture()
{
	m_timeout.stop();
	m_saving = false;
	m_page->setSaving(false);
	m_capture->end();
	m_targetFile.clear();
	updateActions();
}

void MainWindow::updateActions()
{
	m_save->setEnabled(!m_saving && !m_loading && !navigationUrl(m_browser->url().toString()).isEmpty());
	m_back->setEnabled(!m_saving && m_browser->history()->canGoBack());
	m_forward->setEnabled(!m_saving && m_browser->history()->canGoForward());
	m_reload->setEnabled(!m_saving && !m_browser->url().isEmpty());
	m_go->setEnabled(!m_saving);
	m_address->setEnabled(!m_saving);
	m_openLast->setEnabled(!m_lastSaved.isEmpty());
	if (m_tray) {
		m_tray->setToolTip(m_saving ? "SingleFile - Saving page" : "SingleFile");
	}
}

void MainWindow::showBrowser()
{
	showNormal();
	raise();
	activateWindow();
}

void MainWindow::openPath(const QString &filename)
{
	if (filename.isEmpty() || !QDesktopServices::openUrl(QUrl::fromLocalFile(filename))) {
		fail("Could not open the requested file or folder.");
	}
}

void MainWindow::fail(const QString &message)
{
	qWarning("%s", qPrintable(message));
	statusBar()->showMessage("Error: " + message);
	emit errorOccurred(message);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
	if (!m_quitting && m_tray && QSystemTrayIcon::isSystemTrayAvailable()) {
		hide();
		event->ignore();
	} else {
		event->accept();
	}
}
