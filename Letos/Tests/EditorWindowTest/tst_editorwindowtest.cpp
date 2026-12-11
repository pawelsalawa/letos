#include "windows/editorwindow.h"
#include "mainwindow.h"
#include "mdiwindow.h"
#include "iconmanager.h"
#include "dataview.h"
#include "datagrid/sqlquerymodel.h"
#include "datagrid/sqlquerymodelcolumn.h"
#include "datagrid/sqlqueryview.h"
#include "dbtree/dbtree.h"
#include "dbtree/dbtreeitem.h"
#include "common/colorpickerpopup.h"
#include "dialogs/manualcommitpendingtxdialog.h"
#include "sqleditor.h"
#include "uiconfig.h"
#include "common/utils.h"
#include "common/utils_sql.h"
#include "config_builder/cfglazyinitializer.h"
#include "db/dbsqlite3.h"
#include "impl/dbattacherimpl.h"
#include "parser/keywords.h"
#include "parser/lexer.h"
#include "plugins/dbpluginsqlite3.h"
#include "schemaresolver.h"
#include "services/codeformatter.h"
#include "services/codesnippetmanager.h"
#include "services/importmanager.h"
#include "services/updatemanager.h"
#include "services/impl/collationmanagerimpl.h"
#include "services/impl/dbmanagerimpl.h"
#include "services/impl/functionmanagerimpl.h"
#include "services/impl/pluginmanagerimpl.h"
#include "configmock.h"
#include "extensionmanagermock.h"
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QPointer>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

static QtMessageHandler previousMessageHandler = nullptr;

// Keep settings/history in memory; database operations use the real SQLite driver.
class EditorConfig : public ConfigMock
{
    public:
        QAbstractItemModel* getSqlHistoryModel() override {return &history;}

    private:
        QStandardItemModel history{0, 6};
};

class EditorWindowTest : public QObject
{
    Q_OBJECT

    private:
        QScopedPointer<QTemporaryDir> directory;
        QScopedPointer<DbSqlite3> observer;
        QList<QPointer<EditorWindow>> editors;
        Db* db = nullptr;
        QString executionError;

        EditorWindow* openEditor()
        {
            EditorWindow* editor = MAINWINDOW->openSqlEditor();
            editors << editor;
            return editor && editor->setCurrentDb(db) ? editor : nullptr;
        }

        bool execute(EditorWindow* editor, const QString& sql, bool expectedSuccess = true)
        {
            auto* model = editor->findChild<SqlQueryModel*>();
            QSignalSpy success(model, &SqlQueryModel::executionSuccessful);
            QSignalSpy failure(model, &SqlQueryModel::executionFailed);
            executionError.clear();
            editor->setContents(sql);
            editor->execute();
            QElapsedTimer timer;
            timer.start();
            while (success.isEmpty() && failure.isEmpty() && timer.elapsed() < 5000)
                QTest::qWait(10);

            if (!failure.isEmpty())
                executionError = failure.first().first().toString();
            else if (success.isEmpty())
                executionError = "SQL execution did not finish within 5 seconds.";

            return expectedSuccess ? success.size() == 1 && failure.isEmpty() : failure.size() == 1 && success.isEmpty();
        }

        QStringList observedRows()
        {
            SqlQueryPtr rows = observer->exec("SELECT id || ':' || body FROM notes ORDER BY id", Db::Flag::PRELOAD);
            if (rows->isError())
            {
                QTest::qFail(qPrintable(rows->getErrorText()), __FILE__, __LINE__);
                return {};
            }
            QStringList result;
            for (const SqlResultsRowPtr& row : rows->getAll())
                result << row->value(0).toString();
            return result;
        }

        QStringList editorRows(EditorWindow* editor)
        {
            auto* model = editor->findChild<SqlQueryModel*>();
            QStringList result;
            for (int row = 0; row < model->rowCount(); ++row)
                result << model->index(row, 0).data(Qt::EditRole).toString();
            return result;
        }

        void toggleMode(EditorWindow* editor)
        {
            editor->getAction(EditorWindow::AUTO_COMMIT)->trigger();
        }

        QList<int> columnWidths(SqlQueryView* view)
        {
            QList<int> widths;
            for (int column = 0; column < view->horizontalHeader()->count(); ++column)
                widths << view->columnWidth(column);
            return widths;
        }

        QString widthsText(const QList<int>& widths)
        {
            QStringList parts;
            for (int width : widths)
                parts << QString::number(width);
            return parts.join(',');
        }

        void dragColumnToMinimum(SqlQueryView* view, int column)
        {
            QHeaderView* header = view->horizontalHeader();
            const int y = header->height() / 2;
            const int boundaryX = header->sectionPosition(column) + header->sectionSize(column) - 1;
            QWidget* mouseWidget = header->viewport();
            QTest::mousePress(mouseWidget, Qt::LeftButton, Qt::NoModifier, QPoint(boundaryX, y));
            const int targetX = column == 0 ? 1 : header->sectionPosition(column) + 1;
            QMouseEvent moveEvent(QEvent::MouseMove, QPointF(targetX, y), mouseWidget->mapToGlobal(QPoint(targetX, y)),
                                  Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(mouseWidget, &moveEvent);
            QTest::mouseRelease(mouseWidget, Qt::LeftButton, Qt::NoModifier, QPoint(targetX, y));
        }

    private slots:
        void initTestCase()
        {
            LETOS->setConfig(new EditorConfig());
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
            LETOS->setCodeFormatter(new CodeFormatter());
            LETOS->setCodeSnippetManager(new CodeSnippetManager(CFG));
            LETOS->setImportManager(new ImportManager());
#ifdef HAS_UPDATEMANAGER
            LETOS->setUpdateManager(new UpdateManager());
#endif
            // These controller tests use blank icons and no external icon directories.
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
            DbTreeItem::initMeta();
            SqlQueryModelColumn::initMeta();
            SqlQueryModel::staticInit();
            ColorPickerPopup::staticInit();
            DbTree::staticInit();
            CFG_UI.General.ToolBarIconSize.set(100);
            DataView::staticInit();
            EditorWindow::staticInit();
            SqlEditor::staticInit();
            MainWindow::getInstance();
        }

        void init()
        {
            directory.reset(new QTemporaryDir());
            QVERIFY(directory->isValid());
            CFG_UI.General.SqlEditorAutoCommit.set(true);
            const QString path = directory->filePath("transactions.db");
            {
                DbSqlite3 fixture("fixture", path);
                QVERIFY(fixture.openQuiet());
                QCOMPARE(fixture.exec("PRAGMA journal_mode=WAL")->getSingleCell().toString().toUpper(), QString("WAL"));
                QVERIFY(!fixture.exec("CREATE TABLE notes(id INTEGER PRIMARY KEY, body TEXT)")->isError());
                QVERIFY(!fixture.exec("INSERT INTO notes VALUES(1,'initial')")->isError());
            }
            QVERIFY(DBLIST->addDb("transactions", path, false));
            db = DBLIST->getByName("transactions");
            QVERIFY(db);
            QVERIFY(db->open());
            observer.reset(new DbSqlite3("observer", path));
            QVERIFY(observer->openQuiet());
            // Let database-tree callbacks finish before a test can remove its fixture.
            QCoreApplication::processEvents();
        }

        void cleanup()
        {
            for (const QPointer<EditorWindow>& editor : editors)
            {
                if (!editor)
                    continue;
                auto* model = editor->findChild<SqlQueryModel*>();
                model->interrupt(true);
                // Cleanup must not launch the rollback action's asynchronous grid refresh.
                if (editor->isManualCommitMode() && model->getDb()->isTransactionActive())
                    model->getDb()->rollback();
                QCoreApplication::processEvents();
                delete editor->getMdiWindow();
            }
            editors.clear();
            observer.reset();
            if (db)
                DBLIST->removeDb(db);
            db = nullptr;
            directory.reset();
            QCoreApplication::processEvents();
        }

        void cleanupTestCase()
        {
            LETOS->cleanUp();
        }

        void manuallyResizedColumnsSurviveIdenticalQueryRerun()
        {
            auto* editor = openEditor();
            QVERIFY(editor);
            const QString constantQuery = "select 123456 as abcdef, 1 as x";
            QVERIFY2(execute(editor, constantQuery), qPrintable(executionError));
            auto* dataView = editor->findChild<DataView*>();
            QVERIFY(dataView);
            SqlQueryView* gridView = dataView->getGridView();
            QVERIFY(gridView);
            QCOMPARE(gridView->horizontalHeader()->count(), 2);

            const QList<int> initialWidths = columnWidths(gridView);
            QVERIFY2(initialWidths[0] >= initialWidths[1], qPrintable(QString("unexpected initial autosizing: %1").arg(widthsText(initialWidths))));
            QVERIFY2(execute(editor, constantQuery), qPrintable(executionError));
            const QList<int> automaticRerunWidths = columnWidths(gridView);
            QVERIFY2(automaticRerunWidths == initialWidths,
                     qPrintable(QString("automatic widths changed after identical query: initial %1, rerun %2")
                                .arg(widthsText(initialWidths)).arg(widthsText(automaticRerunWidths))));
            dragColumnToMinimum(gridView, 0);
            dragColumnToMinimum(gridView, 1);
            const QList<int> manualWidths = columnWidths(gridView);
            QVERIFY2(manualWidths[0] < initialWidths[0] && manualWidths[1] < initialWidths[1],
                     qPrintable(QString("manual drag did not narrow columns: initial %1, manual %2").arg(widthsText(initialWidths)).arg(widthsText(manualWidths))));
            QVERIFY2(execute(editor, constantQuery), qPrintable(executionError));
            const QList<int> rerunWidths = columnWidths(gridView);
            QVERIFY2(rerunWidths == manualWidths,
                     qPrintable(QString("widths changed after identical constant query: manual %1, rerun %2")
                                .arg(widthsText(manualWidths)).arg(widthsText(rerunWidths))));

            QVERIFY2(execute(editor, "CREATE TABLE width_fixture(abcdef INTEGER, x INTEGER)"), qPrintable(executionError));
            QVERIFY2(execute(editor, "INSERT INTO width_fixture VALUES(123456, 1)"), qPrintable(executionError));
            const QString tableQuery = "select abcdef, x from width_fixture";
            QVERIFY2(execute(editor, tableQuery), qPrintable(executionError));
            QCOMPARE(gridView->horizontalHeader()->count(), 2);
            const QList<int> tableInitialWidths = columnWidths(gridView);
            dragColumnToMinimum(gridView, 0);
            dragColumnToMinimum(gridView, 1);
            const QList<int> tableManualWidths = columnWidths(gridView);
            QVERIFY2(tableManualWidths[0] < tableInitialWidths[0] && tableManualWidths[1] < tableInitialWidths[1],
                     qPrintable(QString("manual drag did not narrow table columns: initial %1, manual %2").arg(widthsText(tableInitialWidths)).arg(widthsText(tableManualWidths))));
            QVERIFY2(execute(editor, tableQuery), qPrintable(executionError));
            const QList<int> tableRerunWidths = columnWidths(gridView);
            QVERIFY2(tableRerunWidths == tableManualWidths,
                     qPrintable(QString("widths changed after identical table query: manual %1, rerun %2")
                                .arg(widthsText(tableManualWidths)).arg(widthsText(tableRerunWidths))));
        }

        void autoCommitPublishesEveryStatement()
        {
            auto* editor = openEditor();
            QVERIFY(editor);
            QVERIFY(editor->getAutoCommit());
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(2,'inserted')"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial", "2:inserted"}));
            QVERIFY2(execute(editor, "UPDATE notes SET body='updated' WHERE id=2"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial", "2:updated"}));
            QVERIFY2(execute(editor, "DELETE FROM notes WHERE id=1"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"2:updated"}));
            QVERIFY(!editor->hasPendingManualTx());
        }

        void manualCommitPublishesAllChanges()
        {
            auto* editor = openEditor();
            QVERIFY(editor);
            toggleMode(editor);
            QVERIFY(!editor->getAutoCommit());
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(2,'inserted')"), qPrintable(executionError));
            QVERIFY2(execute(editor, "UPDATE notes SET body='updated' WHERE id=1"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial"}));
            QVERIFY2(execute(editor, "SELECT id || ':' || body FROM notes ORDER BY id"), qPrintable(executionError));
            QCOMPARE(editorRows(editor), QStringList({"1:updated", "2:inserted"}));
            QVERIFY(editor->hasPendingManualTx());
            QVERIFY(editor->getAction(EditorWindow::COMMIT_MANUAL_TX)->isEnabled());
            editor->getAction(EditorWindow::COMMIT_MANUAL_TX)->trigger();
            QCOMPARE(observedRows(), QStringList({"1:updated", "2:inserted"}));
            QVERIFY(!editor->hasPendingManualTx());
            QVERIFY(!editor->getAutoCommit());
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(3,'next-transaction')"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:updated", "2:inserted"}));
            editor->getAction(EditorWindow::COMMIT_MANUAL_TX)->trigger();
            QCOMPARE(observedRows(), QStringList({"1:updated", "2:inserted", "3:next-transaction"}));
        }

        void manualRollbackDiscardsAllChanges()
        {
            auto* editor = openEditor();
            QVERIFY(editor);
            toggleMode(editor);
            QVERIFY2(execute(editor, "UPDATE notes SET body='updated' WHERE id=1"), qPrintable(executionError));
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(2,'inserted')"), qPrintable(executionError));
            QVERIFY2(execute(editor, "DELETE FROM notes WHERE id=1"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial"}));
            editor->getAction(EditorWindow::ROLLBACK_MANUAL_TX)->trigger();
            QCOMPARE(observedRows(), QStringList({"1:initial"}));
            QVERIFY(!editor->hasPendingManualTx());
            QVERIFY2(execute(editor, "SELECT id || ':' || body FROM notes ORDER BY id"), qPrintable(executionError));
            QCOMPARE(editorRows(editor), QStringList({"1:initial"}));
            QVERIFY(!editor->getAutoCommit());
        }

        void returningToAutoCommitPublishesNewWrites()
        {
            auto* editor = openEditor();
            QVERIFY(editor);
            toggleMode(editor);
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(2,'manual')"), qPrintable(executionError));
            editor->getAction(EditorWindow::COMMIT_MANUAL_TX)->trigger();
            toggleMode(editor);
            QVERIFY(editor->getAutoCommit());
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(3,'automatic')"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial", "2:manual", "3:automatic"}));
            QVERIFY2(execute(editor, "UPDATE notes SET body='changed' WHERE id=2"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial", "2:changed", "3:automatic"}));
        }

        void editorsHaveIndependentTransactions()
        {
            auto* first = openEditor();
            QVERIFY(first);
            toggleMode(first);
            auto* second = openEditor();
            QVERIFY(second);
            QVERIFY(!second->getAutoCommit());
            QVERIFY2(execute(first, "INSERT INTO notes VALUES(2,'first')"), qPrintable(executionError));
            QVERIFY2(execute(second, "SELECT id || ':' || body FROM notes ORDER BY id"), qPrintable(executionError));
            QCOMPARE(editorRows(second), QStringList({"1:initial"}));
            first->getAction(EditorWindow::COMMIT_MANUAL_TX)->trigger();
            QVERIFY2(execute(second, "SELECT id || ':' || body FROM notes ORDER BY id"), qPrintable(executionError));
            QCOMPARE(editorRows(second), QStringList({"1:initial", "2:first"}));
            QVERIFY2(execute(second, "INSERT INTO notes VALUES(3,'second')"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial", "2:first"}));
            second->getAction(EditorWindow::ROLLBACK_MANUAL_TX)->trigger();
            QCOMPARE(observedRows(), QStringList({"1:initial", "2:first"}));
        }

        void constraintErrorPreservesEarlierManualChanges()
        {
            auto* editor = openEditor();
            QVERIFY(editor);
            toggleMode(editor);
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(2,'before-error')"), qPrintable(executionError));
            QVERIFY(execute(editor, "INSERT INTO notes VALUES(1,'duplicate')", false));
            QVERIFY(executionError.contains("UNIQUE constraint failed"));
            QVERIFY(editor->hasPendingManualTx());
            QCOMPARE(observedRows(), QStringList({"1:initial"}));
            editor->getAction(EditorWindow::COMMIT_MANUAL_TX)->trigger();
            QCOMPARE(observedRows(), QStringList({"1:initial", "2:before-error"}));
        }

        void readOnlyManualQueryAllowsReturningToAutoCommit()
        {
            auto* editor = openEditor();
            QVERIFY(editor);
            toggleMode(editor);
            QVERIFY2(execute(editor, "SELECT id || ':' || body FROM notes ORDER BY id"), qPrintable(executionError));
            QCOMPARE(editorRows(editor), QStringList({"1:initial"}));
            QVERIFY(!editor->getAutoCommit());
            QVERIFY(!editor->hasPendingManualTx());
            toggleMode(editor);
            QVERIFY(editor->getAutoCommit());
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(2,'automatic')"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial", "2:automatic"}));
        }

        void switchingModeWithPendingChanges_data()
        {
            QTest::addColumn<int>("dialogResult");
            QTest::addColumn<bool>("switchAccepted");
            QTest::addColumn<bool>("changesCommitted");
            QTest::newRow("commit") << int(ManualCommitPendingTxDialog::COMMIT) << true << true;
            QTest::newRow("rollback") << int(ManualCommitPendingTxDialog::ROLLBACK) << true << false;
            QTest::newRow("cancel") << int(QDialog::Rejected) << false << false;
        }

        void switchingModeWithPendingChanges()
        {
            QFETCH(int, dialogResult);
            QFETCH(bool, switchAccepted);
            QFETCH(bool, changesCommitted);
            auto* editor = openEditor();
            QVERIFY(editor);
            toggleMode(editor);
            QVERIFY2(execute(editor, "INSERT INTO notes VALUES(2,'pending')"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial"}));

            bool dialogFound = false;
            QTimer answer;
            answer.setInterval(10);
            connect(&answer, &QTimer::timeout, this, [&]
            {
                auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                dialogFound = dialog->inherits("ManualCommitPendingTxDialog");
                answer.stop();
                dialog->done(dialogFound ? dialogResult : int(QDialog::Rejected));
            });
            answer.start();
            toggleMode(editor);
            QVERIFY2(dialogFound, "Switching with pending changes should show the transaction confirmation dialog.");
            QCOMPARE(editor->getAutoCommit(), switchAccepted);
            QCOMPARE(editor->getAction(EditorWindow::AUTO_COMMIT)->isChecked(), switchAccepted);
            QCOMPARE(editor->hasPendingManualTx(), !switchAccepted);
            QStringList expected = {"1:initial"};
            if (changesCommitted)
                expected << "2:pending";
            QCOMPARE(observedRows(), expected);
            if (switchAccepted)
            {
                QVERIFY2(execute(editor, "INSERT INTO notes VALUES(3,'automatic')"), qPrintable(executionError));
                expected << "3:automatic";
                QCOMPARE(observedRows(), expected);
            }
            else
            {
                QVERIFY2(execute(editor, "SELECT id || ':' || body FROM notes ORDER BY id"), qPrintable(executionError));
                QCOMPARE(editorRows(editor), QStringList({"1:initial", "2:pending"}));
            }
        }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    // MainWindow's portable settings must never touch a developer's real profile.
    QTemporaryDir profile;
    if (!profile.isValid())
        return 1;
    const QString previousDirectory = QDir::currentPath();
    auto restoreDirectory = qScopeGuard([&] {QDir::setCurrent(previousDirectory);});
    if (!QDir().mkpath(profile.filePath("letos-cfg")) || !QDir::setCurrent(profile.path()))
        return 1;
    if (Config::getPortableConfigPath() != profile.filePath("letos-cfg"))
        return 1;
    EditorWindowTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_editorwindowtest.moc"
