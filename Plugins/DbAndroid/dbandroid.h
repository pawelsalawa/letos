#ifndef DBANDROID_H
#define DBANDROID_H

#include "dbandroid_global.h"
#include "plugins/dbplugin.h"
#include "plugins/genericplugin.h"
#include "config_builder.h"
#include <QThreadPool>
#include <QMutex>
#include <atomic>

class AdbManager;
class DbAndroidConnectionFactory;
class QAction;
template <typename T> class QFutureWatcher;

CFG_CATEGORIES_EX(DbAndroidConfig, DBANDROIDSHARED_EXPORT,
    CFG_CATEGORY_EX(DbAndroid, DBANDROIDSHARED_EXPORT,
        CFG_ENTRY(QString, AdbPath, QString())
        CFG_ENTRY(bool,    AarDownloadNotified, false)
    )
)

class DBANDROIDSHARED_EXPORT DbAndroid : public GenericPlugin, public DbPlugin
{
        Q_OBJECT
        LETOS_PLUGIN("dbandroid.json")

    public:
        DbAndroid();

        QString getLabel() const;
        bool checkIfDbServedByPlugin(Db* db) const;
        Db* getInstance(const QString& name, const QString& path, const QHash<QString, QVariant>& options, QString* errorMessage);
        QList<DbPluginOption> getOptionsList() const;
        QString generateDbName(const QVariant& baseValue);
        bool init();
        void deinit();
        QString getCurrentAdb();
        AdbManager* getAdbManager() const;
        bool isAdbValid() const;
        DbAndroidConnectionFactory* getConnectionFactory() const;
        QThreadPool* getDialogThreadPool() const;

        static_char* PASSWORD_OPT = "remote_access_password";
        static_char* CIPHER_OPT = "cipher";
        static_char* PRAGMAS_OPT = "pragmas";

    private:
        void initAdb();
        void setCurrentAdb(const QString& path);
        QString askForAdbPath();
        void showAarMessage();
        void createAarAction();

        AdbManager* adbManager = nullptr;
        DbAndroidConnectionFactory* connectionFactory = nullptr;
        std::atomic_bool adbValid = false;
        QAction* aarAction = nullptr;
        mutable QThreadPool dialogThreadPool;
        QFutureWatcher<QString>* adbInitWatcher = nullptr;
        QMutex adbPathMutex;
        QString adbPath;

        static_char* PLUGIN_MANUAL_URL = "https://github.com/pawelsalawa/letos/wiki/DbAndroid";
        static_char* SELECT_ADB_URL = "select_adb://";

        CFG_LOCAL_PERSISTABLE(DbAndroidConfig, cfg)

    private slots:
        void handleValidAdb(bool showMessage);
        void handleInvalidAdb();
        void statusFieldLinkClicked(const QString& link);
        void deviceListChanged();
        void getAar();
        void createAarAction(const QString& pluginName);

    signals:
        void adbReady(bool showMessage);
        void invalidAdb();
};

#endif // DBANDROID_H
