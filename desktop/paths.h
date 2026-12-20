#pragma once

#include <QDateTime>
#include <QUrl>

QUrl navigationUrl(const QString &text);
QString archiveFilename(const QString &title, const QDateTime &date = QDateTime::currentDateTimeUtc());
