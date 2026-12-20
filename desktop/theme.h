#pragma once

#include <QDBusVariant>
#include <QObject>
#include <QPalette>
#include <QSettings>

class ThemeController : public QObject
{
	Q_OBJECT
public:
	enum Mode { System, Light, Dark };
	Q_ENUM(Mode)

	explicit ThemeController(QObject *parent = nullptr);
	Mode mode() const { return m_mode; }
	void setMode(Mode mode);
	void setDesktopColorScheme(uint scheme);

signals:
	void modeChanged(Mode mode);

protected:
	bool eventFilter(QObject *object, QEvent *event) override;

private slots:
	void portalChanged(const QString &group, const QString &key, const QDBusVariant &value);

private:
	void apply();
	QSettings m_settings;
	QPalette m_systemPalette;
	QPalette m_appliedPalette;
	Mode m_mode = System;
	uint m_desktopScheme = 0;
};
