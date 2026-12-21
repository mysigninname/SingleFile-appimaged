#pragma once

#include <QDialog>
#include <QJsonObject>

class QCheckBox;
class QDialogButtonBox;
class QSettings;

struct CaptureOption {
	const char *key;
	const char *label;
	bool defaultValue;
};

const QList<CaptureOption> &captureOptions();
QJsonObject loadCaptureOptions(QSettings &settings);

class CaptureOptionsDialog : public QDialog
{
	Q_OBJECT
public:
	explicit CaptureOptionsDialog(QWidget *parent = nullptr);

private:
	void save();
	QList<QCheckBox *> m_checkboxes;
	QDialogButtonBox *m_buttons;
};
