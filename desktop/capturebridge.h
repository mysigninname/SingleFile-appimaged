#pragma once

#include <QNetworkAccessManager>
#include <QNetworkCookieJar>
#include <QSet>
#include <QVariantMap>

class QWebEngineProfile;

class CaptureBridge : public QObject
{
	Q_OBJECT
public:
	explicit CaptureBridge(QWebEngineProfile *profile, QObject *parent = nullptr);
	void begin(const QString &token);
	void end();

	Q_INVOKABLE void fetch(const QString &token, int id, const QString &url);
	Q_INVOKABLE void complete(const QString &token, const QString &content, const QString &error);

signals:
	void resourceReady(int id, int status, const QVariantMap &headers, const QString &data, const QString &error);
	void completed(const QString &content, const QString &error);

private:
	QNetworkAccessManager m_network;
	QString m_userAgent;
	QString m_token;
	QSet<int> m_pending;
};
