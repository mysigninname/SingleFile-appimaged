#include "singleinstance.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QLocalSocket>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

SingleInstance::SingleInstance(const QString &profileDirectory, const QString &runtimeDirectory, QObject *parent)
	: QObject(parent),
	  m_profileDirectory(profileDirectory.isEmpty() ? QString() : QDir::cleanPath(profileDirectory)),
	  m_runtimeDirectory(runtimeDirectory),
	  m_lock(m_profileDirectory + "/instance.lock")
{
	connect(&m_server, &QLocalServer::newConnection, this, [this] {
		while (m_server.hasPendingConnections()) {
			auto *socket = m_server.nextPendingConnection();
			emit activated();
			socket->disconnectFromServer();
			socket->deleteLater();
		}
	});
}

SingleInstance::Result SingleInstance::start()
{
	if (m_profileDirectory.isEmpty() || !QDir().mkpath(m_profileDirectory)) {
		m_error = "Could not create the application data directory.";
		return Error;
	}
	const QByteArray hash = QCryptographicHash::hash(
		QFile::encodeName(QDir(m_profileDirectory).absolutePath()), QCryptographicHash::Sha256).toHex().left(32);
	const QString shortName = "singlefile-" + QString::fromLatin1(hash);
	QString socketName = QDir(m_runtimeDirectory).filePath(shortName);
	const bool abstract = m_runtimeDirectory.isEmpty()
		|| QFile::encodeName(socketName).size() >= int(sizeof(sockaddr_un::sun_path));
	if (abstract) {
		socketName = "singlefile-" + QString::number(getuid()) + '-' + QString::fromLatin1(hash);
		m_server.setSocketOptions(QLocalServer::AbstractNamespaceOption);
	} else {
		m_server.setSocketOptions(QLocalServer::UserAccessOption);
	}
	if (!m_lock.tryLock()) {
		if (m_lock.error() != QLockFile::LockFailedError) {
			m_error = "Could not lock the application data directory.";
			return Error;
		}
		QLocalSocket socket;
		if (abstract) {
			socket.setSocketOptions(QLocalSocket::AbstractNamespaceOption);
		}
		socket.connectToServer(socketName);
		if (!socket.waitForConnected(3000)) {
			m_error = "Another instance is active but could not be contacted: " + socket.errorString();
			return Error;
		}
		socket.disconnectFromServer();
		return Secondary;
	}
	if (!abstract) {
		QLocalServer::removeServer(socketName);
	}
	if (!m_server.listen(socketName)) {
		m_error = "Could not start the single-instance server: " + m_server.errorString();
		return Error;
	}
	return Primary;
}
