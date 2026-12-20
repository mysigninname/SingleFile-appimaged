#include "theme.h"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QEvent>

namespace {
QPalette explicitPalette(bool dark)
{
	const QColor background = dark ? QColor(45, 45, 45) : QColor(239, 239, 239);
	const QColor foreground = dark ? QColor(235, 235, 235) : QColor(25, 25, 25);
	QPalette palette(background);
	palette.setColor(QPalette::Window, background);
	palette.setColor(QPalette::WindowText, foreground);
	palette.setColor(QPalette::Base, dark ? QColor(30, 30, 30) : QColor(255, 255, 255));
	palette.setColor(QPalette::AlternateBase, dark ? QColor(40, 40, 40) : QColor(245, 245, 245));
	palette.setColor(QPalette::Text, foreground);
	palette.setColor(QPalette::Button, background);
	palette.setColor(QPalette::ButtonText, foreground);
	palette.setColor(QPalette::ToolTipBase, background);
	palette.setColor(QPalette::ToolTipText, foreground);
	palette.setColor(QPalette::Highlight, QColor(35, 100, 190));
	palette.setColor(QPalette::HighlightedText, Qt::white);
	palette.setColor(QPalette::Link, dark ? QColor(120, 180, 255) : QColor(0, 80, 170));
	for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
		palette.setColor(QPalette::Disabled, role, dark ? QColor(140, 140, 140) : QColor(115, 115, 115));
	}
	return palette;
}
}

ThemeController::ThemeController(QObject *parent)
	: QObject(parent), m_systemPalette(QApplication::palette())
{
	bool ok;
	const int stored = m_settings.value("appearance/mode", int(System)).toInt(&ok);
	if (ok && stored >= System && stored <= Dark) {
		m_mode = Mode(stored);
	} else {
		qWarning("Invalid saved appearance preference; using System.");
	}
	apply();
	qApp->installEventFilter(this);
	auto bus = QDBusConnection::sessionBus();
	if (!bus.isConnected()) {
		qInfo("Desktop appearance portal unavailable; using the Qt platform palette for System mode.");
		return;
	}
	if (!bus.connect("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
		"org.freedesktop.portal.Settings", "SettingChanged", this,
		SLOT(portalChanged(QString,QString,QDBusVariant)))) {
		qWarning("Could not subscribe to desktop appearance changes.");
	}
	auto message = QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop",
		"/org/freedesktop/portal/desktop", "org.freedesktop.portal.Settings", "Read");
	message << "org.freedesktop.appearance" << "color-scheme";
	auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message), this);
	connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
		QDBusPendingReply<QDBusVariant> reply = *watcher;
		if (reply.isError()) {
			qInfo("Desktop appearance portal unavailable: %s. Using the Qt platform palette.", qPrintable(reply.error().message()));
		} else {
			bool valid;
			const uint scheme = reply.value().variant().toUInt(&valid);
			if (valid) {
				setDesktopColorScheme(scheme);
			} else {
				qWarning("The desktop portal returned an invalid color scheme.");
			}
		}
		watcher->deleteLater();
	});
}

void ThemeController::setMode(Mode mode)
{
	if (mode < System || mode > Dark) {
		qWarning("Invalid appearance mode.");
		return;
	}
	m_mode = mode;
	m_settings.setValue("appearance/mode", int(mode));
	m_settings.sync();
	if (m_settings.status() != QSettings::NoError) {
		qWarning("Could not persist the appearance preference.");
	}
	apply();
	emit modeChanged(mode);
}

void ThemeController::setDesktopColorScheme(uint scheme)
{
	if (scheme > 2) {
		qWarning("Unsupported desktop color scheme: %u", scheme);
		return;
	}
	m_desktopScheme = scheme;
	apply();
}

void ThemeController::portalChanged(const QString &group, const QString &key, const QDBusVariant &value)
{
	if (group == "org.freedesktop.appearance" && key == "color-scheme") {
		bool valid;
		const uint scheme = value.variant().toUInt(&valid);
		if (valid) {
			setDesktopColorScheme(scheme);
		} else {
			qWarning("The desktop portal returned an invalid color scheme.");
		}
	}
}

bool ThemeController::eventFilter(QObject *object, QEvent *event)
{
	if (event->type() == QEvent::ApplicationPaletteChange && QApplication::palette() != m_appliedPalette) {
		m_systemPalette = QApplication::palette();
		apply();
	}
	return QObject::eventFilter(object, event);
}

void ThemeController::apply()
{
	const bool dark = m_mode == Dark || (m_mode == System && m_desktopScheme == 1);
	const bool explicitMode = m_mode != System || m_desktopScheme != 0;
	m_appliedPalette = explicitMode ? explicitPalette(dark) : m_systemPalette;
	if (QApplication::palette() != m_appliedPalette) {
		QApplication::setPalette(m_appliedPalette);
	}
}
