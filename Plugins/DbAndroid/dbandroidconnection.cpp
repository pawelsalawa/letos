#include "dbandroidconnection.h"
#include "adbmanager.h"
#include "services/notifymanager.h"
#include <QDebug>

bool DbAndroidConnection::connectToAndroid(const DbAndroidUrl& url)
{
    return connectToAndroid(url, QDeadlineTimer(AdbManager::CONNECTION_TIMEOUT_MS));
}

bool DbAndroidConnection::connectToAndroid(const DbAndroidUrl& url, const QDeadlineTimer& deadline)
{
    const bool connected = connectInternal(url, deadline);
    if (!connected && deadline.hasExpired())
        notifyError(tr("Connection to Android timed out after %1 seconds.").arg(AdbManager::CONNECTION_TIMEOUT_MS / 1000));

    return connected;
}

QByteArray DbAndroidConnection::convertBlob(const QString& value)
{
    if (!value.startsWith("X'", Qt::CaseInsensitive) || !value.endsWith("'"))
    {
        qCritical() << "Invalid BLOB value from Android. Doesn't match BLOB pattern:" << value;
        return QByteArray();
    }

    return QByteArray::fromHex(value.mid(2, value.length() - 3).toLatin1());
}

