#pragma once

#include <QMainWindow>
#include <QTimer>

class QAction;
class QCloseEvent;
class QLineEdit;
class QSystemTrayIcon;
class QWebEngineView;
class QWebEngineProfile;
class BrowserPage;
class CaptureBridge;

class MainWindow : public QMainWindow
{
	Q_OBJECT
public:
	explicit MainWindow(QWidget *parent = nullptr);
	~MainWindow() override;
	QWebEngineView *browser() const { return m_browser; }
	bool isSaving() const { return m_saving; }
	void navigate(const QString &value);
	void savePage(const QString &filename = {});

signals:
	void saved(const QString &filename);
	void errorOccurred(const QString &message);

protected:
	void closeEvent(QCloseEvent *event) override;

private:
	void updateActions();
	void showBrowser();
	void openPath(const QString &filename);
	void fail(const QString &message);
	void finishCapture(const QString &content, const QString &error);
	void resetCapture();

	QWebEngineProfile *m_profile;
	QWebEngineView *m_browser;
	BrowserPage *m_page;
	CaptureBridge *m_capture;
	QLineEdit *m_address;
	QSystemTrayIcon *m_tray = nullptr;
	QAction *m_save;
	QAction *m_back;
	QAction *m_forward;
	QAction *m_reload;
	QAction *m_go;
	QAction *m_openLast;
	QTimer m_timeout;
	bool m_saving = false;
	bool m_loading = false;
	bool m_quitting = false;
	QString m_outputDirectory;
	QString m_targetFile;
	QString m_lastSaved;
};
