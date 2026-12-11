#include "datagrid/fkcombobox.h"
#include "datagrid/sqlquerymodel.h"
#include "datagrid/sqlquerymodelcolumn.h"
#include "datagrid/sqlqueryview.h"
#include "datagrid/sqltablemodel.h"
#include "iconmanager.h"
#include "letos.h"
#include "common/utils.h"
#include "common/utils_sql.h"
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
#include <QLineEdit>
#include <QPointer>
#include <QScopedPointer>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

static QtMessageHandler previousMessageHandler = nullptr;

class FkComboBoxTest : public QObject
{
    Q_OBJECT

    private:
        static constexpr int REFERENCED_ROWS = 200;

        enum class TypingPhase
        {
            DuringLoad,
            AfterLoad,
            AfterLoadUsingF2
        };

        QScopedPointer<QTemporaryDir> directory;
        QScopedPointer<DbSqlite3> db;

        void verifyFkTyping(const QString& text, TypingPhase phase, bool expectMatch = false)
        {
            SqlTableModel model;
            SqlQueryView view;
            model.setDb(db.data());
            model.setDatabaseAndTable(QString(), "child");
            model.setView(&view);
            QSignalSpy gridLoaded(&model, &SqlQueryModel::executionSuccessful);
            model.executeQuery();
            view.resize(640, 240);
            view.show();
            QTRY_COMPARE_WITH_TIMEOUT(gridLoaded.size(), 1, 5000);
            QCOMPARE(model.rowCount(), 1);
            QCOMPARE(model.columnCount(), 2);

            view.setCurrentIndex(model.index(0, 1));
            view.setFocus(Qt::OtherFocusReason);
            const bool useF2 = phase == TypingPhase::AfterLoadUsingF2;
            if (useF2)
                QTest::keyClick(&view, Qt::Key_F2, Qt::NoModifier, 0);
            else
                QTest::keyClicks(&view, text.left(1), Qt::NoModifier, 0);

            QPointer<FkComboBox> combo = view.findChild<FkComboBox*>();
            QVERIFY(combo);
            QVERIFY(combo->lineEdit());
            auto* comboModel = qobject_cast<SqlQueryModel*>(combo->model());
            QVERIFY(comboModel);
            QVERIFY(!comboModel->isAllDataLoaded());
            QSignalSpy fkLoaded(comboModel, &SqlQueryModel::executionSuccessful);

            const QString remainingText = useF2 ? text : text.mid(1);
            bool typedDuringLoad = false;
            if (phase == TypingPhase::DuringLoad)
            {
                connect(comboModel, &SqlQueryModel::aboutToLoadResults, combo, [&]
                {
                    // The combo snapshots its text on this signal. The model processes queued events while loading rows.
                    QTimer::singleShot(0, combo, [&]
                    {
                        QVERIFY(!comboModel->isAllDataLoaded());
                        QTest::keyClicks(combo->lineEdit(), remainingText, Qt::NoModifier, 0);
                        QCOMPARE(combo->lineEdit()->text(), text);
                        typedDuringLoad = true;
                    });
                });
            }

            QTRY_COMPARE_WITH_TIMEOUT(fkLoaded.size(), 1, 5000);
            QVERIFY(combo);
            if (phase == TypingPhase::DuringLoad)
                QVERIFY(typedDuringLoad);
            else
                QTest::keyClicks(combo->lineEdit(), remainingText, Qt::NoModifier, 0);

            QCOMPARE(combo->lineEdit()->text(), text);
            if (expectMatch)
            {
                QVERIFY(combo->currentIndex() >= 0);
                QCOMPARE(combo->currentData(Qt::DisplayRole).toString(), text);
            }
            else
                QCOMPARE(combo->currentIndex(), -1);
        }

        void loadFixture()
        {
            directory.reset(new QTemporaryDir());
            QVERIFY(directory->isValid());
            db.reset(new DbSqlite3("fixture", directory->filePath("fk-editor.db"), {{DB_PURE_INIT, true}}));
            QVERIFY(db->openQuiet());
            QVERIFY(!db->exec("CREATE TABLE parent(id TEXT PRIMARY KEY, note TEXT)")->isError());
            QVERIFY(!db->exec("CREATE TABLE child(id INTEGER PRIMARY KEY, parent_id TEXT REFERENCES parent(id))")->isError());
            QVERIFY(!db->exec("INSERT INTO child(id, parent_id) VALUES (1, NULL)")->isError());
            QVERIFY(!db->exec("BEGIN")->isError());
            for (int i = 0; i < REFERENCED_ROWS; i++)
            {
                const QString sql = QStringLiteral("INSERT INTO parent VALUES('k%1','note-%1')").arg(i, 6, 10, QLatin1Char('0'));
                QVERIFY2(!db->exec(sql)->isError(), qPrintable(db->getErrorText()));
            }
            QVERIFY(!db->exec("COMMIT")->isError());
        }

    private slots:
        void initTestCase()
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
            auto* plugins = new PluginManagerImpl();
            LETOS->setPluginManager(plugins);
            auto* manager = new DbManagerImpl();
            LETOS->setDbManager(manager);
            manager->init();
            static_cast<PluginManager*>(plugins)->registerPluginType<DbPlugin>("Database support");
            QVERIFY(plugins->loadBuiltInPlugin(new DbPluginSqlite3()));
            IconManager::getInstance();
            Icon::init();
            previousMessageHandler = qInstallMessageHandler([](QtMsgType type, const QMessageLogContext& context, const QString& message)
            {
                if (type == QtWarningMsg && message.startsWith("No file path for icon"))
                    return;
                if (previousMessageHandler)
                    previousMessageHandler(type, context, message);
            });
            Icon::loadAll();
            qInstallMessageHandler(previousMessageHandler);
            SqlQueryModelColumn::initMeta();
            SqlQueryModel::staticInit();
            SqlQueryView::staticInit();
        }

        void init()
        {
            loadFixture();
        }

        void cleanup()
        {
            if (db)
                db->closeQuiet();
            db.reset();
            directory.reset();
            QCoreApplication::processEvents();
        }

        void nonmatchingInputDuringLoadIsNotOverwritten()
        {
            verifyFkTyping(QStringLiteral("12345"), TypingPhase::DuringLoad);
        }

        void existingValueTypedDuringLoadSelectsMatchingRow()
        {
            verifyFkTyping(QStringLiteral("k000123"), TypingPhase::DuringLoad, true);
        }

        void nonmatchingInputContinuedAfterLoadIsPreserved()
        {
            verifyFkTyping(QStringLiteral("12345"), TypingPhase::AfterLoad);
        }

        void nonmatchingInputAfterF2AndLoadIsPreserved()
        {
            verifyFkTyping(QStringLiteral("12345"), TypingPhase::AfterLoadUsingF2);
        }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    FkComboBoxTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_fkcomboboxtest.moc"
