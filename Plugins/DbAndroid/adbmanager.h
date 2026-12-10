#ifndef ADBMANAGER_H
#define ADBMANAGER_H

#include <QObject>
#include <QProcess>
#include <QDeadlineTimer>
#include <QFutureWatcher>
#include <QMutex>
#include <QThreadPool>

class DbAndroid;
class QTimer;

class AdbManager : public QObject
{
        Q_OBJECT
    public:
        struct Device
        {
            QString id;
            QString fullName;

            bool operator==(const Device& other) const
            {
                return id == other.id && fullName == other.fullName;
            }
        };

        AdbManager(DbAndroid* plugin);
        ~AdbManager();

        QStringList getDevices() const;
        QList<Device> getDeviceDetails();
        void requestDeviceScan();
        bool isDeviceAvailable(const QString& device, const QDeadlineTimer& deadline);
        int makeForwardFor(const QString& device, int targetPort, const QDeadlineTimer& deadline);
        QString findAdb();
        bool testCurrentAdb();
        bool testAdb(const QString& adbPath, bool quiet = false);
        bool execBytes(const QStringList& arguments, QByteArray* stdOut = nullptr, QByteArray* stdErr = nullptr,
                       bool forceSafe = false, const QDeadlineTimer& deadline = QDeadlineTimer::Forever);
        bool exec(const QStringList& arguments, QString* stdOut = nullptr, QString* stdErr = nullptr,
                  bool forceSafe = false, const QDeadlineTimer& deadline = QDeadlineTimer::Forever);

        static QByteArray encode(const QString& input);
        static QString decode(const QByteArray& input);

        static constexpr int CONNECTION_TIMEOUT_MS = 10000;

    private:
        struct DeviceScan
        {
            QStringList ids;
            QList<Device> devices;
            QString error;
        };

        static DeviceScan scanDevices(const QString& adbPath);
        bool testAdb(const QString& adbPath, bool quiet, const QDeadlineTimer& deadline);
        static bool waitForProc(QProcess& proc, const QDeadlineTimer& deadline, bool quiet = false, QByteArray* stdErr = nullptr);
        void handleDeviceScanFinished();
        bool execLongCommand(const QStringList& arguments, QProcess& proc, QByteArray* stdErr, const QDeadlineTimer& deadline);
        QHash<QString,QPair<int,int>> getForwards(const QDeadlineTimer& deadline);

        DbAndroid* plugin;
        QTimer* adbRunMonitor = nullptr;
        mutable QMutex deviceListMutex;
        QStringList currentDeviceList;
        QList<Device> currentDeviceDetails;
        QThreadPool deviceScanPool;
        QFutureWatcher<DeviceScan> deviceScanWatcher;
        bool deviceScanPending = false;

    signals:
        void deviceScanFinished(const QString& error);
        void deviceListChanged(const QStringList& devices);
        void deviceDetailsChanged(const QList<Device>& details);
};

Q_DECLARE_METATYPE(QList<AdbManager::Device>)

#endif // ADBMANAGER_H
