#include "capturebridge.h"

#include <QNetworkCookie>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QWebEngineCookieStore>
#include <QWebEngineProfile>

namespace {
class BrowserCookieJar : public QNetworkCookieJar
{
public:
	using QNetworkCookieJar::QNetworkCookieJar;
	void add(const QNetworkCookie &cookie)
	{
		auto cookies = allCookies();
		for (auto it = cookies.begin(); it != cookies.end();) {
			if (it->hasSameIdentifier(cookie)) {
				it = cookies.erase(it);
			} else {
				++it;
			}
		}
		cookies.append(cookie);
		setAllCookies(cookies);
	}
	void remove(const QNetworkCookie &cookie)
	{
		auto cookies = allCookies();
		for (auto it = cookies.begin(); it != cookies.end();) {
			if (it->hasSameIdentifier(cookie)) {
				it = cookies.erase(it);
			} else {
				++it;
			}
		}
		setAllCookies(cookies);
	}
};
}

CaptureBridge::CaptureBridge(QWebEngineProfile *profile, QObject *parent)
	: QObject(parent), m_userAgent(profile->httpUserAgent())
{
	auto *jar = new BrowserCookieJar(&m_network);
	m_network.setCookieJar(jar);
	connect(profile->cookieStore(), &QWebEngineCookieStore::cookieAdded, jar, &BrowserCookieJar::add);
	connect(profile->cookieStore(), &QWebEngineCookieStore::cookieRemoved, jar, &BrowserCookieJar::remove);
	profile->cookieStore()->loadAllCookies();
	m_network.setTransferTimeout(30000);
}

void CaptureBridge::begin(const QString &token)
{
	m_token = token;
}

void CaptureBridge::end()
{
	m_token.clear();
	m_pending.clear();
	for (auto *reply : m_network.findChildren<QNetworkReply *>()) {
		reply->abort();
	}
}

void CaptureBridge::fetch(const QString &token, int id, const QString &value)
{
	if (m_token.isEmpty() || token != m_token || m_pending.contains(id)) {
		return;
	}
	const QUrl url(value);
	if (!url.isValid() || !url.userInfo().isEmpty()
		|| (url.scheme() != "http" && url.scheme() != "https" && url.scheme() != "data")) {
		emit resourceReady(id, 0, {}, {}, "Unsupported resource URL.");
		return;
	}
	QNetworkRequest request(url);
	request.setHeader(QNetworkRequest::UserAgentHeader, m_userAgent);
	request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
	auto *reply = m_network.get(request);
	m_pending.insert(id);
	auto *timeout = new QTimer(reply);
	timeout->setSingleShot(true);
	connect(timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
	timeout->start(30000);
	connect(reply, &QNetworkReply::finished, this, [this, reply, token, id] {
		if (token == m_token) {
			m_pending.remove(id);
			QVariantMap headers;
			for (const auto &header : reply->rawHeaderPairs()) {
				headers.insert(QString::fromLatin1(header.first), QString::fromLatin1(header.second));
			}
			const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
			const QString error = reply->error() == QNetworkReply::NoError ? QString() : reply->errorString();
			emit resourceReady(id, status == 0 && error.isEmpty() ? 200 : status, headers,
				QString::fromLatin1(reply->readAll().toBase64()), error);
		}
		reply->deleteLater();
	});
}

void CaptureBridge::complete(const QString &token, const QString &content, const QString &error)
{
	if (!m_token.isEmpty() && token == m_token) {
		emit completed(content, error);
	}
}
