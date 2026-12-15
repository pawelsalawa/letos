#include "letos.h"
#include "common/utils.h"
#include "common/utils_sql.h"
#include "config_builder/cfgmain.h"
#include "config_builder/cfglazyinitializer.h"
#include "db/dbsqlite3.h"
#include "db/queryexecutor.h"
#include "db/queryexecutorsteps/queryexecutorstep.h"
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
#include <QDir>
#include <QFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using Rows = QList<QVariantList>;

static QtMessageHandler previousMessageHandler = nullptr;

class FailMetadataStep : public QueryExecutorStep
{
    public:
        bool exec() override {return false;}
};

class QueryExecutorTest : public QObject
{
    Q_OBJECT

    private:
        bool execSql(Db* db, const QString& sql);
        Rows readRows(SqlQueryPtr results, const QStringList& columns = {});
        void addQueryRows(const QList<QPair<QString, QString>>& queries,
                          const QStringList& objects = {"btable", "RegInfo", "AllNames", "CteInfo"});
        void checkImplicitSelect(bool expectFallback = false);
        void checkSelect(const QString& sql, bool noMetaColumns = false, bool expectFallback = false);

        QScopedPointer<QTemporaryDir> directory;
        Db* db = nullptr;

    private slots:
        void initTestCase();
        void init();
        void cleanup();
        void cleanupTestCase();
        void attachEscapesDatabasePath();
        void schemaResolverEscapesMetadataNames();
        void wrapObjNameQuotesAllDelimiters();
        void implicitSelect_data();
        void implicitSelect();
        void implicitCteDml_data();
        void implicitCteDml();
        void cteControls_data();
        void cteControls();
        void viewScopes_data();
        void viewScopes();
        void metadataFallback_data();
        void metadataFallback();
        void nestedRowIds_data();
        void nestedRowIds();
        void simpleExecutionAfterConnectionChange_data();
        void simpleExecutionAfterConnectionChange();
        void affectedRowsAvailableAfterReturningCompletes();
        void preparedReturningCanBeReusedAfterReopen();
        void preparedReturningCanBeReusedAfterError();
        void pendingReturningResetReportsErrorAndReleasesHandle();
        void preparedReturningQueryFailsAfterConnectionIsDestroyed();
        void metadataFallbackCountsCompletedReturning();
        void simpleModeCompletesReturningBeforeNextStatement_data();
        void simpleModeCompletesReturningBeforeNextStatement();
        void recognizesBomAtStatementTokenBoundaries_data();
        void recognizesBomAtStatementTokenBoundaries();
        void returningRetainsOnlyRequestedRows_data();
        void returningRetainsOnlyRequestedRows();
};

bool QueryExecutorTest::execSql(Db* database, const QString& sql)
{
    SqlQueryPtr results = database->exec(sql, Db::Flag::PRELOAD);
    if (results->isError())
        qWarning() << sql << results->getErrorText();

    return !results->isError();
}

Rows QueryExecutorTest::readRows(SqlQueryPtr results, const QStringList& columns)
{
    Rows rows;
    for (const SqlResultsRowPtr& row : results->getAll())
    {
        QVariantList values;
        if (columns.isEmpty())
            values = row->valueList();
        else
            for (const QString& column : columns)
                values << row->value(column);

        rows << values;
    }
    return rows;
}

void QueryExecutorTest::initTestCase()
{
    previousMessageHandler = qInstallMessageHandler([](QtMsgType type, const QMessageLogContext& context, const QString& message)
    {
        if (type == QtCriticalMsg)
            QTest::qFail(qPrintable(message), context.file ? context.file : __FILE__, context.line);

        if (previousMessageHandler)
            previousMessageHandler(type, context, message);
    });
    // Keep settings/extensions isolated, but exercise real registry, driver and attacher.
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
}

void QueryExecutorTest::init()
{
    bool initialized = false;
    auto cleanupOnFailure = qScopeGuard([&] {if (!initialized) cleanup();});
    directory.reset(new QTemporaryDir());
    QVERIFY(directory->isValid());
    for (int index = 1; index <= 3; index++)
    {
        QString name = QString("db%1").arg(index);
        QString path = directory->filePath(name + ".db");
        DbSqlite3 fixture(name, path);
        QVERIFY(fixture.open());
        if (index == 1)
        {
            QVERIFY(execSql(&fixture, "CREATE TABLE atable(key INTEGER PRIMARY KEY, Amount INTEGER)"));
            QVERIFY(execSql(&fixture, "INSERT INTO atable VALUES(1,100),(2,200),(3,300),(4,400)"));
            QVERIFY(execSql(&fixture, "CREATE TABLE destination(key INTEGER PRIMARY KEY, Amount INTEGER)"));
        }
        else
        {
            QVERIFY(execSql(&fixture, "CREATE TABLE btable(key INTEGER PRIMARY KEY, parent INTEGER, Amount INTEGER)"));
            QVERIFY(execSql(&fixture, index == 2 ?
                               "INSERT INTO btable VALUES(1,NULL,10),(2,1,20),(3,2,30)" :
                               "INSERT INTO btable VALUES(4,NULL,40)"));
            QVERIFY(execSql(&fixture, "CREATE VIEW RegInfo AS SELECT * FROM btable"));
            QVERIFY(execSql(&fixture, "CREATE VIEW AllNames AS SELECT * FROM RegInfo"));
            QVERIFY(execSql(&fixture, "CREATE VIEW CteInfo AS WITH src AS (SELECT * FROM btable) SELECT * FROM src"));
            QVERIFY(execSql(&fixture, "CREATE TABLE keys(key INTEGER)"));
            QVERIFY(execSql(&fixture, "INSERT INTO keys VALUES(1),(3)"));
            QVERIFY(execSql(&fixture, "CREATE VIEW JoinedView AS SELECT b.key,b.parent,b.Amount FROM btable b"
                                     " JOIN keys k ON k.key=b.key"));
            QVERIFY(execSql(&fixture, "CREATE VIEW ScopedView AS WITH keys AS (SELECT key FROM btable)"
                                     " SELECT * FROM btable WHERE key IN keys"));
            QVERIFY(execSql(&fixture, "CREATE VIEW InView AS SELECT * FROM btable WHERE key IN keys"));
            QVERIFY(execSql(&fixture, "CREATE VIEW NestedView AS SELECT * FROM (SELECT * FROM btable) src"
                                     " WHERE EXISTS (SELECT 1 FROM btable inner_src WHERE inner_src.key=src.key)"));
        }
        QVERIFY(fixture.close());
        QVERIFY(DBLIST->addDb(name, path, false));
    }
    db = DBLIST->getByName("db1");
    QVERIFY(db);
    QVERIFY(db->open());
    initialized = true;
}

void QueryExecutorTest::cleanup()
{
    for (Db* database : DBLIST->getDbList())
        DBLIST->removeDb(database);

    db = nullptr;
    directory.reset();
}

void QueryExecutorTest::cleanupTestCase()
{
    LETOS->setDbManager(nullptr);
    LETOS->getPluginManager()->deinit();
    LETOS->setPluginManager(nullptr);
    LETOS->setDbAttacherFactory(nullptr);
    LETOS->setFunctionManager(nullptr);
    LETOS->setCollationManager(nullptr);
    LETOS->setSqliteExtensionManager(nullptr);
    LETOS->setConfig(nullptr);
    qInstallMessageHandler(previousMessageHandler);
}

void QueryExecutorTest::addQueryRows(const QList<QPair<QString, QString>>& queries, const QStringList& objects)
{
    QTest::addColumn<QString>("sql");
    QTest::addColumn<bool>("connected");
    QTest::addColumn<bool>("sameNamedTable");
    for (const auto& query : queries)
        for (const QString& object : objects)
            for (bool connected : {false, true})
                for (bool sameNamedTable : {false, true})
                {
                    QString tag = QString("%1/%2/%3/%4").arg(query.first, object,
                                      connected ? "connected" : "disconnected",
                                      sameNamedTable ? "main-collision" : "no-collision");
                    QTest::newRow(qPrintable(tag)) << query.second.arg("db2." + object)
                                                   << connected << sameNamedTable;
                }
}

void QueryExecutorTest::attachEscapesDatabasePath()
{
    const QString marker = directory->filePath("attach-marker");
    const QString path = directory->filePath("target'||writefile('attach-marker','x')||'.db");
    DbSqlite3 attached("quoted-path", path);
    QVERIFY(attached.open());
    auto detachAttached = qScopeGuard([&] {db->detach(&attached);});

    const QString previousDirectory = QDir::currentPath();
    QVERIFY(QDir::setCurrent(directory->path()));
    auto restoreDirectory = qScopeGuard([&] {QDir::setCurrent(previousDirectory);});

    const QString alias = db->attach(&attached);
    QVERIFY(!alias.isEmpty());
    QVERIFY(!QFile::exists(marker));
}

void QueryExecutorTest::schemaResolverEscapesMetadataNames()
{
    const QString marker = directory->filePath("schema-resolver-marker");
    const QString table = QString("u'||writefile('%1','x')||'").arg(marker);
    QVERIFY(execSql(db, QString("CREATE TABLE %1 (id INTEGER PRIMARY KEY, v TEXT UNIQUE)").arg(wrapObjName(table))));

    SqlQueryPtr indexResult = db->exec("SELECT name FROM sqlite_schema WHERE type = 'index' AND tbl_name = ?", {table});
    QVERIFY(!indexResult->isError());
    const QString index = indexResult->getSingleCell().toString();
    QVERIFY(!index.isEmpty());

    SchemaResolver resolver(db);
    const QString ddl = resolver.getObjectDdl("main", index, SchemaResolver::INDEX);
    QVERIFY(!ddl.isEmpty());
    QVERIFY(!QFile::exists(marker));

    const QStringList indexes = resolver.getIndexes("main");
    QVERIFY(indexes.contains(index));
    QVERIFY(!QFile::exists(marker));

    const StrHash<QStringList> grouped = resolver.getGroupedIndexes("main");
    QVERIFY(grouped.value(table).contains(index));
    QVERIFY(!QFile::exists(marker));
}

void QueryExecutorTest::wrapObjNameQuotesAllDelimiters()
{
    const QString name = "a\"'`[]";
    const QString quoted = "\"a\"\"'`[]\"";
    QVERIFY(execSql(db, QString("CREATE TABLE %1 (v INTEGER)").arg(quoted)));
    SqlQueryPtr result = db->exec("SELECT * FROM " + wrapObjName(name));
    QVERIFY(!result->isError());
    QCOMPARE(wrapObjName(name), quoted);
}

void QueryExecutorTest::implicitSelect_data()
{
    // Ordinary, nested and recursive WITH forms from https://sqlite.org/lang_with.html.
    // Every statement is also executed directly by SQLite to validate syntax and values.
    addQueryRows({
        {"direct-star", "SELECT * FROM %1 ORDER BY key"},
        {"plain-star", "SELECT *, 'abc' AS stuff FROM %1 ORDER BY key"},
        {"alias-star", "SELECT ri.*, 'abc' AS stuff FROM %1 ri ORDER BY ri.key"},
        {"explicit-column", "SELECT ri.Amount, 'abc' AS stuff FROM %1 ri ORDER BY ri.key"},
        {"database-name-alias", "SELECT db2.key,db2.Amount FROM %1 db2 ORDER BY db2.key"},
        {"not-exists", "SELECT a.key, a.Amount FROM atable a WHERE NOT EXISTS"
                       " (SELECT 1 FROM %1 t2 WHERE t2.key=a.key) ORDER BY a.key"},
        {"join", "SELECT a.key, ri.Amount FROM atable a JOIN %1 ri ON ri.key=a.key ORDER BY a.key"},
        {"scalar-subquery", "SELECT a.key, (SELECT ri.Amount FROM %1 ri WHERE ri.key=a.key) AS amount"
                            " FROM atable a ORDER BY a.key"},
        {"cte-single", "WITH src AS (SELECT key, Amount FROM %1) SELECT * FROM src ORDER BY key"},
        {"cte-view-shadow", "WITH btable AS (SELECT key,Amount FROM atable)"
                            " SELECT ri.key,ri.Amount FROM %1 ri ORDER BY ri.key"},
        {"cte-alias", "WITH src AS (SELECT key,Amount FROM %1) SELECT s.key,s.Amount FROM src s ORDER BY s.key"},
        {"cte-column-list", "WITH src(k,v) AS (SELECT key, Amount FROM %1) SELECT k,v FROM src ORDER BY k"},
        {"cte-chain", "WITH src AS (SELECT * FROM %1), middle AS (SELECT key,Amount FROM src),"
                      " final AS (SELECT * FROM middle WHERE Amount>=20) SELECT * FROM final ORDER BY key"},
        {"cte-forward-reference", "WITH final AS (SELECT key,Amount FROM src), src AS (SELECT * FROM %1)"
                                  " SELECT * FROM final ORDER BY key"},
        {"cte-independent", "WITH left_side AS (SELECT key FROM %1), right_side AS (SELECT key,Amount FROM %1)"
                            " SELECT l.key,r.Amount FROM left_side l JOIN right_side r ON l.key=r.key ORDER BY l.key"},
        {"cte-independent-no-alias", "WITH left_side AS (SELECT key FROM %1), right_side AS (SELECT key,Amount FROM %1)"
                                     " SELECT left_side.key,right_side.Amount FROM left_side JOIN right_side"
                                     " ON left_side.key=right_side.key ORDER BY left_side.key"},
        {"cte-two-databases", "WITH src AS (SELECT key,Amount FROM %1), other AS (SELECT key,Amount FROM db3.btable)"
                              " SELECT * FROM src UNION ALL SELECT * FROM other ORDER BY key"},
        {"cte-nested-body", "WITH outer_src AS (WITH inner_src AS (SELECT key,Amount FROM %1)"
                            " SELECT * FROM inner_src) SELECT * FROM outer_src ORDER BY key"},
        {"cte-nested-from", "SELECT * FROM (WITH src AS (SELECT key,Amount FROM %1) SELECT * FROM src) ORDER BY key"},
        {"cte-nested-scalar", "SELECT a.key, (WITH src AS (SELECT key,Amount FROM %1)"
                              " SELECT Amount FROM src WHERE src.key=a.key) AS amount FROM atable a ORDER BY a.key"},
        {"cte-nested-exists", "SELECT a.key FROM atable a WHERE NOT EXISTS (WITH src AS (SELECT key FROM %1)"
                              " SELECT 1 FROM src WHERE src.key=a.key) ORDER BY a.key"},
        {"cte-shadowed-scope", "WITH src AS (SELECT key,Amount FROM %1), final AS"
                               " (WITH src AS (SELECT key,Amount FROM atable) SELECT * FROM src)"
                               " SELECT * FROM final UNION ALL SELECT * FROM src ORDER BY key,Amount"},
        {"cte-table-name", "WITH btable AS (SELECT key,Amount FROM %1) SELECT btable.* FROM btable ORDER BY key"},
        {"cte-database-name", "WITH db2 AS (SELECT key,Amount FROM %1) SELECT db2.key,db2.Amount FROM db2 ORDER BY key"},
        {"cte-quoted-database-name", "WITH [DB2] AS (SELECT key,Amount FROM %1)"
                                     " SELECT [db2].key,[db2].Amount FROM [Db2] ORDER BY key"},
        {"cte-materialized", "WITH src AS MATERIALIZED (SELECT key,Amount FROM %1) SELECT * FROM src ORDER BY key"},
        {"cte-not-materialized", "WITH src AS NOT MATERIALIZED (SELECT key,Amount FROM %1) SELECT * FROM src ORDER BY key"},
        {"cte-compound", "WITH src AS (SELECT key,Amount FROM %1 UNION ALL SELECT key,Amount+1000 FROM %1)"
                         " SELECT * FROM src ORDER BY key,Amount"},
        {"cte-aggregate", "WITH src AS (SELECT parent,sum(Amount) AS total FROM %1 GROUP BY parent)"
                          " SELECT * FROM src ORDER BY parent"},
        {"cte-window", "WITH src AS (SELECT key,sum(Amount) OVER (ORDER BY key) AS total FROM %1)"
                       " SELECT * FROM src ORDER BY key"},
        {"recursive-ordinary", "WITH RECURSIVE src AS (SELECT key,Amount FROM %1) SELECT * FROM src ORDER BY key"},
        {"recursive-seed", "WITH RECURSIVE seq(k) AS (SELECT key FROM %1 WHERE key=1 UNION ALL"
                           " SELECT k+1 FROM seq WHERE k<3) SELECT k FROM seq ORDER BY k"},
        {"recursive-step", "WITH RECURSIVE walk(k) AS (VALUES(1) UNION ALL"
                           " SELECT ri.key FROM %1 ri JOIN walk w ON ri.parent=w.k) SELECT k FROM walk ORDER BY k"},
        {"recursive-union", "WITH RECURSIVE walk(k) AS (SELECT key FROM %1 WHERE parent IS NULL UNION"
                            " SELECT ri.key FROM %1 ri JOIN walk w ON ri.parent=w.k) SELECT k FROM walk ORDER BY k"},
        {"recursive-chain", "WITH RECURSIVE src AS (SELECT * FROM %1), walk(k) AS"
                            " (SELECT key FROM src WHERE parent IS NULL UNION ALL"
                            " SELECT src.key FROM src JOIN walk w ON src.parent=w.k) SELECT k FROM walk ORDER BY k"},
        {"recursive-nested", "WITH result AS (WITH RECURSIVE walk(k) AS (VALUES(1) UNION ALL"
                             " SELECT ri.key FROM %1 ri JOIN walk w ON ri.parent=w.k) SELECT k FROM walk)"
                             " SELECT k FROM result ORDER BY k"},
        {"recursive-without-keyword", "WITH walk(k) AS (SELECT key FROM %1 WHERE parent IS NULL UNION ALL"
                                     " SELECT ri.key FROM %1 ri JOIN walk w ON ri.parent=w.k) SELECT k FROM walk ORDER BY k"},
        {"recursive-multiple-arms", "WITH RECURSIVE walk(k) AS (VALUES(1) UNION ALL"
                                   " SELECT ri.key FROM %1 ri JOIN walk w ON ri.parent=w.k AND ri.key=2 UNION ALL"
                                   " SELECT ri.key FROM %1 ri JOIN walk w ON ri.parent=w.k AND ri.key=3)"
                                   " SELECT k FROM walk ORDER BY k"}
    });
}

void QueryExecutorTest::implicitSelect()
{
    checkImplicitSelect();
}

void QueryExecutorTest::checkImplicitSelect(bool expectFallback)
{
    QFETCH(QString, sql);
    QFETCH(bool, connected);
    QFETCH(bool, sameNamedTable);
    if (sameNamedTable)
    {
        QVERIFY(execSql(db, "CREATE TABLE btable(key INTEGER PRIMARY KEY, parent INTEGER, Amount INTEGER)"));
        QVERIFY(execSql(db, "INSERT INTO btable VALUES(99,NULL,990)"));
    }
    if (connected)
    {
        QVERIFY(DBLIST->getByName("db2")->open());
        QVERIFY(DBLIST->getByName("db3")->open());
    }
    QCOMPARE(db->exec("PRAGMA database_list")->getAll().size(), 1);

    checkSelect(sql, false, expectFallback);
}

void QueryExecutorTest::checkSelect(const QString& sql, bool noMetaColumns, bool expectFallback)
{
    int attachmentCount = db->exec("PRAGMA database_list")->getAll().size();

    // Separate connection: the executor under test must perform its own implicit attachments.
    DbSqlite3 reference("reference", db->getPath());
    QVERIFY(reference.open());
    for (const QString& name : {QString("db2"), QString("db3")})
    {
        SqlQueryPtr attach = reference.exec("ATTACH DATABASE ? AS " + name, {DBLIST->getByName(name)->getPath()});
        QVERIFY2(!attach->isError(), qPrintable(attach->getErrorText()));
    }
    SqlQueryPtr native = reference.exec(sql, Db::Flag::PRELOAD);
    QVERIFY2(!native->isError(), qPrintable(native->getErrorText()));
    Rows expected = readRows(native);
    QStringList expectedColumns = native->getColumnNames();
    native.clear();
    QVERIFY(reference.close());

    QueryExecutor executor(db, sql);
    executor.setAsyncMode(false);
    executor.setPreloadResults(true);
    executor.setNoMetaColumns(noMetaColumns);
    executor.setResultsPerPage(-1);
    QSignalSpy failed(&executor, &QueryExecutor::executionFailed);
    QSignalSpy finished(&executor, &QueryExecutor::executionFinished);
    auto releaseResults = qScopeGuard([&] {
        finished.clear();
        executor.releaseResultsAndCleanup();
    });
    executor.exec();
    QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().at(1).toString()));
    QCOMPARE(executor.getEditionForbiddenGlobalReasons().contains(
                 QueryExecutor::EditionForbiddenReason::SMART_EXECUTION_FAILED), expectFallback);
    QCOMPARE(finished.size(), 1);
    QStringList resultColumns;
    QStringList displayNames;
    for (const auto& column : executor.getResultColumns())
    {
        resultColumns << (column->queryExecutorAlias.isEmpty() ? column->displayName : column->queryExecutorAlias);
        displayNames << column->displayName;
    }
    QCOMPARE(displayNames, expectedColumns);
    QCOMPARE(readRows(executor.getResults(), resultColumns), expected);
    QVERIFY(executor.countResults());
    QCOMPARE(executor.getTotalRowsReturned(), qint64(expected.size()));
    finished.clear();
    executor.releaseResultsAndCleanup();
    releaseResults.dismiss();
    QCOMPARE(db->exec("PRAGMA database_list")->getAll().size(), attachmentCount);
}

void QueryExecutorTest::cteControls_data()
{
    QTest::addColumn<QString>("sql");
    QTest::addColumn<int>("mode");
    QList<QPair<QString, QString>> queries = {
        {"view", "SELECT ri.Amount FROM db2.RegInfo ri ORDER BY ri.key"},
        {"forward-reference", "WITH final AS (SELECT key,Amount FROM src), src AS (SELECT * FROM db2.btable)"
                              " SELECT * FROM final ORDER BY key"},
        {"independent", "WITH left_side AS (SELECT key FROM db2.btable), right_side AS (SELECT key,Amount FROM db2.btable)"
                        " SELECT l.key,r.Amount FROM left_side l JOIN right_side r ON l.key=r.key ORDER BY l.key"},
        {"database-name", "WITH db2 AS (SELECT key,Amount FROM db2.btable) SELECT db2.key,db2.Amount FROM db2 ORDER BY key"},
        {"materialized", "WITH src AS MATERIALIZED (SELECT key,Amount FROM db2.btable) SELECT * FROM src ORDER BY key"},
        {"not-materialized", "WITH src AS NOT MATERIALIZED (SELECT key,Amount FROM db2.btable) SELECT * FROM src ORDER BY key"}
    };
    for (const auto& query : queries)
        for (int mode = 0; mode < 3; mode++)
        {
            QString tag = query.first + "/" + QStringList{"manual-attach", "no-metadata", "local-database"}.at(mode);
            QTest::newRow(qPrintable(tag)) << query.second << mode;
        }
}

void QueryExecutorTest::cteControls()
{
    QFETCH(QString, sql);
    QFETCH(int, mode);
    if (mode != 1)
    {
        SqlQueryPtr attach = db->exec("ATTACH DATABASE ? AS db2", {DBLIST->getByName("db2")->getPath()});
        QVERIFY2(!attach->isError(), qPrintable(attach->getErrorText()));
        attach.clear();
        if (mode == 2)
        {
            QVERIFY(execSql(db, "CREATE TABLE btable AS SELECT * FROM db2.btable"));
            QVERIFY(execSql(db, "CREATE VIEW RegInfo AS SELECT * FROM btable"));
            QVERIFY(execSql(db, "DETACH DATABASE db2"));
            sql.replace("db2.btable", "main.btable");
            sql.replace("db2.RegInfo", "main.RegInfo");
        }
    }
    checkSelect(sql, mode == 1);
}

void QueryExecutorTest::viewScopes_data()
{
    addQueryRows({
        {"star", "SELECT * FROM %1 ORDER BY key"},
        {"column", "SELECT ri.key,ri.Amount FROM %1 ri ORDER BY ri.key"},
        {"cte", "WITH src AS (SELECT key,Amount FROM %1) SELECT * FROM src ORDER BY key"}
    }, {"JoinedView", "ScopedView", "InView", "NestedView"});
}

void QueryExecutorTest::viewScopes()
{
    checkImplicitSelect();
}

void QueryExecutorTest::nestedRowIds_data()
{
    addQueryRows({
        {"self-join", "SELECT l.key AS left_key,r.key AS right_key FROM (SELECT * FROM (SELECT * FROM %1) src) l"
                      " JOIN (SELECT * FROM (SELECT * FROM %1) src) r ON r.key=l.key+1 ORDER BY l.key"},
        {"mixed-case", "SELECT l.key AS left_key,r.key AS right_key FROM (SELECT * FROM %1) L"
                        " JOIN (SELECT * FROM %1) R ON r.key=l.key+1 ORDER BY l.key"},
        {"two-databases", "SELECT l.key AS left_key,r.key AS right_key FROM (SELECT * FROM %1) l"
                           " JOIN (SELECT * FROM db3.btable) r ON r.key=l.key+1 ORDER BY l.key"}
    }, {"btable", "RegInfo", "NestedView"});
}

void QueryExecutorTest::nestedRowIds()
{
    QFETCH(QString, sql);
    checkImplicitSelect();
    if (QTest::currentTestFailed())
        return;

    QueryExecutor executor(db, sql);
    executor.setAsyncMode(false);
    executor.setPreloadResults(true);
    QSignalSpy failed(&executor, &QueryExecutor::executionFailed);
    auto releaseResults = qScopeGuard([&] {executor.releaseResultsAndCleanup();});
    executor.exec();
    QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().at(1).toString()));
    QVERIFY(!executor.getEditionForbiddenGlobalReasons().contains(QueryExecutor::EditionForbiddenReason::SMART_EXECUTION_FAILED));
    auto rowIds = executor.getRowIdResultColumns();
    QCOMPARE(rowIds.size(), 2);
    QHash<QString, QString> resultAliases;
    for (const auto& column : executor.getResultColumns())
        resultAliases[column->displayName] = column->queryExecutorAlias;

    auto rows = executor.getResults()->getAll();
    QVERIFY(!rows.isEmpty());
    for (const auto& row : rows)
        for (const auto& rowId : rowIds)
        {
            bool left = rowId->tableAlias.compare("l", Qt::CaseInsensitive) == 0;
            QVERIFY(left || rowId->tableAlias.compare("r", Qt::CaseInsensitive) == 0);
            QCOMPARE(rowId->queryExecutorAliasToColumn.size(), 1);
            QString rowIdAlias = *rowId->queryExecutorAliasToColumn.keyBegin();
            QString keyAlias = resultAliases.value(left ? "left_key" : "right_key");
            QVERIFY(!keyAlias.isEmpty());
            QCOMPARE(row->value(rowIdAlias).toLongLong(), row->value(keyAlias).toLongLong());
        }
}

void QueryExecutorTest::metadataFallback_data()
{
    addQueryRows({
        {"direct", "SELECT key,Amount FROM %1 ORDER BY key"},
        {"cte", "WITH final AS (SELECT * FROM src), src AS (SELECT key,Amount FROM %1)"
                " SELECT * FROM final ORDER BY key"},
        {"materialized", "WITH src AS MATERIALIZED (SELECT key,Amount FROM %1) SELECT * FROM src ORDER BY key"}
    });
}

void QueryExecutorTest::metadataFallback()
{
    QFETCH(QString, sql);
    QFETCH(bool, connected);
    QFETCH(bool, sameNamedTable);
    if (connected)
        QVERIFY(DBLIST->getByName("db2")->open());
    if (sameNamedTable)
    {
        QVERIFY(execSql(db, "CREATE TABLE btable(key INTEGER PRIMARY KEY, parent INTEGER, Amount INTEGER)"));
        QVERIFY(execSql(db, "INSERT INTO btable VALUES(99,NULL,990)"));
    }
    FailMetadataStep step;
    QueryExecutor::registerStep(QueryExecutor::AFTER_REPLACED_COLUMNS, &step);
    auto deregisterStep = qScopeGuard([&] {QueryExecutor::deregisterStep(QueryExecutor::AFTER_REPLACED_COLUMNS, &step);});
    checkSelect(sql, false, true);
}

void QueryExecutorTest::implicitCteDml_data()
{
    addQueryRows({
        {"cte-insert", "WITH src AS (SELECT key,Amount FROM %1) INSERT INTO destination SELECT * FROM src"},
        {"cte-update", "WITH src AS (SELECT key,Amount FROM %1), final AS (SELECT * FROM src)"
                       " UPDATE destination SET Amount=(SELECT Amount FROM final WHERE final.key=destination.key)"
                       " WHERE key IN (SELECT key FROM final)"},
        {"cte-delete", "WITH src AS (WITH inner_src AS (SELECT key FROM %1) SELECT * FROM inner_src)"
                       " DELETE FROM destination WHERE key IN (SELECT key FROM src)"}
    });
}

void QueryExecutorTest::implicitCteDml()
{
    QFETCH(QString, sql);
    QFETCH(bool, connected);
    QFETCH(bool, sameNamedTable);
    if (sameNamedTable)
    {
        QVERIFY(execSql(db, "CREATE TABLE btable(key INTEGER PRIMARY KEY, parent INTEGER, Amount INTEGER)"));
        QVERIFY(execSql(db, "INSERT INTO btable VALUES(99,NULL,990)"));
    }
    if (connected)
        QVERIFY(DBLIST->getByName("db2")->open());

    if (!sql.contains("INSERT INTO"))
        QVERIFY(execSql(db, "INSERT INTO destination SELECT * FROM atable"));

    // Validate SQLite syntax and expected changes, then roll back the disposable reference execution.
    SqlQueryPtr attach = db->exec("ATTACH DATABASE ? AS db2", {DBLIST->getByName("db2")->getPath()});
    QVERIFY2(!attach->isError(), qPrintable(attach->getErrorText()));
    attach.clear();
    QVERIFY(execSql(db, "SAVEPOINT reference"));
    QVERIFY(execSql(db, sql));
    Rows expected = readRows(db->exec("SELECT * FROM destination ORDER BY key", Db::Flag::PRELOAD));
    QVERIFY(execSql(db, "ROLLBACK TO reference"));
    QVERIFY(execSql(db, "RELEASE reference"));
    QVERIFY(execSql(db, "DETACH DATABASE db2"));
    QCOMPARE(db->exec("PRAGMA database_list")->getAll().size(), 1);

    QueryExecutor executor(db, sql);
    executor.setAsyncMode(false);
    executor.setPreloadResults(true);
    QSignalSpy failed(&executor, &QueryExecutor::executionFailed);
    auto releaseResults = qScopeGuard([&] {executor.releaseResultsAndCleanup();});
    executor.exec();
    QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().at(1).toString()));
    QCOMPARE(readRows(db->exec("SELECT * FROM destination ORDER BY key", Db::Flag::PRELOAD)), expected);
    executor.releaseResultsAndCleanup();
    releaseResults.dismiss();
    QCOMPARE(db->exec("PRAGMA database_list")->getAll().size(), 1);
}

void QueryExecutorTest::simpleExecutionAfterConnectionChange_data()
{
    QTest::addColumn<bool>("clearConnectionFirst");
    QTest::newRow("switch-connection") << false;
    QTest::newRow("clear-connection") << true;
}

void QueryExecutorTest::simpleExecutionAfterConnectionChange()
{
    QFETCH(bool, clearConnectionFirst);

    QScopedPointer<Db> previousDb(db->clone());
    QVERIFY(previousDb->openQuiet());
    QVERIFY(execSql(previousDb.data(), "CREATE TEMP TABLE connection_marker(value INTEGER)"));
    QVERIFY(execSql(previousDb.data(), "INSERT INTO connection_marker VALUES(11)"));
    QVERIFY(execSql(db, "CREATE TEMP TABLE connection_marker(value INTEGER)"));
    QVERIFY(execSql(db, "INSERT INTO connection_marker VALUES(22)"));

    QueryExecutor executor(previousDb.data(), "SELECT value FROM connection_marker");
    executor.setAsyncMode(false);
    executor.setPreloadResults(true);
    executor.setForceSimpleMode(true);
    QSignalSpy failed(&executor, &QueryExecutor::executionFailed);
    QSignalSpy finished(&executor, &QueryExecutor::executionFinished);
    auto releaseResults = qScopeGuard([&] {
        finished.clear();
        executor.releaseResultsAndCleanup();
    });

    executor.exec();
    QVERIFY(failed.isEmpty());
    QCOMPARE(finished.size(), 1);
    QCOMPARE(readRows(executor.getResults()), Rows({{11}}));
    finished.clear();
    executor.releaseResultsAndCleanup();

    // The old connection may be destroyed before the next simple execution.
    executor.setDb(clearConnectionFirst ? nullptr : db);
    if (clearConnectionFirst)
        executor.setDb(db);
    QVERIFY(previousDb->closeQuiet());
    previousDb.reset();

    executor.exec();
    QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().at(1).toString()));
    QCOMPARE(finished.size(), 1);
    QCOMPARE(readRows(executor.getResults()), Rows({{22}}));
}

void QueryExecutorTest::affectedRowsAvailableAfterReturningCompletes()
{
    QVERIFY(execSql(db, "CREATE TEMP TABLE returning_count(id INTEGER PRIMARY KEY, value INTEGER)"));
    QVERIFY(execSql(db, "INSERT INTO returning_count VALUES(1,0),(2,0),(3,0)"));
    auto dropTable = qScopeGuard([&] {db->exec("DROP TABLE returning_count");});

    auto statement = db->prepare("UPDATE returning_count SET value=value+1 WHERE id <= :lastId RETURNING id");
    statement->setArgs(QHash<QString, QVariant>{{":lastId", 2}});
    QVERIFY(statement->execute());
    QCOMPARE(statement->rowsAffected(), qint64(0));
    const Rows firstRows = readRows(statement);
    QCOMPARE(firstRows.size(), 2);
    QVERIFY(firstRows.contains({1}));
    QVERIFY(firstRows.contains({2}));
    QCOMPARE(statement->rowsAffected(), qint64(2));

    statement->setArgs(QHash<QString, QVariant>{{":lastId", 1}});
    QVERIFY(statement->execute());
    QCOMPARE(statement->rowsAffected(), qint64(0));
    QCOMPARE(readRows(statement), Rows({{1}}));
    QCOMPARE(statement->rowsAffected(), qint64(1));
}

void QueryExecutorTest::preparedReturningCanBeReusedAfterReopen()
{
    auto statement = db->prepare("UPDATE atable SET Amount=Amount+1 WHERE key <= :lastKey RETURNING key");
    statement->setArgs(QHash<QString, QVariant>{{":lastKey", 2}});
    QVERIFY(statement->execute());
    QCOMPARE(readRows(statement).size(), 2);
    QCOMPARE(statement->rowsAffected(), qint64(2));

    QVERIFY(db->closeQuiet());
    QCOMPARE(readRows(statement).size(), 2); // Already loaded rows are independent of the connection.
    QVERIFY(db->openQuiet());

    statement->setArgs(QHash<QString, QVariant>{{":lastKey", 1}});
    QVERIFY(statement->execute());
    const Rows rows = readRows(statement);
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.constFirst().constFirst().toInt(), 1);
    QCOMPARE(statement->getColumnNames(), QStringList({"key"}));
    QCOMPARE(statement->rowsAffected(), qint64(1));

    QVERIFY(db->closeQuiet());
    QVERIFY(!statement->execute());
    QVERIFY(statement->isError());
    QVERIFY(!statement->hasNext());
    QCOMPARE(statement->rowsAffected(), qint64(0));
    QVERIFY(db->openQuiet());
    QVERIFY(statement->execute());
    QVERIFY(!statement->isError());
    QCOMPARE(readRows(statement), rows);
    QCOMPARE(statement->rowsAffected(), qint64(1));
}

void QueryExecutorTest::preparedReturningCanBeReusedAfterError()
{
    auto statement = db->prepare("INSERT INTO atable VALUES(?, 500) RETURNING key");
    statement->setArgs(QList<QVariant>{1});
    QVERIFY(!statement->execute());
    QVERIFY(statement->isError());
    QCOMPARE(statement->rowsAffected(), qint64(0));

    statement->setArgs(QList<QVariant>{5});
    QVERIFY2(statement->execute(), qPrintable(statement->getErrorText()));
    QCOMPARE(readRows(statement), Rows({{5}}));
    QCOMPARE(statement->rowsAffected(), qint64(1));
    QVERIFY(db->closeQuiet());
}

void QueryExecutorTest::pendingReturningResetReportsErrorAndReleasesHandle()
{
    QVERIFY(execSql(db, "CREATE TABLE child(parent_key REFERENCES atable(key) DEFERRABLE INITIALLY DEFERRED)"));
    auto statement = db->prepare("INSERT INTO child VALUES(?) RETURNING parent_key");
    statement->setArgs(QList<QVariant>{99});
    QVERIFY(statement->execute());
    QVERIFY(statement->hasNext());

    statement->setArgs(QList<QVariant>{1});
    QVERIFY(!statement->execute());
    QVERIFY(statement->getErrorText().contains("FOREIGN KEY"));
    QVERIFY(!statement->hasNext());
    QCOMPARE(statement->rowsAffected(), qint64(0));
    QVERIFY(db->closeQuiet());

    QVERIFY(db->openQuiet());
    QVERIFY2(statement->execute(), qPrintable(statement->getErrorText()));
    QCOMPARE(readRows(statement), Rows({{1}}));
    QCOMPARE(statement->rowsAffected(), qint64(1));
}

void QueryExecutorTest::preparedReturningQueryFailsAfterConnectionIsDestroyed()
{
    QScopedPointer<Db> connection(db->clone());
    QVERIFY(connection->openQuiet());
    auto statement = connection->prepare("UPDATE atable SET Amount=Amount+1 WHERE key=1 RETURNING key");
    QVERIFY(statement->execute());
    QCOMPARE(readRows(statement), Rows({{1}}));
    QCOMPARE(statement->rowsAffected(), qint64(1));

    connection.reset();
    QVERIFY(!statement->execute());
    QVERIFY(statement->isError());
    QVERIFY(!statement->hasNext());
    QCOMPARE(statement->rowsAffected(), qint64(0));
}

void QueryExecutorTest::metadataFallbackCountsCompletedReturning()
{
    QVERIFY(execSql(db, "CREATE TEMP TABLE returning_fallback(id INTEGER PRIMARY KEY, value INTEGER)"));
    QVERIFY(execSql(db, "INSERT INTO returning_fallback VALUES(1,0),(2,0),(3,0)"));
    auto dropTable = qScopeGuard([&] {db->exec("DROP TABLE returning_fallback");});

    FailMetadataStep step;
    QueryExecutor::registerStep(QueryExecutor::AFTER_REPLACED_COLUMNS, &step);
    auto deregisterStep = qScopeGuard([&] {QueryExecutor::deregisterStep(QueryExecutor::AFTER_REPLACED_COLUMNS, &step);});

    QueryExecutor executor(db, "WITH picked AS (SELECT id FROM returning_fallback WHERE id <= 2) "
                              "UPDATE returning_fallback SET value=value+1 WHERE id IN (SELECT id FROM picked) RETURNING id");
    executor.setAsyncMode(false);
    QSignalSpy failure(&executor, &QueryExecutor::executionFailed);
    QSignalSpy finished(&executor, &QueryExecutor::executionFinished);
    executor.exec();
    QVERIFY2(failure.isEmpty(), failure.isEmpty() ? "" : qPrintable(failure.first().at(1).toString()));
    QCOMPARE(finished.size(), 1);
    QVERIFY(executor.wasDataModifyingQuery());
    QVERIFY(executor.isRowManualCountingRequired());
    QCOMPARE(executor.getRowsAffected(), qint64(2));
    const Rows rows = readRows(executor.getResults());
    QCOMPARE(rows.size(), 2);
    QVERIFY(rows.contains({1}));
    QVERIFY(rows.contains({2}));
}

void QueryExecutorTest::simpleModeCompletesReturningBeforeNextStatement_data()
{
    QTest::addColumn<int>("parent");
    QTest::addColumn<bool>("valid");
    QTest::newRow("valid reference") << 1 << true;
    QTest::newRow("deferred foreign key failure") << 99 << false;
}

void QueryExecutorTest::simpleModeCompletesReturningBeforeNextStatement()
{
    QFETCH(int, parent);
    QFETCH(bool, valid);

    QVERIFY(execSql(db, "CREATE TABLE child(parent_key REFERENCES atable(key) DEFERRABLE INITIALLY DEFERRED)"));
    QueryExecutor executor(db, QString("INSERT INTO child VALUES(%1) RETURNING parent_key; "
                                      "SELECT count(*) FROM child").arg(parent));
    executor.setAsyncMode(false);
    executor.setForceSimpleMode(true);
    QSignalSpy failure(&executor, &QueryExecutor::executionFailed);
    QSignalSpy finished(&executor, &QueryExecutor::executionFinished);
    executor.exec();
    QCOMPARE(finished.size(), valid ? 1 : 0);
    QCOMPARE(failure.size(), valid ? 0 : 1);
    if (valid)
        QCOMPARE(executor.getResults()->getSingleCell().toInt(), 1);
    else
        QVERIFY(failure.constFirst().at(1).toString().contains("FOREIGN KEY"));

    QCOMPARE(db->exec("SELECT count(*) FROM child")->getSingleCell().toInt(), valid ? 1 : 0);
}

void QueryExecutorTest::recognizesBomAtStatementTokenBoundaries_data()
{
    QTest::addColumn<bool>("simple");
    QTest::newRow("parsed execution") << false;
    QTest::newRow("simple execution") << true;
}

void QueryExecutorTest::recognizesBomAtStatementTokenBoundaries()
{
    QFETCH(bool, simple);
    const QChar bom(QChar::ByteOrderMark);
    const QString sql = QString("/* start */%1WITH picked(k) AS (SELECT 1)%1UPDATE atable "
                                "SET Amount=Amount+1 WHERE key IN (SELECT k FROM picked) RETURNING key").arg(bom);
    QVERIFY(execSql(db, "CREATE TABLE audit(k)"));
    QVERIFY(execSql(db, "CREATE TRIGGER audit_write AFTER UPDATE ON atable "
                        "BEGIN INSERT INTO audit VALUES(new.key),(new.key); END"));

    QueryExecutor executor(db, sql);
    executor.setAsyncMode(false);
    executor.setForceSimpleMode(simple);
    QSignalSpy failure(&executor, &QueryExecutor::executionFailed);
    QSignalSpy finished(&executor, &QueryExecutor::executionFinished);
    executor.exec();
    QVERIFY2(failure.isEmpty(), failure.isEmpty() ? "" : qPrintable(failure.constFirst().at(1).toString()));
    QCOMPARE(finished.size(), 1);
    QCOMPARE(executor.getEditionForbiddenGlobalReasons().contains(QueryExecutor::EditionForbiddenReason::SMART_EXECUTION_FAILED), simple);
    QVERIFY(executor.wasDataModifyingQuery());
    QCOMPARE(executor.getRowsAffected(), qint64(1));
    QCOMPARE(readRows(executor.getResults()), Rows({{1}}));
    QCOMPARE(db->exec("SELECT count(*) FROM audit")->getSingleCell().toInt(), 2);
}

void QueryExecutorTest::returningRetainsOnlyRequestedRows_data()
{
    QTest::addColumn<bool>("simple");
    QTest::addColumn<int>("rowLimit");
    QTest::addColumn<int>("retained");
    QTest::newRow("parsed execution, limited") << false << 1 << 1;
    QTest::newRow("simple execution, limited") << true << 1 << 1;
    QTest::newRow("parsed execution, unlimited") << false << -1 << 4;
    QTest::newRow("simple execution, unlimited") << true << -1 << 4;
}

void QueryExecutorTest::returningRetainsOnlyRequestedRows()
{
    QFETCH(bool, simple);
    QFETCH(int, rowLimit);
    QFETCH(int, retained);

    QueryExecutor executor(db, "UPDATE atable SET Amount=Amount+1 RETURNING key, zeroblob(65536)");
    executor.setAsyncMode(false);
    executor.setForceSimpleMode(simple);
    executor.setResultsPerPage(rowLimit);
    QSignalSpy failure(&executor, &QueryExecutor::executionFailed);
    QSignalSpy finished(&executor, &QueryExecutor::executionFinished);
    executor.exec();
    QVERIFY2(failure.isEmpty(), failure.isEmpty() ? "" : qPrintable(failure.constFirst().at(1).toString()));
    QCOMPARE(finished.size(), 1);
    QCOMPARE(executor.getRowsAffected(), qint64(4));
    const Rows rows = readRows(executor.getResults());
    QCOMPARE(rows.size(), retained);
    for (const auto& row : rows)
        QCOMPARE(row.at(1).toByteArray().size(), 65536);

    QCOMPARE(db->exec("SELECT count(*) FROM atable WHERE Amount=key*100+1")->getSingleCell().toInt(), 4);
}

QTEST_GUILESS_MAIN(QueryExecutorTest)

#include "tst_queryexecutortest.moc"
