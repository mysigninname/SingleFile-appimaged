#include "mainwindow.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QStandardPaths>

int main(int argc, char **argv)
{
	Q_INIT_RESOURCE(resources);
	const QString executable = QFileInfo(QString::fromLocal8Bit(argv[0])).absoluteFilePath();
	const QDir bundle(qEnvironmentVariable("SHARUN_DIR", QFileInfo(executable).absolutePath() + "/.."));
	if (bundle.exists("share/qt6/resources")) {
		qputenv("QTWEBENGINEPROCESS_PATH", bundle.filePath("bin/QtWebEngineProcess").toUtf8());
		qputenv("QTWEBENGINE_RESOURCES_PATH", bundle.filePath("share/qt6/resources").toUtf8());
		qputenv("QTWEBENGINE_LOCALES_PATH", bundle.filePath("share/qt6/translations/qtwebengine_locales").toUtf8());
		QCoreApplication::addLibraryPath(bundle.filePath("shared/lib/qt6/plugins"));
	}
	QApplication application(argc, argv);
	application.setApplicationName("SingleFile Desktop");
	application.setOrganizationName("SingleFile");
	application.setWindowIcon(QIcon(":/singlefile/icon.png"));
	const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
	if (!QDir().mkpath(directory)) {
		qCritical("Could not create the application data directory.");
		return 1;
	}
	const QString socketName = directory + "/instance";
	QLockFile lock(directory + "/instance.lock");
	if (!lock.tryLock()) {
		QLocalSocket socket;
		socket.connectToServer(socketName);
		if (!socket.waitForConnected(3000)) {
			qCritical("Another instance is active but could not be contacted.");
			return 1;
		}
		socket.write("show");
		socket.waitForBytesWritten(3000);
		return 0;
	}
	QLocalServer server;
	QLocalServer::removeServer(socketName);
	if (!server.listen(socketName)) {
		qCritical("Could not start the single-instance server: %s", qPrintable(server.errorString()));
		return 1;
	}
	MainWindow window;
	QObject::connect(&server, &QLocalServer::newConnection, &window, [&] {
		while (server.hasPendingConnections()) {
			auto *socket = server.nextPendingConnection();
			window.showNormal();
			window.raise();
			window.activateWindow();
			socket->disconnectFromServer();
			socket->deleteLater();
		}
	});
	window.show();
	return application.exec();
}
