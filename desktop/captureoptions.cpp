#include "captureoptions.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

const QList<CaptureOption> &captureOptions()
{
	static const QList<CaptureOption> options = {
		{"removeHiddenElements", "Remove hidden elements", true},
		{"removeUnusedStyles", "Remove unused styles", true},
		{"removeUnusedFonts", "Remove unused fonts", true},
		{"removeAlternativeImages", "Remove alternative images", true},
		{"removeAlternativeFonts", "Remove alternative fonts", true},
		{"removeAlternativeMedias", "Remove alternative media", true},
		{"blockScripts", "Block scripts in the saved page", true},
		{"blockAudios", "Block audio resources", true},
		{"blockVideos", "Block video resources", true},
		{"compressHTML", "Compress HTML", true},
		{"loadDeferredContent", "Load deferred content before saving", true}
	};
	return options;
}

QJsonObject loadCaptureOptions(QSettings &settings)
{
	QJsonObject result;
	for (const auto &option : captureOptions()) {
		result.insert(option.key, settings.value(QString("capture/") + option.key, option.defaultValue).toBool());
	}
	result.insert("loadDeferredContentMaxIdleTime", 1500);
	result.insert("filenameTemplate", "{page-title}.html");
	return result;
}

CaptureOptionsDialog::CaptureOptionsDialog(QWidget *parent)
	: QDialog(parent), m_buttons(new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this))
{
	setWindowTitle("Capture options");
	auto *layout = new QVBoxLayout(this);
	auto *description = new QLabel("These options apply to future page saves. Disabling script blocking can allow saved pages to run scripts.", this);
	description->setWordWrap(true);
	layout->addWidget(description);
	QSettings settings;
	const QJsonObject values = loadCaptureOptions(settings);
	for (const auto &option : captureOptions()) {
		auto *checkbox = new QCheckBox(QString::fromUtf8(option.label), this);
		checkbox->setObjectName(option.key);
		checkbox->setChecked(values.value(option.key).toBool());
		layout->addWidget(checkbox);
		m_checkboxes.append(checkbox);
	}
	auto *restore = m_buttons->addButton("Restore defaults", QDialogButtonBox::ResetRole);
	connect(restore, &QPushButton::clicked, this, [this] {
		for (qsizetype i = 0; i < m_checkboxes.size(); ++i) {
			m_checkboxes.at(i)->setChecked(captureOptions().at(i).defaultValue);
		}
	});
	connect(m_buttons, &QDialogButtonBox::accepted, this, &CaptureOptionsDialog::save);
	connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	layout->addWidget(m_buttons);
}

void CaptureOptionsDialog::save()
{
	QSettings settings;
	for (qsizetype i = 0; i < m_checkboxes.size(); ++i) {
		settings.setValue(QString("capture/") + captureOptions().at(i).key, m_checkboxes.at(i)->isChecked());
	}
	settings.sync();
	if (settings.status() != QSettings::NoError) {
		QMessageBox::critical(this, "Capture options", "Could not save capture options.");
		return;
	}
	accept();
}
