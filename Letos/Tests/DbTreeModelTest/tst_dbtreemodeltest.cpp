#include "dbtree/dbtreemodel.h"
#include "dbtree/dbtreeitemfactory.h"
#include "dbtree/dbtreeview.h"
#include "configmock.h"
#include "dbmanagermock.h"
#include "dbsqlite3mock.h"
#include "letos.h"
#include "mocks.h"
#include "uiconfig.h"
#include <QApplication>
#include <QDateTime>
#include <QMimeData>
#include <QtTest>
#include <algorithm>
#include <memory>

class TreeDbManagerMock : public DbManagerMock
{
    public:
        void addDbObject(Db* db)
        {
            dbObjects << db;
            emit dbAdded(db);
        }

        QList<Db*> getDbList() override
        {
            return dbObjects;
        }

        void removeDb(Db* db) override
        {
            dbObjects.removeOne(db);
            emit dbRemoved(db);
        }

        Db* getByName(const QString& name, Qt::CaseSensitivity cs = Qt::CaseInsensitive) override
        {
            for (Db* db : dbObjects)
            {
                if (db->getName().compare(name, cs) == 0)
                    return db;
            }
            return nullptr;
        }

        bool renameDb(Db* db, const QString& newName) override
        {
            QString oldName = db->getName();
            db->setName(newName);
            emit dbUpdated(oldName, db);
            return true;
        }

    private:
        QList<Db*> dbObjects;
};

class TreeConfigMock : public ConfigMock
{
    public:
        QStringList permanentDatabases;

        QList<CfgDbPtr> dbList() override
        {
            QList<CfgDbPtr> registered;
            for (const auto& name : permanentDatabases)
            {
                auto db = CfgDbPtr::create();
                db->name = name;
                registered.append(db);
            }
            return registered;
        }

        void storeGroups(const QList<DbGroupPtr>& groups) override
        {
            savedGroups = groups;
            sortByStoredOrder(savedGroups);
        }

        QList<DbGroupPtr> getGroups() override
        {
            return savedGroups;
        }

    private:
        static void sortByStoredOrder(QList<DbGroupPtr>& groups)
        {
            std::sort(groups.begin(), groups.end(), [](const DbGroupPtr& left, const DbGroupPtr& right)
            {
                return left->order < right->order;
            });
            for (const auto& group : groups)
                sortByStoredOrder(group->childs);
        }

        QList<DbGroupPtr> savedGroups;
};

class DbTreeModelTest : public QObject
{
    Q_OBJECT

    private:
        using Order = DbTreeModel::DatabaseSortOrder;

        static QStringList childNames(const QStandardItem* parent)
        {
            QStringList names;
            for (int row = 0; row < parent->rowCount(); ++row)
                names.append(parent->child(row)->text());
            return names;
        }

        static void setModel(DbTreeView& view, DbTreeModel& model)
        {
            view.setModel(&model);
            model.setTreeView(&view);
        }

    private slots:
        void initTestCase()
        {
            initMocks();
        }

        void cleanup()
        {
            CFG_UI.DbList.SortDatabases.reset();
            CFG_UI.DbList.LastDatabaseUse.reset();
        }

        void renameUpdatesNestedDatabaseReferences()
        {
            auto* dbManager = new TreeDbManagerMock();
            LETOS->setDbManager(dbManager);

            DbSqlite3Mock db("original_name");
            dbManager->addDbObject(&db);

            DbTreeModel model;
            DbTreeItem* dbItem = DbTreeItemFactory::createDb(db.getName(), &model);
            DbTreeItem* tablesItem = DbTreeItemFactory::createTables(&model);
            DbTreeItem* tableItem = DbTreeItemFactory::createTable("demo_table", &model);
            DbTreeItem* columnsItem = DbTreeItemFactory::createColumns(&model);
            DbTreeItem* columnItem = DbTreeItemFactory::createColumn("id", &model);

            dbItem->setDb(&db);
            tableItem->setDb(&db);
            columnItem->setDb(&db);

            columnsItem->appendRow(columnItem);
            tableItem->appendRow(columnsItem);
            tablesItem->appendRow(tableItem);
            dbItem->appendRow(tablesItem);
            model.root()->appendRow(dbItem);

            QCOMPARE(tableItem->getDb(), &db);
            QCOMPARE(columnItem->getDb(), &db);

            QVERIFY(dbManager->renameDb(&db, "renamed_name"));

            QCOMPARE(tableItem->getDb(), &db);
            QCOMPARE(columnItem->getDb(), &db);
        }

        void manualOrderSurvivesSavingAlphabeticalTree()
        {
            auto* config = new TreeConfigMock();
            LETOS->setConfig(config);
            auto* dbManager = new TreeDbManagerMock();
            LETOS->setDbManager(dbManager);

            DbSqlite3Mock zebra("Zebra");
            DbSqlite3Mock apple("apple");
            DbSqlite3Mock zulu("Zulu");
            DbSqlite3Mock beta("beta");
            DbSqlite3Mock mango("mango");
            DbSqlite3Mock avocado("Avocado");

            const QStringList manualRoot{"Zebra", "Work", "apple"};
            const QStringList sortedRoot{"apple", "Work", "Zebra"};
            const QStringList manualGroup{"Zulu", "Nested", "beta"};
            const QStringList sortedGroup{"beta", "Nested", "Zulu"};
            const QStringList manualNested{"mango", "Avocado"};
            const QStringList sortedNested{"Avocado", "mango"};

            {
                DbTreeModel model;
                DbTreeView view;
                setModel(view, model);
                auto addDb = [&](Db* db)
                {
                    dbManager->addDbObject(db);
                    return model.findItem(DbTreeItem::Type::DB, db);
                };

                auto* zebraItem = addDb(&zebra);
                auto* group = model.createGroup("Work");
                addDb(&apple);
                model.move(addDb(&zulu), group);
                auto* nested = model.createGroup("Nested", group);
                model.move(addDb(&beta), group);
                model.move(addDb(&mango), nested);
                model.move(addDb(&avocado), nested);

                auto* tables = DbTreeItemFactory::createTables(&model);
                zebraItem->appendRow(tables);
                tables->appendRow(DbTreeItemFactory::createTable("z_table", &model));
                tables->appendRow(DbTreeItemFactory::createTable("a_table", &model));

                view.setCurrentItem(zebraItem);
                QCOMPARE(childNames(model.root()), manualRoot);
                QCOMPARE(childNames(group), manualGroup);
                QCOMPARE(childNames(nested), manualNested);

                static_cast<CfgEntry&>(CFG_UI.DbList.SortDatabases).set(true);
                QCOMPARE(childNames(model.root()), sortedRoot);
                QCOMPARE(childNames(group), sortedGroup);
                QCOMPARE(childNames(nested), sortedNested);
                QCOMPARE(childNames(tables), (QStringList{"z_table", "a_table"}));
                QCOMPARE(view.currentItem(), zebraItem);
                model.storeGroups();
            }

            DbTreeModel restored;
            DbTreeView view;
            setModel(view, restored);
            restored.loadDbList();

            auto* group = restored.findItem(DbTreeItem::Type::DIR, "Work");
            auto* nested = restored.findItem(DbTreeItem::Type::DIR, "Nested");
            QVERIFY(group);
            QVERIFY(nested);
            QCOMPARE(childNames(restored.root()), sortedRoot);
            QCOMPARE(childNames(group), sortedGroup);
            QCOMPARE(childNames(nested), sortedNested);

            restored.setDatabaseSortOrder(Order::Manual);
            QCOMPARE(childNames(restored.root()), manualRoot);
            QCOMPARE(childNames(group), manualGroup);
            QCOMPARE(childNames(nested), manualNested);

            restored.setDatabaseSortOrder(Order::Alphabetical);
            dbManager->removeDb(&zulu);
            QCOMPARE(childNames(group), (QStringList{"Nested", "beta"}));
            auto* zebraItem = restored.findItem(DbTreeItem::Type::DB, &zebra);
            std::unique_ptr<QMimeData> drag(restored.mimeData({zebraItem->index()}));
            QVERIFY(restored.dropMimeData(drag.get(), Qt::MoveAction, -1, 0, nested->index()));
            QCOMPARE(zebraItem->parentItem(), nested);
            QCOMPARE(childNames(nested), (QStringList{"Avocado", "mango", "Zebra"}));
            QVERIFY(dbManager->renameDb(&zebra, "aaa"));
            QCOMPARE(childNames(nested), (QStringList{"aaa", "Avocado", "mango"}));

            restored.setDatabaseSortOrder(Order::Manual);
            QCOMPARE(childNames(restored.root()), (QStringList{"Work", "apple"}));
            QCOMPARE(childNames(nested), (QStringList{"mango", "Avocado", "aaa"}));
        }

        void recentlyUsedOrderSurvivesSavingAndRenaming()
        {
            auto* config = new TreeConfigMock();
            LETOS->setConfig(config);
            auto* dbManager = new TreeDbManagerMock();
            LETOS->setDbManager(dbManager);

            DbSqlite3Mock zulu("Zulu");
            DbSqlite3Mock delta("Delta");
            DbSqlite3Mock alpha("alpha");
            DbSqlite3Mock beta("Beta");
            DbSqlite3Mock temporary("Temporary");
            config->permanentDatabases = {"Zulu", "Delta", "alpha", "Beta"};
            const auto older = QDateTime::currentMSecsSinceEpoch() - 60000;
            CFG_UI.DbList.LastDatabaseUse.set({{"alpha", older}});

            {
                DbTreeModel model;
                DbTreeView view;
                setModel(view, model);
                for (auto* db : {&zulu, &delta, &alpha, &beta, &temporary})
                    dbManager->addDbObject(db);

                model.recordDatabaseUse(&beta);
                QCOMPARE(childNames(model.root()), (QStringList{"Zulu", "Delta", "alpha", "Beta", "Temporary"}));
                model.setDatabaseSortOrder(Order::RecentlyUsed);
                QCOMPARE(childNames(model.root()), (QStringList{"Beta", "alpha", "Zulu", "Delta", "Temporary"}));

                model.recordDatabaseUse(&temporary);
                QVERIFY(dbManager->renameDb(&beta, "Renamed"));
                config->permanentDatabases.replaceInStrings("Beta", "Renamed");
                model.storeGroups();
                const auto savedUse = CFG_UI.DbList.LastDatabaseUse.get();
                QCOMPARE(savedUse.value("alpha").toLongLong(), older);
                QVERIFY(savedUse.value("Renamed").toLongLong() > older);
                QVERIFY(!savedUse.contains("Beta"));
                QVERIFY(!savedUse.contains("Temporary"));
            }

            dbManager->removeDb(&temporary);
            DbTreeModel restored;
            DbTreeView view;
            setModel(view, restored);
            restored.loadDbList();
            QCOMPARE(restored.getDatabaseSortOrder(), Order::RecentlyUsed);
            QCOMPARE(childNames(restored.root()), (QStringList{"Renamed", "alpha", "Zulu", "Delta"}));

            dbManager->removeDb(&beta);
            config->permanentDatabases.removeAll("Renamed");
            DbSqlite3Mock replacement("Renamed");
            dbManager->addDbObject(&replacement);
            config->permanentDatabases.append("Renamed");
            QCOMPARE(childNames(restored.root()), (QStringList{"alpha", "Zulu", "Delta", "Renamed"}));
            restored.storeGroups();
            QVERIFY(!CFG_UI.DbList.LastDatabaseUse.get().contains("Renamed"));

            restored.setDatabaseSortOrder(Order::Alphabetical);
            QCOMPARE(childNames(restored.root()), (QStringList{"alpha", "Delta", "Renamed", "Zulu"}));
            restored.setDatabaseSortOrder(Order::Manual);
            QCOMPARE(childNames(restored.root()), (QStringList{"Zulu", "Delta", "alpha", "Renamed"}));
        }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    DbTreeModelTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_dbtreemodeltest.moc"
