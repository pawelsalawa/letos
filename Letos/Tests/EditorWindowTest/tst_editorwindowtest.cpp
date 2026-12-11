#include "windows/editorwindow.h"
#include "mainwindow.h"
#include "mdiwindow.h"
#include "iconmanager.h"
#include "dataview.h"
#include "datagrid/sqlquerymodel.h"
#include "datagrid/sqlquerymodelcolumn.h"
#include "datagrid/sqlqueryview.h"
#include "datagrid/sqltablemodel.h"
#include "datagrid/sqlviewmodel.h"
#include "dbtree/dbtree.h"
#include "dbtree/dbtreeitem.h"
#include "common/colorpickerpopup.h"
#include "common/extlineedit.h"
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
#include <QContextMenuEvent>
#include <QDataStream>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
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

        bool execute(EditorWindow* editor, const QString& sql, bool expectedSuccess = true, bool allQueries = false)
        {
            auto* model = editor->findChild<SqlQueryModel*>();
            QSignalSpy success(model, &SqlQueryModel::executionSuccessful);
            QSignalSpy failure(model, &SqlQueryModel::executionFailed);
            executionError.clear();
            editor->setContents(sql);
            if (allQueries)
                editor->getAction(EditorWindow::EXEC_ALL_QUERIES)->trigger();
            else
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

        void dragColumnToMinimum(SqlQueryView* grid, int column)
        {
            auto* header = grid->horizontalHeader();
            auto* viewport = header->viewport();
            const int left = header->sectionViewportPosition(column);
            const int y = header->height() / 2;
            const QPoint start(left + header->sectionSize(column) - 1, y);
            const QPoint end(left + 1, y);
            QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, start);
            QMouseEvent move(QEvent::MouseMove, end, viewport->mapToGlobal(end),
                             Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(viewport, &move);
            QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, end);
        }

        void editCell(SqlQueryView* grid, int column, const QString& value)
        {
            auto* model = grid->getModel();
            const QModelIndex index = model->index(0, column);
            QLineEdit editor;
            editor.setText(value);
            grid->itemDelegateForIndex(index)->setModelData(&editor, model, index);
        }

        void reloadGrid(DataView* data, DataView::Action action)
        {
            QSignalSpy loaded(data->getModel(), &SqlQueryModel::loadingEnded);
            auto* trigger = data->getAction(action);
            QTRY_VERIFY(trigger->isEnabled());
            trigger->trigger();
            QTRY_COMPARE(loaded.size(), 1);
            QVERIFY(loaded.first().first().toBool());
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

        void manualColumnWidthsSurviveRerun_data()
        {
            QTest::addColumn<QString>("sql");
            QTest::newRow("expressions") << QString("SELECT 123456 AS abcdef, 1 AS x");
            QTest::newRow("table columns") << QString("SELECT abcdef, x FROM width_fixture");
        }

        void manualColumnWidthsSurviveRerun()
        {
            QFETCH(QString, sql);
            QVERIFY(!observer->exec("CREATE TABLE width_fixture(abcdef, x)")->isError());
            QVERIFY(!observer->exec("INSERT INTO width_fixture VALUES(123456, 1)")->isError());
            auto* editor = openEditor();
            QVERIFY(editor);
            QVERIFY2(execute(editor, sql), qPrintable(executionError));
            auto* grid = editor->findChild<DataView*>()->getGridView();
            QCOMPARE(grid->horizontalHeader()->count(), 2);
            const QList<int> initial = {grid->columnWidth(0), grid->columnWidth(1)};
            QVERIFY2(execute(editor, sql), qPrintable(executionError));
            QCOMPARE(grid->columnWidth(0), initial[0]);
            QCOMPARE(grid->columnWidth(1), initial[1]);

            dragColumnToMinimum(grid, 0);
            dragColumnToMinimum(grid, 1);
            const QList<int> manual = {grid->columnWidth(0), grid->columnWidth(1)};
            QVERIFY(manual[0] < initial[0]);
            QVERIFY(manual[1] < initial[1]);
            QVERIFY2(execute(editor, sql), qPrintable(executionError));
            QCOMPARE(grid->columnWidth(0), manual[0]);
            QCOMPARE(grid->columnWidth(1), manual[1]);
        }

        void manualWidthEqualToContentMeasurementOverridesLimit()
        {
            auto* editor = openEditor();
            QVERIFY(editor);
            auto* grid = editor->findChild<DataView*>()->getGridView();
            const int limit = grid->horizontalHeader()->minimumSectionSize() + 10;
            const int oldLimit = CFG_UI.General.MaxInitialColumnWith.get();
            const auto restoreLimit = qScopeGuard([&] { CFG_UI.General.MaxInitialColumnWith.set(oldLimit); });
            CFG_UI.General.MaxInitialColumnWith.set(limit);
            const QString sql = "SELECT printf('%0100d', 1) AS manual, printf('%0100d', 1) AS automatic";
            QVERIFY2(execute(editor, sql), qPrintable(executionError));
            grid->resizeColumnToContents(0);
            const int manualWidth = grid->columnWidth(0);
            QVERIFY(manualWidth > limit);
            QCOMPARE(grid->getModel()->getDesiredColumnWidth(0), manualWidth);

            QVERIFY2(execute(editor, sql), qPrintable(executionError));
            QCOMPARE(grid->columnWidth(0), manualWidth);
            QCOMPARE(grid->columnWidth(1), limit);
        }

        void automaticWidthSurvivesEditsRefreshPagingAndLimit()
        {
            const int oldRowsPerPage = CFG_UI.General.NumberOfRowsPerPage.get();
            const int oldLimit = CFG_UI.General.MaxInitialColumnWith.get();
            const bool oldEnlarge = CFG_UI.General.EnlargeColumnForValue.get();
            const auto restoreSettings = qScopeGuard([&] {
                CFG_UI.General.NumberOfRowsPerPage.set(oldRowsPerPage);
                CFG_UI.General.MaxInitialColumnWith.set(oldLimit);
                CFG_UI.General.EnlargeColumnForValue.set(oldEnlarge);
            });
            CFG_UI.General.NumberOfRowsPerPage.set(1);
            CFG_UI.General.MaxInitialColumnWith.set(10000);
            QVERIFY(!observer->exec("INSERT INTO notes VALUES(2, 'short')")->isError());
            auto* editor = openEditor();
            QVERIFY(editor);
            const QString sql = "SELECT body FROM notes ORDER BY id";
            QVERIFY2(execute(editor, sql), qPrintable(executionError));
            auto* data = editor->findChild<DataView*>();
            auto* grid = data->getGridView();
            auto* model = data->getModel();
            const int initialWidth = grid->columnWidth(0);

            CFG_UI.General.EnlargeColumnForValue.set(false);
            editCell(grid, 0, QString(20, 'M'));
            QCOMPARE(grid->columnWidth(0), initialWidth);
            QCOMPARE(model->getAutomaticColumnWidth(0), -1);
            CFG_UI.General.EnlargeColumnForValue.set(true);
            editCell(grid, 0, "tiny");
            QCOMPARE(grid->columnWidth(0), initialWidth);
            QCOMPARE(model->getAutomaticColumnWidth(0), -1);
            QCOMPARE(model->getDesiredColumnWidth(0), -1);

            editCell(grid, 0, QString(30, 'M'));
            const int firstWidth = grid->columnWidth(0);
            QVERIFY(firstWidth > initialWidth);
            const QString longValue(45, 'M');
            editCell(grid, 0, longValue);
            const int expandedWidth = grid->columnWidth(0);
            QVERIFY(expandedWidth > firstWidth);
            QCOMPARE(model->getDesiredColumnWidth(0), -1);
            QCOMPARE(model->getAutomaticColumnWidth(0), expandedWidth);
            grid->getAction(SqlQueryView::COMMIT)->trigger();
            QTRY_COMPARE(observedRows(), QStringList({QString("1:") + longValue, "2:short"}));

            reloadGrid(data, DataView::REFRESH_DATA);
            QCOMPARE(grid->columnWidth(0), expandedWidth);
            CFG_UI.General.MaxInitialColumnWith.set(initialWidth);
            reloadGrid(data, DataView::REFRESH_DATA);
            QCOMPARE(grid->columnWidth(0), initialWidth);
            CFG_UI.General.MaxInitialColumnWith.set(10000);
            reloadGrid(data, DataView::REFRESH_DATA);
            QCOMPARE(grid->columnWidth(0), expandedWidth);

            reloadGrid(data, DataView::NEXT_PAGE);
            QCOMPARE(model->getCurrentPage(), 1);
            QCOMPARE(model->index(0, 0).data(Qt::EditRole).toString(), QString("short"));
            QCOMPARE(grid->columnWidth(0), expandedWidth);
            reloadGrid(data, DataView::PREV_PAGE);
            QCOMPARE(model->getCurrentPage(), 0);
            QCOMPARE(grid->columnWidth(0), expandedWidth);

            QVERIFY(!observer->exec("UPDATE notes SET body='short' WHERE id=1")->isError());
            reloadGrid(data, DataView::REFRESH_DATA);
            QCOMPARE(model->index(0, 0).data(Qt::EditRole).toString(), QString("short"));
            QCOMPARE(grid->columnWidth(0), expandedWidth);

            CFG_UI.General.MaxInitialColumnWith.set(initialWidth);
            reloadGrid(data, DataView::REFRESH_DATA);
            QCOMPARE(grid->columnWidth(0), initialWidth);
            CFG_UI.General.MaxInitialColumnWith.set(10000);
            reloadGrid(data, DataView::REFRESH_DATA);
            QCOMPARE(grid->columnWidth(0), expandedWidth);

            dragColumnToMinimum(grid, 0);
            const int manualWidth = grid->columnWidth(0);
            QVERIFY(manualWidth < expandedWidth);
            editCell(grid, 0, QString(55, 'M'));
            QCOMPARE(grid->columnWidth(0), manualWidth);
            grid->getAction(SqlQueryView::COMMIT)->trigger();
            reloadGrid(data, DataView::REFRESH_DATA);
            QCOMPARE(grid->columnWidth(0), manualWidth);
        }

        void columnWidthsSurviveSessionRoundTrip_data()
        {
            QTest::addColumn<bool>("legacySession");
            QTest::newRow("manual and automatic") << false;
            QTest::newRow("legacy manual only") << true;
        }

        void columnWidthsSurviveSessionRoundTrip()
        {
            QFETCH(bool, legacySession);
            auto* editor = openEditor();
            QVERIFY(editor);
            QVERIFY2(execute(editor, "SELECT id, body FROM notes"), qPrintable(executionError));
            auto* data = editor->findChild<DataView*>();
            auto* grid = data->getGridView();
            dragColumnToMinimum(grid, 0);
            const int manualWidth = grid->columnWidth(0);
            QCOMPARE(grid->getModel()->getDesiredColumnWidth(0), manualWidth);
            const int initialBodyWidth = grid->columnWidth(1);
            editCell(grid, 1, QString(45, 'M'));
            const int autoWidth = grid->columnWidth(1);
            QVERIFY(autoWidth > initialBodyWidth);

            // Recreate the layout with short data, so content measurement alone cannot restore the width.
            grid->getAction(SqlQueryView::ROLLBACK)->trigger();
            QTRY_COMPARE(data->getModel()->index(0, 1).data(Qt::EditRole).toString(), QString("initial"));
            QVariantHash session = data->getSessionValue().toHash();
            if (legacySession)
                session.remove("automaticColumnWidths");
            QByteArray bytes;
            QDataStream out(&bytes, QIODevice::WriteOnly);
            out << QVariant(session);
            QCOMPARE(out.status(), QDataStream::Ok);

            QVariant restored;
            QDataStream in(bytes);
            in >> restored;
            QCOMPARE(in.status(), QDataStream::Ok);
            auto* other = openEditor();
            QVERIFY(other);
            auto* otherData = other->findChild<DataView*>();
            otherData->restoreFromSession(restored);
            const QString reordered = "SELECT body, id FROM notes";
            QVERIFY2(execute(other, reordered), qPrintable(executionError));
            auto* restoredGrid = otherData->getGridView();
            QCOMPARE(restoredGrid->columnWidth(1), manualWidth);
            QCOMPARE(otherData->getModel()->getAutomaticColumnWidth(0), legacySession ? -1 : autoWidth);
            if (legacySession)
            {
                QVERIFY(restoredGrid->columnWidth(0) < autoWidth);
            }
            else
            {
                QCOMPARE(restoredGrid->columnWidth(0), autoWidth);
                const int oldLimit = CFG_UI.General.MaxInitialColumnWith.get();
                const auto restoreLimit = qScopeGuard([&] { CFG_UI.General.MaxInitialColumnWith.set(oldLimit); });
                CFG_UI.General.MaxInitialColumnWith.set(initialBodyWidth);
                QVERIFY2(execute(other, reordered), qPrintable(executionError));
                QCOMPARE(restoredGrid->columnWidth(0), initialBodyWidth);
                QCOMPARE(restoredGrid->columnWidth(1), manualWidth);
            }
        }

        void pinnedColumnAndFiltersKeepTheirWidthsOnReload_data()
        {
            QTest::addColumn<bool>("isView");
            QTest::newRow("table") << false;
            QTest::newRow("view") << true;
        }

        void pinnedColumnAndFiltersKeepTheirWidthsOnReload()
        {
            QFETCH(bool, isView);
            QVERIFY(!observer->exec("CREATE TABLE width_fixture(abcdef, x)")->isError());
            QVERIFY(!observer->exec("INSERT INTO width_fixture VALUES(123456, 1)")->isError());
            QVERIFY(!observer->exec("CREATE VIEW width_view AS SELECT abcdef, x FROM width_fixture")->isError());

            QScopedPointer<SqlQueryModel> model;
            if (isView)
            {
                auto* view = new SqlViewModel();
                model.reset(view);
                view->setDb(db);
                view->setDatabaseAndView("main", "width_view");
                view->setQuery("SELECT * FROM width_view");
            }
            else
            {
                auto* table = new SqlTableModel();
                model.reset(table);
                table->setDb(db);
                table->setDatabaseAndTable("main", "width_fixture");
            }

            DataView data;
            data.init(model.data());
            data.resize(750, 300);
            data.show();
            QSignalSpy loaded(model.data(), &SqlQueryModel::loadingEnded);
            model->executeQuery();
            QTRY_COMPARE(loaded.size(), 1);
            QVERIFY(loaded.first().first().toBool());
            auto* grid = data.getGridView();
            QCOMPARE(grid->horizontalHeader()->count(), 2);
            auto* perColumnFilters = data.getAction(DataView::FILTER_PER_COLUMN);
            const bool hadPerColumnFilters = CFG_UI.General.ShowPerColumnFilters.get();
            const auto restoreFilterPreference = qScopeGuard([&] { CFG_UI.General.ShowPerColumnFilters.set(hadPerColumnFilters); });
            if (!perColumnFilters->isChecked())
                perColumnFilters->trigger();

            dragColumnToMinimum(grid, 1);
            const int manualWidth = grid->columnWidth(1);
            const int autoWidth = grid->columnWidth(0);
            QVERIFY(manualWidth < autoWidth);
            auto* header = grid->horizontalHeader();
            auto* viewport = header->viewport();
            const QPoint position(header->sectionViewportPosition(1) + manualWidth / 2, header->height() / 2);
            QContextMenuEvent menuEvent(QContextMenuEvent::Mouse, position, viewport->mapToGlobal(position));
            QApplication::sendEvent(viewport, &menuEvent);
            auto* menu = grid->getHeaderContextMenu();
            for (auto* action : menu->actions())
                if (action->text() == "Pin column")
                    action->trigger();
            menu->close();
            QCOMPARE(grid->getPinnedColumns(), QList<int>{1});

            reloadGrid(&data, DataView::REFRESH_DATA);
            QCOMPARE(grid->columnWidth(0), autoWidth);
            QCOMPARE(grid->columnWidth(1), manualWidth);
            auto* pinnedGrid = grid->findChild<QTableView*>(QString(), Qt::FindDirectChildrenOnly);
            QVERIFY(pinnedGrid);
            QVERIFY(!pinnedGrid->isColumnHidden(1));
            QCOMPARE(pinnedGrid->width(), manualWidth);

            QList<int> filterWidths;
            for (auto* edit : data.findChildren<ExtLineEdit*>())
                if (edit->isVisible() && edit->placeholderText() == "Filter")
                    filterWidths << edit->width();
            QVERIFY(filterWidths.contains(autoWidth));
            QVERIFY(filterWidths.contains(manualWidth));
            model->interrupt(true);
        }

        void affectedRowsCountOnlyCompletedOuterWrites_data()
        {
            QTest::addColumn<QString>("sql");
            QTest::addColumn<bool>("allQueries");
            QTest::addColumn<bool>("simpleMode");
            QTest::addColumn<qint64>("affected");
            QTest::addColumn<QStringList>("returned");
            QTest::addColumn<int>("audited");

            QTest::newRow("triggered update")
                << QString("UPDATE notes SET body='updated' WHERE id <= 2") << false << false << qint64(2) << QStringList() << 2;
            QTest::newRow("zero matches after previous write")
                << QString("UPDATE notes SET body='updated' WHERE id > 100") << false << false << qint64(0) << QStringList() << 0;
            QTest::newRow("select after previous write")
                << QString("SELECT id FROM notes ORDER BY id") << false << false << qint64(0) << QStringList({"1", "2", "3"}) << 0;
            QTest::newRow("simple mode select after previous write")
                << QString("SELECT id FROM notes ORDER BY id") << false << true << qint64(0) << QStringList({"1", "2", "3"}) << 0;
            QTest::newRow("returning after previous write")
                << QString("UPDATE notes SET body='updated' WHERE id = 1 RETURNING id") << false << false << qint64(1) << QStringList({"1"}) << 1;
            QTest::newRow("simple mode with CTE and returning")
                << QString("WITH chosen(i) AS (VALUES(1)), other AS (SELECT i FROM chosen) "
                           "UPDATE notes SET body='updated' WHERE id IN (SELECT i FROM other) RETURNING id")
                << false << true << qint64(1) << QStringList({"1"}) << 1;
            QTest::newRow("count_changes")
                << QString("PRAGMA count_changes=ON; UPDATE notes SET body='updated' WHERE id = 1")
                << true << false << qint64(1) << QStringList({"1"}) << 1;
            QTest::newRow("returning in the middle of a batch")
                << QString("UPDATE notes SET body='updated' WHERE id = 1 RETURNING id; INSERT INTO notes VALUES(4,'new')")
                << true << false << qint64(2) << QStringList() << 1;
            QTest::newRow("schema change in a batch")
                << QString("UPDATE notes SET body='updated' WHERE id <= 2; CREATE VIRTUAL TABLE main.docs USING fts5(body)")
                << true << false << qint64(2) << QStringList() << 2;
        }

        void affectedRowsCountOnlyCompletedOuterWrites()
        {
            QFETCH(QString, sql);
            QFETCH(bool, allQueries);
            QFETCH(bool, simpleMode);
            QFETCH(qint64, affected);
            QFETCH(QStringList, returned);
            QFETCH(int, audited);

            if (sql.contains("USING fts5") && !observer->exec("SELECT 1 FROM pragma_module_list WHERE name='fts5'")->hasNext())
                QSKIP("SQLite is built without FTS5.");

            QVERIFY(!observer->exec("INSERT INTO notes VALUES(2,'second'),(3,'third')")->isError());
            QVERIFY(!observer->exec("CREATE TABLE note_audit(id INTEGER)")->isError());
            QVERIFY(!observer->exec("CREATE TRIGGER notes_update_audit AFTER UPDATE ON notes "
                                    "BEGIN INSERT INTO note_audit VALUES(new.id); END")->isError());

            auto* editor = openEditor();
            QVERIFY(editor);
            auto* model = editor->findChild<SqlQueryModel*>();
            QVERIFY(model);
            QVERIFY2(execute(editor, "UPDATE notes SET body='previous'"), qPrintable(executionError));
            QCOMPARE(model->getTotalRowsAffected(), qint64(3));
            QVERIFY(!observer->exec("DELETE FROM note_audit")->isError());

            model->setSimpleExecutionMode(simpleMode);
            QVERIFY2(execute(editor, sql, true, allQueries), qPrintable(executionError));
            QCOMPARE(model->wasDataModifyingQuery(), !sql.startsWith("SELECT"));
            QCOMPARE(model->getTotalRowsAffected(), affected);
            QCOMPARE(editorRows(editor), returned);
            QCOMPARE(observer->exec("SELECT count(*) FROM note_audit")->getSingleCell().toInt(), audited);
        }

        void returningFailureDoesNotReplayEarlierWrites()
        {
            QVERIFY(!db->exec("PRAGMA foreign_keys=ON")->isError());
            QVERIFY(!observer->exec("CREATE TABLE parent(id INTEGER PRIMARY KEY)")->isError());
            QVERIFY(!observer->exec("CREATE TABLE child(parent_id REFERENCES parent(id) DEFERRABLE INITIALLY DEFERRED)")->isError());
            auto* editor = openEditor();
            QVERIFY(editor);

            const QString sql = "UPDATE notes SET body=body || '-once'; INSERT INTO child VALUES(99) RETURNING parent_id";
            QVERIFY2(execute(editor, sql, false, true), qPrintable(executionError));
            QVERIFY2(executionError.contains("FOREIGN KEY"), qPrintable(executionError));
            QCOMPARE(observedRows(), QStringList({"1:initial-once"}));
            QCOMPARE(observer->exec("SELECT count(*) FROM child")->getSingleCell().toInt(), 0);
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
