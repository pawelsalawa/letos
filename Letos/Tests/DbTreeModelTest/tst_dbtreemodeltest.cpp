#include "dbtree/dbtreemodel.h"
#include "dbtree/dbtreeitemfactory.h"
#include "dbmanagermock.h"
#include "dbsqlite3mock.h"
#include "letos.h"
#include "mocks.h"
#include <QApplication>
#include <QtTest>

class RenamingDbManagerMock : public DbManagerMock
{
    public:
        void addDbObject(Db* db)
        {
            dbObjects << db;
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

class DbTreeModelTest : public QObject
{
    Q_OBJECT

    private slots:
        void initTestCase()
        {
            initMocks();
        }

        void renameUpdatesNestedDatabaseReferences()
        {
            auto* dbManager = new RenamingDbManagerMock();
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
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    DbTreeModelTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_dbtreemodeltest.moc"
