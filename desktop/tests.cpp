#include "mainwindow.h"
#include "captureoptions.h"
#include "paths.h"
#include "singleinstance.h"
#include "theme.h"

#include <QFile>
#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QHostAddress>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QSignalSpy>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QWebEnginePage>
#include <QWebEngineView>

namespace {
QVariant evaluate(QWebEnginePage *page, const QString &script)
{
	QVariant result;
	bool complete = false;
	page->runJavaScript(script, [&](const QVariant &value) {
		result = value;
		complete = true;
	});
	QElapsedTimer timer;
	timer.start();
	while (!complete && timer.elapsed() < 10000) {
		QTest::qWait(10);
	}
	return result;
}
}

class DesktopTests : public QObject
{
	Q_OBJECT
private slots:
	void captureOptionsPersistOnlyOnSave()
	{
		QSettings settings;
		settings.remove("capture");
		{
			CaptureOptionsDialog dialog;
			auto *hidden = dialog.findChild<QCheckBox *>("removeHiddenElements");
			QVERIFY(hidden);
			QVERIFY(hidden->isChecked());
			hidden->setChecked(false);
			dialog.reject();
		}
		QVERIFY(loadCaptureOptions(settings).value("removeHiddenElements").toBool());
		{
			CaptureOptionsDialog dialog;
			dialog.findChild<QCheckBox *>("removeHiddenElements")->setChecked(false);
			auto *buttons = dialog.findChild<QDialogButtonBox *>();
			QVERIFY(buttons);
			buttons->button(QDialogButtonBox::Save)->click();
			QCOMPARE(dialog.result(), int(QDialog::Accepted));
		}
		{
			CaptureOptionsDialog dialog;
			QVERIFY(!dialog.findChild<QCheckBox *>("removeHiddenElements")->isChecked());
			auto *buttons = dialog.findChild<QDialogButtonBox *>();
			QPushButton *restore = nullptr;
			for (auto *button : buttons->buttons()) {
				if (buttons->buttonRole(button) == QDialogButtonBox::ResetRole) {
					restore = qobject_cast<QPushButton *>(button);
				}
			}
			QVERIFY(restore);
			restore->click();
			QVERIFY(dialog.findChild<QCheckBox *>("removeHiddenElements")->isChecked());
			buttons->button(QDialogButtonBox::Save)->click();
		}
		QVERIFY(loadCaptureOptions(settings).value("removeHiddenElements").toBool());
		settings.remove("capture");
	}

	void singleInstanceHandlesLongProfilesAndFallback()
	{
		QTemporaryDir directory;
		QVERIFY(directory.isValid());
		const QString profile = directory.filePath(QString(100, 'p'));
		const QString runtime = directory.path();
		QVERIFY(QFile::encodeName(profile + "/instance").size() > 107);
		{
			SingleInstance first(profile, runtime);
			QCOMPARE(first.start(), SingleInstance::Primary);
			QSignalSpy activations(&first, &SingleInstance::activated);
			SingleInstance second(profile, runtime);
			QCOMPARE(second.start(), SingleInstance::Secondary);
			QTRY_COMPARE_WITH_TIMEOUT(activations.size(), 1, 3000);
			SingleInstance different(directory.filePath("different"), runtime);
			QCOMPARE(different.start(), SingleInstance::Primary);
		}
		{
			const QString longRuntime = directory.filePath(QString(110, 'r'));
			SingleInstance first(profile, longRuntime);
			QCOMPARE(first.start(), SingleInstance::Primary);
			QSignalSpy activations(&first, &SingleInstance::activated);
			SingleInstance second(profile, longRuntime);
			QCOMPARE(second.start(), SingleInstance::Secondary);
			QTRY_COMPARE_WITH_TIMEOUT(activations.size(), 1, 3000);
		}
		SingleInstance missing({}, runtime);
		QCOMPARE(missing.start(), SingleInstance::Error);
	}

	void packagedStartupWithPortableHome()
	{
		const QString executable = qEnvironmentVariable("SINGLEFILE_TEST_BIN");
		if (executable.isEmpty()) {
			QSKIP("Set SINGLEFILE_TEST_BIN to an extracted AppImage's AppRun to run the packaged startup check.");
		}
		QTemporaryDir directory;
		QVERIFY(directory.isValid());
		const QString home = directory.filePath(QString(100, 'h') + ".AppImage.home");
		QVERIFY(QDir().mkpath(home));
		QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
		environment.insert("HOME", home);
		environment.remove("XDG_DATA_HOME");
		environment.remove("XDG_CONFIG_HOME");
		QProcess primary;
		primary.setProcessChannelMode(QProcess::MergedChannels);
		primary.setProcessEnvironment(environment);
		primary.start(executable);
		QVERIFY2(primary.waitForStarted(10000), qPrintable(primary.errorString()));
		QTest::qWait(3000);
		QVERIFY2(primary.state() == QProcess::Running, primary.readAll().constData());
		QProcess secondary;
		secondary.setProcessChannelMode(QProcess::MergedChannels);
		secondary.setProcessEnvironment(environment);
		secondary.start(executable);
		QVERIFY2(secondary.waitForFinished(10000), qPrintable(secondary.errorString()));
		QVERIFY2(secondary.exitCode() == 0, secondary.readAll().constData());
		QVERIFY(primary.state() == QProcess::Running);
		primary.terminate();
		QVERIFY(primary.waitForFinished(10000));
	}

	void themesRememberChoiceAndFollowDesktop()
	{
		const QPalette original = QApplication::palette();
		QSettings settings;
		settings.clear();
		{
			ThemeController theme;
			QCOMPARE(theme.mode(), ThemeController::System);
			theme.setDesktopColorScheme(1);
			QVERIFY(QApplication::palette().color(QPalette::Window).lightness() < 80);
			QVERIFY(QApplication::palette().color(QPalette::WindowText).lightness() > 200);
			theme.setMode(ThemeController::Light);
			QVERIFY(QApplication::palette().color(QPalette::Window).lightness() > 200);
			theme.setDesktopColorScheme(1);
			QVERIFY(QApplication::palette().color(QPalette::Window).lightness() > 200);
			theme.setMode(ThemeController::Dark);
			theme.setDesktopColorScheme(2);
			QVERIFY(QApplication::palette().color(QPalette::Window).lightness() < 80);
			theme.setMode(ThemeController::System);
			QVERIFY(QApplication::palette().color(QPalette::Window).lightness() > 200);
			theme.setDesktopColorScheme(1);
			QVERIFY(QApplication::palette().color(QPalette::Window).lightness() < 80);
			theme.setMode(ThemeController::Dark);
		}
		QApplication::setPalette(original);
		{
			ThemeController restored;
			QCOMPARE(restored.mode(), ThemeController::Dark);
			QVERIFY(QApplication::palette().color(QPalette::Window).lightness() < 80);
			restored.setMode(ThemeController::System);
			restored.setDesktopColorScheme(0);
			QCOMPARE(QApplication::palette(), original);
			QPalette desktop = original;
			desktop.setColor(QPalette::Window, QColor(220, 225, 230));
			QApplication::setPalette(desktop);
			QCOMPARE(QApplication::palette().color(QPalette::Window), QColor(220, 225, 230));
			restored.setMode(ThemeController::Dark);
			QApplication::setPalette(original);
			QVERIFY(QApplication::palette().color(QPalette::Window).lightness() < 80);
			restored.setMode(ThemeController::System);
			QCOMPARE(QApplication::palette(), original);
		}
		settings.clear();
		QApplication::setPalette(original);
	}

	void navigation()
	{
		QCOMPARE(navigationUrl("example.com/path"), QUrl("https://example.com/path"));
		QCOMPARE(navigationUrl("https://example.com/"), QUrl("https://example.com/"));
		for (const auto &url : {"file:///etc/passwd", "javascript:alert(1)", "data:text/html,hi",
			"https://user:password@example.com", ""}) {
			QVERIFY(navigationUrl(QString::fromLatin1(url)).isEmpty());
		}
	}

	void filenames()
	{
		const QDateTime date = QDateTime::fromString("2026-01-01T00:00:00Z", Qt::ISODate);
		const QString filename = archiveFilename("../a\\b:?<test>", date);
		QVERIFY(!filename.contains('/'));
		QVERIFY(!filename.contains('\\'));
		QVERIFY(!filename.contains(':'));
		QVERIFY(filename.endsWith(".html"));
		QVERIFY(archiveFilename("...", date).startsWith("Untitled "));
		QVERIFY(archiveFilename(QString::fromUtf8("\xf0\x9f\x98\x80").repeated(300), date).toUtf8().size() <= 255);
	}

	void saveAndRenderOffline()
	{
		QTemporaryDir directory;
		QVERIFY(directory.isValid());
		QTcpServer server;
		QVERIFY(server.listen(QHostAddress::AnyIPv4));
		connect(&server, &QTcpServer::newConnection, &server, [&server] {
			while (server.hasPendingConnections()) {
				auto *socket = server.nextPendingConnection();
				connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
				connect(socket, &QTcpSocket::readyRead, socket, [socket, &server] {
					QByteArray request = socket->property("request").toByteArray() + socket->readAll();
					if (!request.contains("\r\n\r\n")) {
						socket->setProperty("request", request);
						return;
					}
					QByteArray body;
					QByteArray type;
					if (request.startsWith("GET /style.css ")) {
						if (!request.contains("singlefile_test=authenticated")) {
							socket->write("HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
							socket->disconnectFromHost();
							return;
						}
						type = "text/css";
						body = "h1 { color: rgb(17, 34, 51); } .unused-capture-fixture { color: rgb(99, 88, 77); }";
					} else if (request.startsWith("GET /image.svg ")) {
						type = "image/svg+xml";
						body = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"40\" height=\"40\"><rect width=\"40\" height=\"40\" fill=\"red\"/></svg>";
					} else {
						type = "text/html";
						body = "<!doctype html><title>Qt archive test</title><link rel=\"stylesheet\" href=\"/style.css\"><h1>Saved from Qt WebEngine</h1><img src=\"http://localhost:"
							+ QByteArray::number(server.serverPort()) + "/image.svg\"><script>document.body.dataset.scriptRan='yes';</script>";
					}
					socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\nSet-Cookie: singlefile_test=authenticated; Path=/\r\nContent-Type: " + type
						+ "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
					socket->disconnectFromHost();
				});
			}
		});
		MainWindow window;
		window.show();
		QSignalSpy loaded(window.browser(), &QWebEngineView::loadFinished);
		QSignalSpy saved(&window, &MainWindow::saved);
		QSignalSpy errors(&window, &MainWindow::errorOccurred);
		window.navigate("http://127.0.0.1:" + QString::number(server.serverPort()) + '/');
		QVERIFY(loaded.wait(10000));
		QVERIFY(loaded.last().at(0).toBool());
		QCOMPARE(evaluate(window.browser()->page(), "typeof qt"), QVariant("undefined"));
		const QString filename = directory.filePath("saved.html");
		window.savePage(filename);
		QTRY_VERIFY_WITH_TIMEOUT(!window.isSaving(), 60000);
		QCOMPARE(errors.size(), 0);
		QCOMPARE(saved.size(), 1);
		QFile file(filename);
		QVERIFY(file.open(QIODevice::ReadOnly));
		const QByteArray content = file.readAll();
		QVERIFY(content.contains("Saved from Qt WebEngine"));
		QVERIFY(content.contains("data:image/svg+xml"));
		QVERIFY(!content.contains("document.body.dataset"));
		QVERIFY(!content.contains("unused-capture-fixture"));
		QSettings settings;
		settings.setValue("capture/blockScripts", false);
		settings.setValue("capture/removeUnusedStyles", false);
		settings.sync();
		window.savePage(directory.filePath("second.html"));
		QTRY_VERIFY_WITH_TIMEOUT(!window.isSaving(), 60000);
		QCOMPARE(saved.size(), 2);
		QFile second(directory.filePath("second.html"));
		QVERIFY(second.open(QIODevice::ReadOnly));
		const QByteArray secondContent = second.readAll();
		QVERIFY(secondContent.contains("document.body.dataset"));
		QVERIFY(secondContent.contains("unused-capture-fixture"));
		settings.remove("capture");
		window.savePage(directory.filePath("missing/saved.html"));
		QTRY_VERIFY_WITH_TIMEOUT(!window.isSaving(), 60000);
		QCOMPARE(errors.size(), 1);
		QCOMPARE(saved.size(), 2);
		server.close();

		QWebEngineView offline;
		offline.resize(1000, 700);
		offline.show();
		QSignalSpy offlineLoaded(&offline, &QWebEngineView::loadFinished);
		offline.load(QUrl::fromLocalFile(filename));
		QVERIFY(offlineLoaded.wait(10000));
		QVERIFY(offlineLoaded.last().at(0).toBool());
		QCOMPARE(evaluate(offline.page(), "document.querySelector('h1').textContent"), QVariant("Saved from Qt WebEngine"));
		QCOMPARE(evaluate(offline.page(), "getComputedStyle(document.querySelector('h1')).color"), QVariant("rgb(17, 34, 51)"));
		QCOMPARE(evaluate(offline.page(), "document.querySelector('img').naturalWidth").toInt(), 40);
		QCOMPARE(evaluate(offline.page(), "Array.from(document.scripts).some(script => script.textContent.trim())"), QVariant(false));
		const QString evidence = qEnvironmentVariable("SINGLEFILE_TEST_OUTPUT");
		if (!evidence.isEmpty()) {
			QVERIFY(QDir().mkpath(evidence));
			QVERIFY(QFile::copy(filename, evidence + "/saved.html"));
			QVERIFY(offline.grab().save(evidence + "/saved.png"));
		}
	}

	void saveWithoutPageReportsError()
	{
		MainWindow window;
		QSignalSpy errors(&window, &MainWindow::errorOccurred);
		window.savePage("unused.html");
		QCOMPARE(errors.size(), 1);
		QVERIFY(!window.isSaving());
	}
};

int main(int argc, char **argv)
{
	QApplication application(argc, argv);
	QCoreApplication::setApplicationName("SingleFile Desktop Test");
	QCoreApplication::setOrganizationName("SingleFile Test");
	QTemporaryDir settings;
	if (!settings.isValid()) {
		qCritical("Could not create the test settings directory.");
		return 1;
	}
	QSettings::setDefaultFormat(QSettings::IniFormat);
	QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
	QStandardPaths::setTestModeEnabled(true);
	DesktopTests tests;
	return QTest::qExec(&tests, argc, argv);
}

#include "tests.moc"
