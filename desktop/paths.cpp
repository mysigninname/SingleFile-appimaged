#include "paths.h"

QUrl navigationUrl(const QString &text)
{
	const QString input = text.trimmed();
	QUrl url = QUrl::fromUserInput(input);
	if (url.scheme() == "http" && !input.startsWith("http:", Qt::CaseInsensitive)) {
		url.setScheme("https");
	}
	if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty()
		|| (url.scheme() != "http" && url.scheme() != "https")) {
		return {};
	}
	return url;
}

QString archiveFilename(const QString &title, const QDateTime &date)
{
	QString name = title.trimmed();
	for (QChar &character : name) {
		if (character.unicode() < 32 || character.unicode() == 127
			|| QStringLiteral("<>:\"/\\|?*").contains(character)) {
			character = '_';
		}
	}
	while (name.endsWith('.') || name.endsWith(' ')) {
		name.chop(1);
	}
	if (name.isEmpty()) {
		name = "Untitled";
	}
	while (name.toUtf8().size() > 180) {
		const bool surrogatePair = name.size() > 1 && name.back().isLowSurrogate()
			&& name.at(name.size() - 2).isHighSurrogate();
		name.chop(surrogatePair ? 2 : 1);
	}
	return name + ' ' + date.toUTC().toString("yyyy-MM-ddTHH-mm-ss-zzz") + ".html";
}
