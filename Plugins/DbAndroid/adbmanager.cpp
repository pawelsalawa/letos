#include "adbmanager.h"
#include "dbandroid.h"
#include "common/utils.h"
#include <QFileInfo>
#include <QDir>
#include <QDebug>
#include <QTimer>
#include <QTemporaryFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#include <QtSystemDetection>
#else
#include <qsystemdetection.h>
#endif

AdbManager::AdbManager(DbAndroid* dbAndroidPlugin) :
    QObject(dbAndroidPlugin), plugin(dbAndroidPlugin)
{
    connect(&deviceScanWatcher, &QFutureWatcher<DeviceScan>::finished, this, &AdbManager::handleDeviceScanFinished);

    adbRunMonitor = new QTimer(this);
    connect(adbRunMonitor, &QTimer::timeout, this, &AdbManager::requestDeviceScan);
    adbRunMonitor->setInterval(1000);
    adbRunMonitor->start();
}

AdbManager::~AdbManager()
{
    adbRunMonitor->stop();
    deviceScanWatcher.waitForFinished();
}

QStringList AdbManager::getDevices() const
{
    QMutexLocker lock(&deviceListMutex);
    return currentDeviceList;
}

QList<AdbManager::Device> AdbManager::getDeviceDetails()
{
    return currentDeviceDetails;
}

bool AdbManager::isDeviceAvailable(const QString& device, const QDeadlineTimer& deadline)
{
    if (getDevices().contains(device))
        return true;

    QString state;
    return !device.isEmpty() && exec({"-s", device, "get-state"}, &state, nullptr, false, deadline) && state.trimmed() == "device";
}

QHash<QString, QPair<int, int>> AdbManager::getForwards(const QDeadlineTimer& deadline)
{
    QHash<QString, QPair<int, int>> forwards;
    QString stdOut;
    if (!exec(QStringList({"forward", "--list"}), &stdOut, nullptr, false, deadline))
        return forwards;

    QRegularExpression re("(.*)\\s+tcp:(\\d+)\\s+tcp:(\\d+)");
    QRegularExpressionMatch match;
    QPair<int, int> forward;
    QStringList lines = stdOut.split("\n");
    for (const QString& line : lines)
    {
        match = re.match(line);
        if (!match.hasMatch())
            continue;

        forward.first = match.captured(2).toInt();
        forward.second = match.captured(3).toInt();
        forwards[match.captured(1)] = forward;
    }

    return forwards;
}

int AdbManager::makeForwardFor(const QString& device, int targetPort, const QDeadlineTimer& deadline)
{
    static_qstring(portTpl, "tcp:%1");

    QHash<QString, QPair<int, int>> forwards = getForwards(deadline);
    if (forwards.contains(device) && forwards[device].second == targetPort)
        return forwards[device].first;

    int localPort = targetPort;
    QStringList args = QStringList({"-s", device, "forward"});
    args << portTpl.arg(localPort);
    args << portTpl.arg(targetPort);

    int tryCount = 0;
    QString stdOut;
    bool res;
    while (!(res = exec(args, &stdOut, nullptr, false, deadline)) && !deadline.hasExpired() && tryCount++ < 3)
    {
        localPort = rand(1025, 65000);
        args.replace(3, portTpl.arg(localPort));
    }

    if (!res)
        return -1;

    return localPort;
}

QString AdbManager::findAdb()
{
    const QDeadlineTimer deadline(CONNECTION_TIMEOUT_MS);
    QStringList candidates;
#ifdef Q_OS_WIN32
    candidates << "adb.exe";
#endif

#ifdef Q_OS_MACX
    candidates << (QDir::homePath() + "/Library/Android/sdk/platform-tools/adb");
#endif

#ifdef Q_OS_UNIX
    candidates << "adb" << "./adb";

    QProcess locate;
    locate.start("locate", QStringList({"adb"}));
    if (waitForProc(locate, deadline, true))
    {
        QFileInfo fi;
        QStringList locateLines = decode(locate.readAllStandardOutput()).split("\n");
        for (const QString& filePath : locateLines)
        {
            fi.setFile(filePath);
            if (fi.fileName() != "adb" || !fi.isReadable() || !fi.isExecutable())
                continue;

            candidates << filePath;
        }
    }
#endif

    QString fullPath;
    for (const QString& path : candidates)
    {
        fullPath = QDir::cleanPath(path);
        if (testAdb(fullPath, true, deadline))
            return fullPath;
    }

#ifdef Q_OS_WIN32
    if (testAdb("adb.exe", true, deadline))
        return "adb.exe";

    static_qstring(winAdbPath, "/../Android/sdk/platform-tools/adb.exe");
    for (const QString& path : QStandardPaths::standardLocations(QStandardPaths::AppLocalDataLocation))
    {
        fullPath = QDir::cleanPath(path + winAdbPath);
        if (testAdb(fullPath, true, deadline))
            return fullPath;
    }
#endif

    return QString();
}

bool AdbManager::testCurrentAdb()
{
    return testAdb(plugin->getCurrentAdb(), false);
}

bool AdbManager::testAdb(const QString& adbPath, bool quiet)
{
    return testAdb(adbPath, quiet, QDeadlineTimer(CONNECTION_TIMEOUT_MS));
}

bool AdbManager::testAdb(const QString& adbPath, bool quiet, const QDeadlineTimer& deadline)
{
    if (adbPath.isEmpty() || deadline.hasExpired())
        return false;

    QProcess adbApp;
    adbApp.start(adbPath, QStringList({"version"}));
    if (!waitForProc(adbApp, deadline, quiet))
        return false;

    QString verStr = decode(adbApp.readAllStandardOutput());
    bool res = verStr.startsWith("Android Debug Bridge", Qt::CaseInsensitive);
    if (!res && !quiet)
        qWarning() << "Adb binary correct, but its version string is incorrect:" << verStr;

    return res;
}

bool AdbManager::execBytes(const QStringList& arguments, QByteArray* stdOut, QByteArray* stdErr, bool forceSafe,
                           const QDeadlineTimer& deadline)
{
    if (deadline.hasExpired())
    {
        if (stdErr)
            *stdErr = encode(tr("Android Debug Bridge timed out after %1 seconds.").arg(CONNECTION_TIMEOUT_MS / 1000));
        return false;
    }

    if (!plugin->isAdbValid())
        return false;

    QProcess adbApp;
    adbApp.start(plugin->getCurrentAdb(), {"start-server"});
    if (!waitForProc(adbApp, deadline, false, stdErr))
        return false;

    QProcess proc;
    if (forceSafe || arguments.join(" ").size() > 800)
    {
        if (!execLongCommand(arguments, proc, stdErr, deadline))
            return false;
    }
    else
    {
        proc.start(plugin->getCurrentAdb(), arguments);
        if (!waitForProc(proc, deadline, false, stdErr))
            return false;
    }

    if (stdOut)
        *stdOut = proc.readAllStandardOutput();

    if (stdErr)
        *stdErr = proc.readAllStandardError();

    return true;
}

bool AdbManager::waitForProc(QProcess& proc, const QDeadlineTimer& deadline, bool quiet, QByteArray* stdErr)
{
    bool finished = proc.waitForFinished(static_cast<int>(deadline.remainingTime()));
    if (finished && proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0)
        return true;

    QString error;
    if (proc.error() == QProcess::Timedout)
    {
        proc.kill();
        proc.waitForFinished();
        error = tr("Android Debug Bridge timed out after %1 seconds.").arg(CONNECTION_TIMEOUT_MS / 1000);
    }
    else if (!finished || proc.exitStatus() == QProcess::CrashExit)
    {
        error = proc.errorString();
    }
    else
    {
        error = decode(proc.readAllStandardError()).trimmed();
        if (error.isEmpty())
            error = tr("Android Debug Bridge exited with code %1.").arg(proc.exitCode());
    }

    if (stdErr)
        *stdErr = encode(error);
    if (!quiet)
        qDebug() << error << proc.readAllStandardOutput();
    return false;
}

bool AdbManager::exec(const QStringList& arguments, QString* stdOut, QString* stdErr, bool forceSafe,
                      const QDeadlineTimer& deadline)
{
    QByteArray out;
    QByteArray err;
    bool res = execBytes(arguments, stdOut ? &out : nullptr, stdErr ? &err : nullptr, forceSafe, deadline);

    if (stdOut)
        *stdOut = decode(out);

    if (stdErr)
        *stdErr = decode(err);

    return res;
}

QByteArray AdbManager::encode(const QString& input)
{
    return input.toUtf8();
}

QString AdbManager::decode(const QByteArray& input)
{
    return QString::fromUtf8(input);
}

bool AdbManager::execLongCommand(const QStringList& arguments, QProcess& proc, QByteArray* stdErr, const QDeadlineTimer& deadline)
{
    // Take off initial arguments from ADB, store it to use with "push".
    QStringList primaryArguments;
    QStringList args = arguments;

    while (args.first() != "shell")
        primaryArguments << args.takeFirst();

    args.removeFirst(); // remove the shell itself

    // Escape remaining arguments for the script
    QString cmd = " '" + args.replaceInStrings("'", "'\\''").join("' '") + "'";

    // Now, the temporary file for the script
    QTemporaryFile tmpFile("Letos-XXXXXX.sh");
    if (!tmpFile.open())
    {
        if (stdErr)
            *stdErr = encode(QString("Could not create temporary file: %1 (%2)").arg(tmpFile.fileName(), tmpFile.errorString()));

        return false;
    }

    tmpFile.write(cmd.toUtf8());
    tmpFile.close();

    // Push the file
    args = primaryArguments;
    args << "push" << tmpFile.fileName() << "/data/local/tmp";
    proc.start(plugin->getCurrentAdb(), args);
    if (!waitForProc(proc, deadline, false, stdErr))
        return false;

    QString remoteFile = ("/data/local/tmp/" + QFileInfo(tmpFile.fileName()).fileName());

    // Execute the file
    args = primaryArguments;
    args << "shell" << "sh" << remoteFile;
    proc.start(plugin->getCurrentAdb(), args);
    if (!waitForProc(proc, deadline, false, stdErr))
        return false;

    // Delete the file from device
    args = primaryArguments;
    args << "shell" << "rm" << remoteFile;
    QProcess localProc;
    localProc.start(plugin->getCurrentAdb(), args);
    if (!waitForProc(localProc, deadline))
    {
        // Not a critical issue...
        qWarning() << "Could not clean up execution script from the device: " << remoteFile << "\nDetails:\n"
                   << localProc.readAllStandardOutput() << "\n" << localProc.readAllStandardError();
    }

    return true;
}

AdbManager::DeviceScan AdbManager::scanDevices(const QString& adbPath)
{
    DeviceScan result;
    QProcess adb;
    QByteArray error;
    adb.start(adbPath, {"devices", "-l"});
    if (!waitForProc(adb, QDeadlineTimer(CONNECTION_TIMEOUT_MS), true, &error))
    {
        result.error = tr("Could not detect Android devices. %1").arg(decode(error));
        return result;
    }

    const QRegularExpression devicePattern(R"(^(\S+)\s+device(?:\s|$))");
    const QRegularExpression modelPattern(R"(\bmodel:(\S+))");
    const QStringList lines = decode(adb.readAllStandardOutput()).split('\n');
    for (const QString& line : lines)
    {
        const auto match = devicePattern.match(line.trimmed());
        if (!match.hasMatch())
            continue;

        Device device;
        device.id = match.captured(1);
        device.fullName = modelPattern.match(line).captured(1).replace('_', ' ');
        result.ids << device.id;
        result.devices << device;
    }

    return result;
}

void AdbManager::requestDeviceScan()
{
    if (!plugin->isAdbValid() || deviceScanPending)
        return;

    deviceScanPending = true;
    QString adbPath = plugin->getCurrentAdb();
    deviceScanWatcher.setFuture(QtConcurrent::run(&deviceScanPool, &AdbManager::scanDevices, adbPath));
}

void AdbManager::handleDeviceScanFinished()
{
    const DeviceScan result = deviceScanWatcher.result();
    deviceScanPending = false;
    if (result.error.isEmpty())
    {
        bool idsChanged;
        {
            QMutexLocker lock(&deviceListMutex);
            idsChanged = currentDeviceList != result.ids;
            currentDeviceList = result.ids;
        }

        if (currentDeviceDetails != result.devices)
        {
            currentDeviceDetails = result.devices;
            emit deviceDetailsChanged(currentDeviceDetails);
        }

        if (idsChanged)
            emit deviceListChanged(result.ids);
    }

    emit deviceScanFinished(result.error);
}
