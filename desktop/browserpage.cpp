#include "browserpage.h"

BrowserPage::BrowserPage(QWebEngineProfile *profile, QObject *parent)
	: QWebEnginePage(profile, parent)
{
	connect(this, &QWebEnginePage::featurePermissionRequested, this,
		[this](const QUrl &origin, Feature feature) {
			setFeaturePermission(origin, feature, PermissionDeniedByUser);
		});
}

bool BrowserPage::acceptNavigationRequest(const QUrl &url, NavigationType, bool mainFrame)
{
	const bool http = url.scheme() == "http" || url.scheme() == "https";
	const bool safeFrame = !mainFrame && (url.scheme() == "data" || url.scheme() == "about" || url.scheme() == "blob");
	if ((!mainFrame || !m_saving) && (http || safeFrame || url == QUrl("about:blank"))) {
		return true;
	}
	emit navigationBlocked(url);
	return false;
}

QWebEnginePage *BrowserPage::createWindow(WebWindowType)
{
	return this;
}
