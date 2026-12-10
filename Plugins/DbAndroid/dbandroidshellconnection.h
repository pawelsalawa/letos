#ifndef DBANDROIDSHELLCONNECTION_H
#define DBANDROIDSHELLCONNECTION_H

#include "dbandroidconnection.h"
#include "csvformat.h"

#include <QByteArray>
#include <QMutex>

class DbAndroid;
class AdbManager;

class DbAndroidShellConnection : public DbAndroidConnection
{
        Q_OBJECT

    public:
        DbAndroidShellConnection(DbAndroid* plugin, const QString &deviceName, QObject *parent = 0);
        ~DbAndroidShellConnection();

        void disconnectFromAndroid();
        bool isConnected() const;
        QString getDbName() const;
        QStringList getDbList(const QDeadlineTimer& deadline);
        QStringList getAppList();
        bool isAppOkay() const;
        bool deleteDatabase(const QString& dbName);
        ExecutionResult executeQuery(const QString& query);

    private:
        bool connectInternal(const DbAndroidUrl& url, const QDeadlineTimer& deadline) override;
        bool reportConnectionFailure(const QString& message) const;
        bool execAdb(const QStringList& arguments, QString* stdOut = nullptr, QString* stdErr = nullptr, bool forceSafe = false) const;

        enum class ShellExecutionMode
        {
            RUN_AS,
            SHELL
        };

        struct RuntimeConfig
        {
            ShellExecutionMode executionMode = ShellExecutionMode::RUN_AS;
            QString sqliteBinaryDirPath;
            QString sqliteBinaryPath;
            QString databasePath;
            bool databasePathIsRelative = true;
        };

        bool resolveRuntimeConfig(const DbAndroidUrl& url, RuntimeConfig* config) const;
        bool isPrivateAbsolutePathForApp(const QString& dbPath, const QString& packageName) const;
        QStringList buildShellPrefix(const QString& device, const QString& packageName, ShellExecutionMode mode) const;
        bool ensureSqliteBinaryAvailable(const DbAndroidUrl& url, const RuntimeConfig& config);
        bool readSourceSqliteBinary(const QString& abi, QByteArray* sourceBytes, QByteArray* sourceSha256) const;
        bool getDeviceAbi(const QString& device, QString* abi) const;
        bool getRemoteSha256(const DbAndroidUrl& url, const RuntimeConfig& config, QByteArray* sha256) const;
        bool deploySqliteBinary(const DbAndroidUrl& url, const RuntimeConfig& config, const QByteArray& sourceBinary);
        bool verifySqliteBinary(const DbAndroidUrl& url, const RuntimeConfig& config);
        QStringList findColumns(const QStringList& originalArgs, const QString& query);
        QString appendTypeQueryPart(const QString& query, const QStringList& columnNames);
        void extractResultData(const QList<QList<QByteArray> >& deserialized, bool firstHalfForTypes, ExecutionResult& results);
        QVariant valueFromString(const QByteArray& bytes, const QByteArray& type);

        DbAndroid* plugin = nullptr;
        AdbManager* adbManager = nullptr;
        bool connected = false;
        DbAndroidUrl connectionUrl;
        bool appOkay = false;
        mutable QMutex appOkMutex;
        QString creationDeviceName;
        RuntimeConfig runtimeConfig;
        QDeadlineTimer adbDeadline = QDeadlineTimer::Forever;

        static const CsvFormat CSV_FORMAT;

    private slots:
        void checkForDisconnection(const QStringList& devices);
};

#endif // DBANDROIDSHELLCONNECTION_H
