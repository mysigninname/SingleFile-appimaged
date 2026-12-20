#include "mainwindow.h"
#include "paths.h"
#include "theme.h"

#include <QFile>
#include <QApplication>
#include <QDir>
#include <QHostAddress>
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
						body = "h1 { color: rgb(17, 34, 51); }";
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
		window.savePage(directory.filePath("second.html"));
		QTRY_VERIFY_WITH_TIMEOUT(!window.isSaving(), 60000);
		QCOMPARE(saved.size(), 2);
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
