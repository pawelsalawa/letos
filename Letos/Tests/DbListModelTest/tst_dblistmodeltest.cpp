#include "dblistmodel.h"
#include "letos.h"
#include "common/utils.h"
#include "common/utils_sql.h"
#include "config_builder/cfgmain.h"
#include "config_builder/cfglazyinitializer.h"
#include "db/dbsqlite3.h"
#include "impl/dbattacherimpl.h"
#include "parser/keywords.h"
#include "parser/lexer.h"
#include "plugins/dbpluginsqlite3.h"
#include "schemaresolver.h"
#include "services/impl/collationmanagerimpl.h"
#include "services/impl/dbmanagerimpl.h"
#include "services/impl/functionmanagerimpl.h"
#include "services/impl/pluginmanagerimpl.h"
#include "configmock.h"
#include "extensionmanagermock.h"
#include "uiconfig.h"
#include <QApplication>
#include <QScopedPointer>
#include <QTemporaryDir>
#include <QtTest>

class DbListModelTest : public QObject
{
    Q_OBJECT

    private:
        int countDb(DbListModel& model, Db* db);
        bool createDatabase(const QString& path);

        QScopedPointer<QTemporaryDir> directory;
        Db* primary = nullptr;
        Db* secondary = nullptr;

    private slots:
        void initTestCase();
        void init();
        void cleanup();
        void repeatedConnectedSignalsDoNotDuplicateDb();
};

int DbListModelTest::countDb(DbListModel& model, Db* db)
{
    int count = 0;
    for (int row = 0; row < model.rowCount(); row++)
    {
        if (model.getDb(row) == db)
            count++;
    }
    return count;
}

bool DbListModelTest::createDatabase(const QString& path)
{
    DbSqlite3 fixture("fixture", path);
    return fixture.open() && fixture.close();
}

void DbListModelTest::initTestCase()
{
    LETOS->setConfig(new ConfigMock());
    CfgLazyInitializer::init();
    initUtils();
    CfgMain::staticInit();
    Db::metaInit();
    initUtilsSql();
    SchemaResolver::staticInit();
    initKeywords();
    Lexer::staticInit();
    LETOS->setFunctionManager(new FunctionManagerImpl());
    LETOS->setCollationManager(new CollationManagerImpl());
    LETOS->setSqliteExtensionManager(new ExtensionManagerMock());
    LETOS->setDbAttacherFactory(new DbAttacherDefaultFactory());
    auto plugins = new PluginManagerImpl();
    LETOS->setPluginManager(plugins);
    auto manager = new DbManagerImpl();
    LETOS->setDbManager(manager);
    manager->init();
    static_cast<PluginManager*>(plugins)->registerPluginType<DbPlugin>("Database support");
    QVERIFY(plugins->loadBuiltInPlugin(new DbPluginSqlite3()));
    CFG_UI.General.SqlEditorDbListOrder.set("ConnectionOrder");
}

void DbListModelTest::init()
{
    directory.reset(new QTemporaryDir());
    QVERIFY(directory->isValid());

    for (const QString& name : {"primary", "secondary"})
    {
        QString path = directory->filePath(name + ".db");
        QVERIFY2(createDatabase(path), qPrintable(path));
        QVERIFY(DBLIST->addDb(name, path, false));
    }

    primary = DBLIST->getByName("primary");
    secondary = DBLIST->getByName("secondary");
    QVERIFY(primary);
    QVERIFY(secondary);
}

void DbListModelTest::cleanup()
{
    for (Db* db : DBLIST->getDbList())
        DBLIST->removeDb(db);

    primary = nullptr;
    secondary = nullptr;
    directory.reset();
}

void DbListModelTest::repeatedConnectedSignalsDoNotDuplicateDb()
{
    DbListModel model;
    QCOMPARE(model.rowCount(), 0);

    QVERIFY(primary->open());
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(countDb(model, primary), 1);

    // Db::open() emits connected() even when the database is already open.
    QVERIFY(primary->open());
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(countDb(model, primary), 1);

    QVERIFY(secondary->open());
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(countDb(model, primary), 1);
    QCOMPARE(countDb(model, secondary), 1);

    QVERIFY(primary->close());
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(countDb(model, primary), 0);
    QCOMPARE(countDb(model, secondary), 1);

    QVERIFY(primary->open());
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(countDb(model, primary), 1);
    QCOMPARE(countDb(model, secondary), 1);
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    DbListModelTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_dblistmodeltest.moc"
