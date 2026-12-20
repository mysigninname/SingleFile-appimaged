#pragma once

#include <QLocalServer>
#include <QLockFile>
#include <QObject>

class SingleInstance : public QObject
{
	Q_OBJECT
public:
	enum Result { Primary, Secondary, Error };

	explicit SingleInstance(const QString &profileDirectory, const QString &runtimeDirectory, QObject *parent = nullptr);
	Result start();
	QString errorString() const { return m_error; }

signals:
	void activated();

private:
	QString m_profileDirectory;
	QString m_runtimeDirectory;
	QString m_error;
	QLockFile m_lock;
	QLocalServer m_server;
};
