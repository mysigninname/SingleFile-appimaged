#pragma once

#include <QWebEnginePage>

class BrowserPage : public QWebEnginePage
{
	Q_OBJECT
public:
	BrowserPage(QWebEngineProfile *profile, QObject *parent);
	void setSaving(bool saving) { m_saving = saving; }

signals:
	void navigationBlocked(const QUrl &url);

protected:
	bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool mainFrame) override;
	QWebEnginePage *createWindow(WebWindowType type) override;

private:
	bool m_saving = false;
};
