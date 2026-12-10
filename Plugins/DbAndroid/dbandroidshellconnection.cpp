#include "dbandroidshellconnection.h"
#include "adbmanager.h"
#include "dbandroid.h"
#include "services/notifymanager.h"
#include "common/utils_sql.h"
#include "csvserializer.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QTemporaryFile>
#include <QUuid>

const CsvFormat DbAndroidShellConnection::CSV_FORMAT = CsvFormat(",", "\r\n", true, true);

DbAndroidShellConnection::DbAndroidShellConnection(DbAndroid* plugin, const QString& deviceName, QObject* parent) :
    DbAndroidConnection(parent), plugin(plugin)
{
    this->adbManager = plugin->getAdbManager();
    this->creationDeviceName = deviceName;
    connect(adbManager, SIGNAL(deviceListChanged(QStringList)), this, SLOT(checkForDisconnection(QStringList)));
}

DbAndroidShellConnection::~DbAndroidShellConnection()
{

}

bool DbAndroidShellConnection::resolveRuntimeConfig(const DbAndroidUrl& url, DbAndroidShellConnection::RuntimeConfig* config) const
{
    if (!config)
    {
        qCritical() << "Null config passed to DbAndroidShellConnection::resolveRuntimeConfig()";
        return false;
    }

    const QString dbName = url.getDbName().trimmed();
    const bool isAbsolutePath = QDir::isAbsolutePath(dbName);
    const bool isPrivateAbsolutePath = isAbsolutePath && isPrivateAbsolutePathForApp(dbName, url.getApplication());

    config->executionMode = (!isAbsolutePath || isPrivateAbsolutePath) ? ShellExecutionMode::RUN_AS : ShellExecutionMode::SHELL;
    config->databasePathIsRelative = !isAbsolutePath;
    if (isAbsolutePath)
        config->databasePath = QDir::cleanPath(dbName);
    else if (dbName == ":memory:")
        config->databasePath = dbName;
    else
        config->databasePath = "databases/" + dbName;

    if (config->executionMode == ShellExecutionMode::RUN_AS)
    {
        config->sqliteBinaryDirPath = "code_cache/letos";
        config->sqliteBinaryPath = config->sqliteBinaryDirPath + "/sqlite3";
    }
    else
    {
        config->sqliteBinaryDirPath = "/data/local/tmp/letos";
        config->sqliteBinaryPath = config->sqliteBinaryDirPath + "/sqlite3";
    }

    return true;
}

bool DbAndroidShellConnection::isPrivateAbsolutePathForApp(const QString& dbPath, const QString& packageName) const
{
    if (packageName.isEmpty())
        return false;

    static const QRegularExpression dataUserRe("^/data/user/\\d+/([^/]+)(/.*)?$");
    static const QRegularExpression dataUserDeRe("^/data/user_de/\\d+/([^/]+)(/.*)?$");
    static const QRegularExpression dataDataRe("^/data/data/([^/]+)(/.*)?$");

    const QString cleanPath = QDir::cleanPath(dbPath);
    QRegularExpressionMatch match = dataUserRe.match(cleanPath);
    if (!match.hasMatch())
        match = dataUserDeRe.match(cleanPath);
    if (!match.hasMatch())
        match = dataDataRe.match(cleanPath);

    return match.hasMatch() && match.captured(1) == packageName;
}

QStringList DbAndroidShellConnection::buildShellPrefix(const QString& device, const QString& packageName, DbAndroidShellConnection::ShellExecutionMode mode) const
{
    QStringList args = QStringList({"-s", device, "shell"});
    if (mode == ShellExecutionMode::RUN_AS)
        args << "run-as" << packageName;

    return args;
}

bool DbAndroidShellConnection::getDeviceAbi(const QString& device, QString* abi) const
{
    if (!abi)
    {
        qCritical() << "Null ABI output pointer passed to DbAndroidShellConnection::getDeviceAbi()";
        return false;
    }

    QString stdOut;
    if (!execAdb(QStringList({"-s", device, "shell", "getprop", "ro.product.cpu.abi"}), &stdOut))
        return false;

    *abi = stdOut.trimmed();
    return !abi->isEmpty();
}

bool DbAndroidShellConnection::readSourceSqliteBinary(const QString& abi, QByteArray* sourceBytes, QByteArray* sourceSha256) const
{
    if (!sourceBytes || !sourceSha256)
    {
        qCritical() << "Null pointer passed to DbAndroidShellConnection::readSourceSqliteBinary()";
        return false;
    }

    QFile sourceFile(QString(":/dbandroid/bin/%1/sqlite3").arg(abi));
    if (!sourceFile.open(QIODevice::ReadOnly))
        return false;

    *sourceBytes = sourceFile.readAll();
    *sourceSha256 = QCryptographicHash::hash(*sourceBytes, QCryptographicHash::Sha256).toHex();
    return true;
}

bool DbAndroidShellConnection::getRemoteSha256(const DbAndroidUrl& url, const DbAndroidShellConnection::RuntimeConfig& config, QByteArray* sha256) const
{
    if (!sha256)
    {
        qCritical() << "Null output hash passed to DbAndroidShellConnection::getRemoteSha256()";
        return false;
    }

    QStringList args = buildShellPrefix(url.getDevice(), url.getApplication(), config.executionMode);
    args << "sha256sum" << config.sqliteBinaryPath;

    QString stdOut;
    if (!execAdb(args, &stdOut))
        return false;

    static const QRegularExpression hashRe("^([a-fA-F0-9]{64})\\b");
    QRegularExpressionMatch match = hashRe.match(stdOut.trimmed());
    if (!match.hasMatch())
        return false;

    *sha256 = match.captured(1).toLatin1().toLower();
    return true;
}

bool DbAndroidShellConnection::deploySqliteBinary(const DbAndroidUrl& url, const DbAndroidShellConnection::RuntimeConfig& config, const QByteArray& sourceBinary)
{
    if (sourceBinary.isEmpty())
    {
        qCritical() << "Empty sqlite3 source binary passed to DbAndroidShellConnection::deploySqliteBinary()";
        return false;
    }

    QTemporaryFile localCopy("Letos-sqlite3-XXXXXX");
    if (!localCopy.open())
    {
        qCritical() << "Could not create temporary sqlite3 file:" << localCopy.errorString();
        return false;
    }

    if (localCopy.write(sourceBinary) != sourceBinary.size())
    {
        qCritical() << "Could not write sqlite3 temporary file:" << localCopy.errorString();
        return false;
    }
    localCopy.close();

    if (config.executionMode == ShellExecutionMode::SHELL)
    {
        if (!execAdb(QStringList({"-s", url.getDevice(), "shell", "mkdir", "-p", config.sqliteBinaryDirPath})))
            return false;

        if (!execAdb(QStringList({"-s", url.getDevice(), "push", localCopy.fileName(), config.sqliteBinaryPath})))
            return false;

        return execAdb(QStringList({"-s", url.getDevice(), "shell", "chmod", "700", config.sqliteBinaryPath}));
    }

    static_qstring(stagingDir, "/data/local/tmp/letos");
    QString stagingPath = stagingDir + "/sqlite3-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!execAdb(QStringList({"-s", url.getDevice(), "shell", "mkdir", "-p", stagingDir})))
        return false;

    if (!execAdb(QStringList({"-s", url.getDevice(), "push", localCopy.fileName(), stagingPath})))
        return false;

    if (!execAdb(QStringList({"-s", url.getDevice(), "shell", "chmod", "644", stagingPath})))
        return false;

    QStringList args = buildShellPrefix(url.getDevice(), url.getApplication(), ShellExecutionMode::RUN_AS);
    args << "mkdir" << "-p" << config.sqliteBinaryDirPath;
    if (!execAdb(args))
        return false;

    static_qstring(copyCmdTpl, "cp %1 %2");
    args = buildShellPrefix(url.getDevice(), url.getApplication(), ShellExecutionMode::RUN_AS);
    args << copyCmdTpl.arg(stagingPath, config.sqliteBinaryPath);
    bool res = execAdb(args);

    if (!execAdb(QStringList({"-s", url.getDevice(), "shell", "rm", "-f", stagingPath})))
        qWarning() << "Could not remove staged sqlite3 binary from device:" << stagingPath;

    args = buildShellPrefix(url.getDevice(), url.getApplication(), ShellExecutionMode::RUN_AS);
    args << "chmod" << "700" << config.sqliteBinaryPath;
    if (!execAdb(args))
        return false;

    return res;
}

bool DbAndroidShellConnection::verifySqliteBinary(const DbAndroidUrl& url, const DbAndroidShellConnection::RuntimeConfig& config)
{
    QStringList args = buildShellPrefix(url.getDevice(), url.getApplication(), config.executionMode);
    args << config.sqliteBinaryPath << "--version";

    QString stdOut;
    if (!execAdb(args, &stdOut))
        return false;

    return stdOut.trimmed().startsWith("3.");
}

bool DbAndroidShellConnection::ensureSqliteBinaryAvailable(const DbAndroidUrl& url, const DbAndroidShellConnection::RuntimeConfig& config)
{
    QString abi;
    if (!getDeviceAbi(url.getDevice(), &abi))
    {
        return reportConnectionFailure(tr("Cannot connect to device %1, because CPU architecture could not be read using getprop.")
                   .arg(url.getDevice()));
    }

    QByteArray sourceBinary;
    QByteArray sourceSha256;
    if (!readSourceSqliteBinary(abi, &sourceBinary, &sourceSha256))
    {
        return reportConnectionFailure(tr("Cannot connect to device %1, because sqlite3 binary for architecture '%2' is unavailable in plugin resources.")
                   .arg(url.getDevice(), abi));
    }

    QByteArray remoteSha256;
    bool hashRead = getRemoteSha256(url, config, &remoteSha256);
    if (!hashRead || remoteSha256 != sourceSha256)
    {
        if (!deploySqliteBinary(url, config, sourceBinary))
        {
            return reportConnectionFailure(tr("Cannot connect to device %1, because sqlite3 binary could not be deployed to '%2'.")
                       .arg(url.getDevice(), config.sqliteBinaryPath));
        }
    }

    if (!getRemoteSha256(url, config, &remoteSha256))
    {
        return reportConnectionFailure(tr("Cannot connect to device %1, because sha256sum could not verify sqlite3 binary at '%2'.")
                   .arg(url.getDevice(), config.sqliteBinaryPath));
    }

    if (remoteSha256 != sourceSha256)
    {
        return reportConnectionFailure(tr("Cannot connect to device %1, because sqlite3 checksum mismatch was detected at '%2'.")
                   .arg(url.getDevice(), config.sqliteBinaryPath));
    }

    return true;
}

bool DbAndroidShellConnection::reportConnectionFailure(const QString& message) const
{
    if (!adbDeadline.hasExpired())
        notifyWarn(message);
    return false;
}

bool DbAndroidShellConnection::execAdb(const QStringList& arguments, QString* stdOut, QString* stdErr, bool forceSafe) const
{
    return adbManager->exec(arguments, stdOut, stdErr, forceSafe, adbDeadline);
}

bool DbAndroidShellConnection::connectInternal(const DbAndroidUrl& url, const QDeadlineTimer& deadline)
{
    const QScopedValueRollback<QDeadlineTimer> scopedDeadline(adbDeadline, deadline);
    if (url.getMode() != DbAndroidMode::SHELL)
        return false;

    if (!adbManager->isDeviceAvailable(url.getDevice(), deadline))
    {
        return reportConnectionFailure(tr("Cannot connect to device %1, because it's not visible from your computer.").arg(url.getDevice()));
    }

    // Check if application is correct
    if (url.getApplication().isEmpty())
    {
        qCritical() << "Tried to connect to an empty application in DbAndroidShellConnection::connectToAndroid()";
        return false;
    }

    RuntimeConfig config;
    if (!resolveRuntimeConfig(url, &config))
        return false;

    QString stdOut;
    QString error;
    if (!execAdb({"-s", url.getDevice(), "shell", "pm", "path", url.getApplication()}, &stdOut, &error))
        return reportConnectionFailure(tr("Could not check Android application %1 on %2. %3")
                                       .arg(url.getApplication(), url.getDevice(), error.toHtmlEscaped()).trimmed());

    if (!stdOut.contains("package:"))
    {
        return reportConnectionFailure(tr("Cannot connect to device %1, because the application %2 doesn't seem to be installed on the device.").arg(url.getDevice(), url.getApplication()));
    }

    {
        QMutexLocker lock(&appOkMutex);
        appOkay = true;
    }

    if (config.executionMode == ShellExecutionMode::RUN_AS)
    {
        bool res = execAdb(QStringList({"-s", url.getDevice(), "shell", "run-as", url.getApplication(), "pwd"}), &stdOut);
        if (!res || stdOut.startsWith("run-as:"))
        {
            QMutexLocker lock(&appOkMutex);
            appOkay = false;
            qWarning() << "Cannot connect to device" << url.getDevice() << "/" << url.getApplication() << "\nDetails:\n" << stdOut.trimmed();
            return reportConnectionFailure(tr("Cannot connect to device %1, because the application %2 is not debuggable.")
                       .arg(url.getDevice(), url.getApplication()));
        }
    }

    if (!ensureSqliteBinaryAvailable(url, config))
        return false;

    if (!verifySqliteBinary(url, config))
    {
        return reportConnectionFailure(tr("Cannot connect to device %1, because sqlite3 binary at '%2' cannot be executed.")
                   .arg(url.getDevice(), config.sqliteBinaryPath));
    }

    if (config.databasePathIsRelative)
    {
        QStringList ensureDbDirArgs = buildShellPrefix(url.getDevice(), url.getApplication(), ShellExecutionMode::RUN_AS);
        ensureDbDirArgs << "ls" << "databases";
        bool res = execAdb(ensureDbDirArgs);
        if (!res)
        {
            ensureDbDirArgs = buildShellPrefix(url.getDevice(), url.getApplication(), ShellExecutionMode::RUN_AS);
            ensureDbDirArgs << "mkdir" << "-p" << "databases";
            res = execAdb(ensureDbDirArgs);
            if (!res)
            {
                return reportConnectionFailure(tr("Cannot connect to device %1, because '%2' database cannot be accessed on the device.").arg(url.getDevice(), "sqlite3"));
            }
        }
    }

    // Try to connect to target database.
    runtimeConfig = config;
    connectionUrl = url;
    connected = true;

    ExecutionResult response = executeQuery("select sqlite_version()");
    if (response.wasError)
    {
        disconnectFromAndroid();
        return reportConnectionFailure(tr("Cannot connect to device %1, because '%2' database cannot be accessed on the device. Details: %3")
                   .arg(url.getDevice(), "sqlite3", response.errorMsg));
    }

    return true;
}

void DbAndroidShellConnection::disconnectFromAndroid()
{
    connectionUrl = DbAndroidUrl();
    connected = false;
    runtimeConfig = RuntimeConfig();
}

bool DbAndroidShellConnection::isConnected() const
{
    return connected;
}

QString DbAndroidShellConnection::getDbName() const
{
    return connectionUrl.getDbName();
}

QStringList DbAndroidShellConnection::getDbList(const QDeadlineTimer& deadline)
{
    const QScopedValueRollback<QDeadlineTimer> scopedDeadline(adbDeadline, deadline);
    QMutexLocker lock(&appOkMutex);
    appOkay = true;
    QString out;
    QString error;
    if (!execAdb({"-s", connectionUrl.getDevice(), "shell", "run-as", connectionUrl.getApplication(), "ls", "databases"}, &out, &error))
    {
        notifyError(tr("Could not list databases for Android application %1. %2")
                    .arg(connectionUrl.getApplication(), error.toHtmlEscaped()).trimmed());
        return {};
    }

    if (out.startsWith("run-as:")) // means error
    {
        appOkay = false;
        notifyWarn(tr("Cannot get list of databases for application %1. Details: %2").arg(connectionUrl.getApplication(), out.trimmed()));
        qWarning() << "DbAndroidShellConnection::getDbList():" << out;
        return QStringList();
    }

    QStringList finalList;
    for (const QString& dbName : out.trimmed().split("\n", Qt::SkipEmptyParts))
    {
        if (dbName.trimmed().endsWith("-journal"))
            continue;

        finalList << dbName.trimmed();
    }

    return finalList;
}

QStringList DbAndroidShellConnection::getAppList()
{
    QString out;
    QString error;
    const QDeadlineTimer deadline(AdbManager::CONNECTION_TIMEOUT_MS);
    if (!adbManager->exec({"-s", creationDeviceName, "shell", "pm list packages -3"}, &out, &error, false, deadline))
    {
        notifyError(tr("Could not list applications on Android device %1. %2")
                    .arg(creationDeviceName, error.toHtmlEscaped()).trimmed());
        return {};
    }

    QStringList appList;
    for (const QString& line : out.trimmed().split("\n", Qt::SkipEmptyParts))
    {
        if (!line.startsWith("package:"))
            continue; // some other message

        appList << line.mid(8).trimmed(); // skip "package:" prefix
    }

    return appList;
}

bool DbAndroidShellConnection::isAppOkay() const
{
    QMutexLocker lock(&appOkMutex);
    return appOkay;
}

bool DbAndroidShellConnection::deleteDatabase(const QString& dbName)
{
    QString dbPath = QDir::isAbsolutePath(dbName) ? QDir::cleanPath(dbName) : ("databases/" + dbName);

    QStringList args = buildShellPrefix(connectionUrl.getDevice(), connectionUrl.getApplication(), runtimeConfig.executionMode);
    args << "rm" << "-f" << dbPath << dbPath + "-journal";
    return execAdb(args);
}

DbAndroidConnection::ExecutionResult DbAndroidShellConnection::executeQuery(const QString& query)
{
    QStringList args = buildShellPrefix(connectionUrl.getDevice(), connectionUrl.getApplication(), runtimeConfig.executionMode);
    args << runtimeConfig.sqliteBinaryPath << "-csv" << "-separator" << "," << "-batch" << "-header";
    args << runtimeConfig.databasePath;
    args << AdbManager::encode(query);

    // In case of SELECT we want to union typeof() for all columns first, then original query
    bool isSelect = false;
    getQueryAccessMode(query, &isSelect);
    QStringList columnNames;
    bool firstHalfForTypes = false;
    if (isSelect)
    {
        columnNames = findColumns(args, query);
        if (columnNames.size() > 0)
        {
            firstHalfForTypes = true;
            args.removeLast();
            args << AdbManager::encode(appendTypeQueryPart(query, columnNames));
        }
    }

    // Execute query and handle results
    DbAndroidConnection::ExecutionResult results;
    QByteArray out;
    QByteArray err;
    bool res = adbManager->execBytes(args, &out, &err, true, adbDeadline);
    if (!res)
    {
        results.wasError = true;
        results.errorMsg = tr("Could not execute query on database '%1': %2").arg(connectionUrl.getDbName(), AdbManager::decode(err));
        return results;
    }

    if (out.startsWith("run-as:")) // means error
    {
        results.wasError = true;
        results.errorMsg = tr("Could not execute query on database '%1': %2").arg(connectionUrl.getDbName(), AdbManager::decode(out).trimmed());
        return results;
    }


    QList<QList<QByteArray>> deserialized = CsvSerializer::deserialize(out, CSV_FORMAT);
    if (deserialized.size() == 0)
        return results; // no results

    extractResultData(deserialized, firstHalfForTypes, results);
    return results;
}

QStringList DbAndroidShellConnection::findColumns(const QStringList& originalArgs, const QString& query)
{
    static_qstring(colQueryTpl, "SELECT * FROM (%1) LIMIT 1");

    QStringList tmpArgs = originalArgs;
    QString tmpQuery = query.trimmed();
    if (tmpQuery.endsWith(";"))
        tmpQuery.chop(1);

    tmpQuery = colQueryTpl.arg(tmpQuery);

    tmpArgs.removeLast();
    tmpArgs << tmpQuery;

    QString out;
    QString err;
    bool res = execAdb(tmpArgs, &out, &err, true);
    if (!res)
    {
        qCritical() << "Error querying columns in DbAndroidShellConnection::findColumns(): " << out << "\n" << err;
        return QStringList();
    }

    QList<QStringList> deserialized = CsvSerializer::deserialize(out, CSV_FORMAT);
    if (deserialized.size() < 1)
    {
        // There will be no results.
        return QStringList();
    }

    return deserialized.first();
}

QString DbAndroidShellConnection::appendTypeQueryPart(const QString& query, const QStringList& columnNames)
{
    static_qstring(typeTpl, "typeof(%1)");
    static_qstring(hexTpl, "hex(%1) AS %1");
    static_qstring(finalQueryTpl, "SELECT %3 FROM (%2) UNION ALL SELECT %1 FROM (%2)");

    QString tmpQuery = query.trimmed();
    if (tmpQuery.endsWith(";"))
        tmpQuery.chop(1);

    QStringList hexColumns;
    QStringList typeColumns;
    QString wrappedCol;
    for (const QString& colName : columnNames)
    {
        wrappedCol = wrapObjIfNeeded(colName);
        typeColumns << typeTpl.arg(wrappedCol);
        hexColumns << hexTpl.arg(wrappedCol);
    }

    return finalQueryTpl.arg(typeColumns.join(", "), tmpQuery, hexColumns.join(", "));
}

void DbAndroidShellConnection::extractResultData(const QList<QList<QByteArray>>& deserialized, bool firstHalfForTypes, DbAndroidConnection::ExecutionResult& results)
{
    for (const QByteArray& cell : deserialized.first())
        results.resultColumns << AdbManager::decode(cell);

    QList<QList<QByteArray>> data = deserialized.mid(1); // first row are column names
    QList<QList<QByteArray>> types;
    if (firstHalfForTypes)
    {
        types = data.mid(data.size() / 2);
        data = data.mid(0, data.size() / 2);

        QVariantList rowDataList;
        QVariantHash rowDataMap;
        QList<QByteArray> rowData;
        QList<QByteArray> rowTypes;
        QVariant value;
        for (int rowIdx = 0, totalRows = data.size(); rowIdx < totalRows; ++rowIdx)
        {
            rowData = data[rowIdx];
            rowTypes = types[rowIdx];

            rowDataList.clear();
            rowDataMap.clear();
            for (int i = 0, total = rowData.size(); i < total; ++i)
            {
                value = valueFromString(rowData[i], rowTypes[i]);
                rowDataList << value;
                rowDataMap[results.resultColumns[i]] = value;
            }
            results.resultDataList << rowDataList;
            results.resultDataMap << rowDataMap;
        }
    }
    else
    {
        QVariantList rowDataList;
        QVariantHash rowDataMap;
        for (const QList<QByteArray>& row : data)
        {
            rowDataList.clear();
            rowDataMap.clear();
            for (int i = 0, total = row.size(); i < total; ++i)
            {
                rowDataList << AdbManager::decode(row[i]);
                rowDataMap[results.resultColumns[i]] = row[i];
            }
            results.resultDataList << rowDataList;
            results.resultDataMap << rowDataMap;
        }
    }
}

QVariant DbAndroidShellConnection::valueFromString(const QByteArray& bytes, const QByteArray& type)
{
    static const QStringList types = QStringList({"null", "integer", "real", "text", "blob"});

    SqliteDataType dataType = static_cast<SqliteDataType>(types.indexOf(AdbManager::decode(type).trimmed()));
    QByteArray decodedBytes = QByteArray::fromHex(bytes);
    switch (dataType)
    {
        case SqliteDataType::BLOB:
            return decodedBytes;
        case SqliteDataType::INTEGER:
            return QString::fromLatin1(decodedBytes).toLongLong();
        case SqliteDataType::REAL:
            return QString::fromLatin1(decodedBytes).toDouble();
        case SqliteDataType::TEXT:
            return QString::fromUtf8(decodedBytes);
        case SqliteDataType::_NULL:
            break;
        case SqliteDataType::UNKNOWN:
            qCritical() << "Unknown type passed to DbAndroidShellConnection::valueFromString():" << type;
            break;
    }
    return QVariant(QString());
}

void DbAndroidShellConnection::checkForDisconnection(const QStringList& devices)
{
    if (connected && !devices.contains(connectionUrl.getDevice()))
    {
        disconnectFromAndroid();
        emit disconnected();
    }
}
