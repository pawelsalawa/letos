#ifndef DATAVIEW_H
#define DATAVIEW_H

#include "common/extactioncontainer.h"
#include "gui_global.h"
#include "common/column.h"
#include <QTabWidget>
#include <QMutex>

class QToolBar;
class SqlQueryView;
class SqlQueryModel;
class SqlQueryItem;
class FormView;
class ExtLineEdit;
class QLabel;
class IntValidator;
class WidgetCover;
class QScrollArea;
class QLineEdit;

#ifdef Q_OS_MACX
#define FIRST_DATA_PAGE_KEY_SEQ Qt::CTRL | Qt::Key_Up
#define LAST_DATA_PAGE_KEY_SEQ  Qt::CTRL | Qt::Key_Down
#else
#define FIRST_DATA_PAGE_KEY_SEQ Qt::CTRL | Qt::Key_Home
#define LAST_DATA_PAGE_KEY_SEQ  Qt::CTRL | Qt::Key_End
#endif


class QSpinBox;
CFG_KEY_LIST(DataView, QObject::tr("Data view (both grid and form)"),
     CFG_KEY_ENTRY(REFRESH_DATA,    QKeySequence::Refresh,                 QObject::tr("Refresh data"))
     CFG_KEY_ENTRY(FIND_IN_DATA,    QKeySequence::Find,                    QObject::tr("Find in data"))
     CFG_KEY_ENTRY(SHOW_GRID_VIEW,  Qt::CTRL | Qt::Key_BracketLeft,        QObject::tr("Switch to grid view of the data"))
     CFG_KEY_ENTRY(SHOW_FORM_VIEW,  Qt::CTRL | Qt::Key_BracketRight,       QObject::tr("Switch to form view of the data"))
     CFG_KEY_ENTRY(FIRST_PAGE,      Qt::CTRL | Qt::ALT | Qt::Key_PageUp,   QObject::tr("Go to first row on current page"))
     CFG_KEY_ENTRY(PREV_PAGE,       Qt::CTRL | Qt::ALT | Qt::Key_Left,     QObject::tr("Go to previous row"))
     CFG_KEY_ENTRY(NEXT_PAGE,       Qt::CTRL | Qt::ALT | Qt::Key_Right,    QObject::tr("Go to next row"))
     CFG_KEY_ENTRY(LAST_PAGE,       Qt::CTRL | Qt::ALT | Qt::Key_PageDown, QObject::tr("Go to last row on current page"))
)

#define DATAVIEW_KEYS CFG_KEYS_INSTANCE(DataView)

class GUI_API_EXPORT DataView : public QTabWidget, public ExtActionContainer
{
    Q_OBJECT

    public:
        enum Action
        {
            SHOW_GRID_VIEW,
            SHOW_FORM_VIEW,
            TABS_ON_TOP,
            TABS_AT_BOTTOM,
            FIND_IN_DATA,
            // Grid view
            REFRESH_DATA,
            FIRST_PAGE,
            PREV_PAGE,
            NEXT_PAGE,
            LAST_PAGE,
            PAGE_EDIT,
            FILTER_VALUE,
            FILTER,
            FILTER_STRING,
            FILTER_SQL,
            FILTER_REGEXP,
            FILTER_EXACT,
            FILTER_PER_COLUMN,
            GRID_TOTAL_ROWS,
            GRID_SELECTED_SUM_SEP,
            GRID_SELECTED_SUM,
            // SELECTIVE_COMMIT,
            // SELECTIVE_ROLLBACK,
            INSERT_ROW_BEFORE,
            INSERT_ROW_AFTER,
            INSERT_ROW_AT_END,
            // Form view
            FORM_TOTAL_ROWS,
            FORM_CURRENT_ROW
        };
        Q_ENUM(Action)

        enum class ActionGroup
        {
            FILTER_MODE,
            TABS_POSITION,
            INSERT_ROW_POSITIONING
        };

        enum ToolBar
        {
            TOOLBAR_GRID,
            TOOLBAR_FORM
        };

        explicit DataView(QWidget *parent = 0);

        void init(SqlQueryModel* model);

        FormView* getFormView() const;
        SqlQueryView* getGridView() const;
        SqlQueryModel* getModel() const;
        QToolBar* getToolBar(int toolbar) const;
        bool isUncommitted() const;

        static void staticInit();
        static void insertAction(ExtActionPrototype* action, ToolBar toolbar = TOOLBAR_GRID);
        static void insertActionBefore(ExtActionPrototype* action, Action beforeAction, ToolBar toolbar = TOOLBAR_GRID);
        static void insertActionAfter(ExtActionPrototype* action, Action afterAction, ToolBar toolbar = TOOLBAR_GRID);
        static void removeAction(ExtActionPrototype* action, ToolBar toolbar = TOOLBAR_GRID);

        bool getNavigationState() const;
        QVariant getSessionValue() const;
        void restoreFromSession(const QVariant& sessionValue);

    protected:
        void createActions();
        void setupDefShortcuts();
        void resizeColumnsInitiallyToContents();
        void resizeRowsInitiallyByDelegates();
        bool eventFilter(QObject* object, QEvent* event) override;

    private:
        enum class TabsPosition
        {
            TOP,
            BOTTOM
        };

        enum class IndexModifier
        {
            FIRST,
            PREV,
            NEXT,
            LAST
        };

        enum class FilterMode
        {
            STRING,
            SQL,
            REGEXP,
            EXACT
        };

        static void createStaticActions();
        static void loadTabsMode();

        void initFormView();
        void initFilter();
        void initUpdates();
        void initSlots();
        void initPageEdit();
        void initWidgetCover();
        void createContents();
        void createFilterPanel();
        void goToFormRow(IndexModifier idxMod);
        void goToFormRow(int row);
        void setNavigationState(bool enabled);
        void updateNavigationState();
        void updateGridNavigationState();
        void goToPage(const QString& pageStr);
        void updatePageEdit();
        void updateResultsCount(int resultsCount);
        void updateCurrentFormViewRow();
        void setFormViewEnabled(bool enabled);
        void initFormViewForNewRow();
        void formViewFocusFirstEditor();
        ExtLineEdit* columnFilterInput(int column) const;
        bool focusColumnFilter(int column, Qt::FocusReason reason);
        int edgeColumn(bool last) const;
        void connectColumnFilterInput(ExtLineEdit* edit);
        bool isColumnFilter(QWidget* widget) const;
        void recreateFilterInputs();
        void createFilteringActions();
        void setActionIcon(QAction *action, const QIcon &icon, QToolBar *toolbar);
        void filterModeSelected(QAction *action);
        void updateInsertDeleteActionsVisibility();

        static TabsPosition tabsPosition;
        static QHash<Action,QAction*> staticActions;
        static QHash<ActionGroup,QActionGroup*> staticActionGroups;

        FilterMode filterMode = FilterMode::STRING;
        QToolBar* gridToolBar = nullptr;
        QToolBar* formToolBar = nullptr;
        SqlQueryView* gridView = nullptr;
        SqlQueryModel* model = nullptr;
        FormView* formView = nullptr;
        QWidget* gridWidget = nullptr;
        QWidget* formWidget = nullptr;
        QScrollArea* perColumnFilterArea = nullptr;
        QWidget* perColumnWidget = nullptr;
        QWidget* perColumnPinnedWidget = nullptr;
        QWidget* perColumnAreaParent = nullptr;
        ExtLineEdit* filterEdit = nullptr;
        QLabel* rowCountLabel = nullptr;
        QLabel* selSumLabel = nullptr;
        QLabel* formViewRowCountLabel = nullptr;
        QLabel* formViewCurrentRowLabel = nullptr;
        QSpinBox* formViewCurrentRowSpin = nullptr;
        ExtLineEdit* pageEdit = nullptr;
        IntValidator* pageValidator = nullptr;
        bool navigationState = false;
        bool totalPagesAvailable = false;
        QMutex manualPageChangeMutex;
        bool uncommittedGrid = false;
        bool uncommittedForm = false;
        WidgetCover* widgetCover = nullptr;
        QList<ExtLineEdit*> filterInputs;
        QHash<int, ExtLineEdit*> pinnedFilterInputs;
        bool columnFiltersEdited = false;
        QStringList lastColumnFilterValues;
        QString lastSingleFilterValue;
        QWidget* filterLeftSpacer = nullptr;
        QWidget* filterRightSpacer = nullptr;
        int initialDefaultRowHeight = -1;
        QList<QAction*> gridInsertActions;
        QList<QAction*> gridDeleteActions;
        QList<QAction*> formInsertActions;
        QList<QAction*> formDeleteActions;
        QAction* formInsertDeleteSepAction = nullptr;

    signals:
        void commitStatusChanged(bool uncommitted);

    public slots:
        void refreshData(bool keepFocus = true);
        void resetSorting();
        void commit();
        void rollback();

    private slots:
        void dataLoadingEnded(bool successful);
        void executionSuccessful();
        void totalRowsAndPagesAvailable();
        void insertRow();
        void insertMultipleRows();
        void deleteRow();
        void commitGrid();
        void rollbackGrid();
        // void selectiveCommitGrid();
        // void selectiveRollbackGrid();
        void firstPage();
        void prevPage();
        void nextPage();
        void lastPage();
        void pageEntered();
        void applyFilter();
        void resetFilter();
        void commitForm();
        void rollbackForm();
        void firstRow();
        void prevRow();
        void nextRow();
        void lastRow();
        void columnSortingRequested(int columnIdx);
        void columnsHeaderMiddleClicked(int columnIdx);
        void tabChanged(int newIndex);
        void updateFormNavigationState();
        void updateFormCommitRollbackActions();
        void updateCommitRollbackActions(bool enabled);
        // void updateSelectiveCommitRollbackActions(bool enabled);
        void showGridView();
        void showFormView();
        void updateTabsMode();
        void filterModeSelected();
        void coverForGridCommit(int total);
        void updateGridCommitCover(int value);
        void hideGridCommitCover();
        void adjustColumnWidth(SqlQueryItem* item);
        void syncFilterScrollPosition();
        void resizeFilters();
        void resizeFilter(int section, int oldSize, int newSize);
        void togglePerColumnFiltering();
        void findInData();
        void updateTabHotKeys();
        void updateSelectionSum();
        void updatePinnedPerColumnWidgetGeometry();
        void updatePinnedFilterSizes(int logicalIndex, int oldSize, int newSize);
        void recreatePinnedPerColumnFilters();
        void goToVisualFormRow();
};

size_t qHash(DataView::ActionGroup action);

#endif // DATAVIEW_H
