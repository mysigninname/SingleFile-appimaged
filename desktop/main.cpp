#include "mainwindow.h"
#include "singleinstance.h"

#include <QApplication>
#include <QFileInfo>
#include <QDir>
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
	SingleInstance instance(directory, QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation));
	const auto result = instance.start();
	if (result == SingleInstance::Secondary) {
		return 0;
	}
	if (result == SingleInstance::Error) {
		qCritical("%s", qPrintable(instance.errorString()));
		return 1;
	}
	MainWindow window;
	QObject::connect(&instance, &SingleInstance::activated, &window, [&] {
		window.showNormal();
		window.raise();
		window.activateWindow();
	});
	window.show();
	return application.exec();
}
