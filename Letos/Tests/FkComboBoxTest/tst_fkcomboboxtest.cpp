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
#include <QElapsedTimer>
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
        static constexpr int REFERENCED_ROWS = 5000;

        struct TypingResult
        {
            QString text;
            int currentIndex = -2;
        };

        struct TypeContext : public QObject
        {
            QPointer<QWidget> target;
            QString text;
            int position = 0;
            int intervalMs = 0;
            bool done = false;
        };

        QScopedPointer<QTemporaryDir> directory;
        QScopedPointer<DbSqlite3> db;

        bool waitFor(bool (*condition)(void*), void* context, int timeoutMs, QString* error)
        {
            QElapsedTimer timer;
            timer.start();
            while (!condition(context) && timer.elapsed() < timeoutMs)
                QTest::qWait(5);

            if (!condition(context))
            {
                *error = QStringLiteral("Timed out after %1 ms.").arg(timeoutMs);
                return false;
            }
            return true;
        }

        static bool modelLoaded(void* context)
        {
            auto* model = static_cast<SqlQueryModel*>(context);
            return model->isAllDataLoaded() && !model->isExecutionInProgress();
        }

        void sendNextKey(TypeContext* context)
        {
            if (context->position >= context->text.size())
            {
                context->done = true;
                return;
            }

            const QChar ch = context->text.at(context->position);
            const Qt::Key key = static_cast<Qt::Key>(ch.toUpper().unicode());
            QWidget* receiver = QApplication::focusWidget();
            if (!receiver || (context->position == 0 && context->target))
                receiver = context->target;

            QTest::keyClick(receiver, key, Qt::NoModifier, 0);
            context->position++;

            if (context->position < context->text.size())
                QTimer::singleShot(context->intervalMs, context, [this, context]() {sendNextKey(context);});
            else
                context->done = true;
        }

        TypingResult typeInFkCell(SqlQueryView& view, const QModelIndex& index, const QString& text, int intervalMs,
                                  bool useF2, int initialDelayMs = 0)
        {
            TypingResult result;
            view.setCurrentIndex(index);
            view.setFocus(Qt::OtherFocusReason);
            QTest::qWait(5);

            if (useF2)
            {
                view.activateWindow();
                QTest::qWait(10);
                QTest::keyClick(&view, Qt::Key_F2, Qt::NoModifier, 0);
                QTest::qWait(initialDelayMs);
            }

            TypeContext context;
            context.target = useF2 ? nullptr : &view;
            context.text = text;
            context.intervalMs = intervalMs;
            sendNextKey(&context);

            QString error;
            auto typeDone = [](void* raw) {return static_cast<TypeContext*>(raw)->done;};
            if (!waitFor(typeDone, &context, 3000, &error))
            {
                QTest::qFail(qPrintable(error), __FILE__, __LINE__);
                result.text = QStringLiteral("<type-timeout>");
                return result;
            }

            auto* combo = view.findChild<FkComboBox*>();
            if (!combo)
            {
                QTest::qFail("FK combo editor was not created.", __FILE__, __LINE__);
                result.text = QStringLiteral("<no-fk-combo>");
                return result;
            }

            auto* comboModel = dynamic_cast<SqlQueryModel*>(combo->model());
            if (!comboModel || !waitFor(modelLoaded, comboModel, 5000, &error))
            {
                QTest::qFail(qPrintable(error), __FILE__, __LINE__);
                result.text = QStringLiteral("<load-timeout>");
                return result;
            }

            QTest::qWait(100);
            result.text = combo->lineEdit() ? combo->lineEdit()->text() : combo->currentText();
            result.currentIndex = combo->currentIndex();
            return result;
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

        void createModelAndView(SqlTableModel& model, SqlQueryView& view)
        {
            model.setDb(db.data());
            model.setDatabaseAndTable(QString(), "child");
            model.setView(&view);
            model.executeQuery();
            view.resize(640, 240);
            view.show();
            QString error;
            QVERIFY2(waitFor(modelLoaded, &model, 5000, &error), qPrintable(error));
            QCOMPARE(model.rowCount(), 1);
            QCOMPARE(model.columnCount(), 2);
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

        void rapidNonmatchingInputIsNotOverwritten()
        {
            SqlTableModel model;
            SqlQueryView view;
            createModelAndView(model, view);
            const TypingResult result = typeInFkCell(view, model.index(0, 1), "12345", 10, false);
            QCOMPARE(result.text, QStringLiteral("12345"));
            QCOMPARE(result.currentIndex, -1);
        }

        void rapidExistingValueKeepsMatchingSelection()
        {
            SqlTableModel model;
            SqlQueryView view;
            createModelAndView(model, view);
            const TypingResult result = typeInFkCell(view, model.index(0, 1), "k000123", 10, false);
            QCOMPARE(result.text, QStringLiteral("k000123"));
            QVERIFY(result.currentIndex >= 0);
        }

        void slowNonmatchingInputIsNotOverwritten()
        {
            SqlTableModel model;
            SqlQueryView view;
            createModelAndView(model, view);
            const TypingResult result = typeInFkCell(view, model.index(0, 1), "12345", 500, false);
            QCOMPARE(result.text, QStringLiteral("12345"));
            QCOMPARE(result.currentIndex, -1);
        }

        void f2ThenRapidNonmatchingInputIsNotOverwritten()
        {
            SqlTableModel model;
            SqlQueryView view;
            createModelAndView(model, view);
            const TypingResult result = typeInFkCell(view, model.index(0, 1), "12345", 10, true, 250);
            QCOMPARE(result.text, QStringLiteral("12345"));
            QCOMPARE(result.currentIndex, -1);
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
