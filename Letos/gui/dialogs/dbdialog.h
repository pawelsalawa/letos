#ifndef DBDIALOG_H
#define DBDIALOG_H

#include "db/db.h"
#include "db/dbpluginoption.h"
#include "gui_global.h"
#include <QDialog>
#include <QList>
#include <QHash>
#include <QStringList>

class DbPlugin;
class QGridLayout;
struct DbPluginOption;
class ImmediateTooltip;
class QTimer;
class WidgetCover;

namespace Ui {
    class DbDialog;
}

class GUI_API_EXPORT DbDialog : public QDialog
{
    Q_OBJECT

    public:
        enum Mode
        {
            ADD,
            EDIT
        };

        DbDialog(Mode mode, QWidget *parent = 0);
        ~DbDialog();

        void setDb(Db* db);
        void setPermanent(bool perm);

        QString getPath();
        void setPath(const QString& path);
        QString getName();
        QHash<QString,QVariant> collectOptions();
        bool isPermanent();
        void setDoAutoTest(bool value);
        void setCreateMode(bool createDbMode);

    protected:
        void changeEvent(QEvent *e);
        void showEvent(QShowEvent* e);
        void dragEnterEvent(QDragEnterEvent* e);
        void dropEvent(QDropEvent*e);

    private:
        void init();
        void updateOptions();
        void addOption(const DbPluginOption& option, int& row);
        QWidget* getEditor(const DbPluginOption& opt, QWidget *&editorHelper);
        QVariant getValueFrom(DbPluginOption::Type type, QWidget* editor);
        void setValueFor(DbPluginOption::Type type, QWidget* editor, const QVariant& value);
        void updateType();
        bool testDatabase(QString& errorMsg);
        bool validate();
        void updateState();
        void updateNameLink();
        void setNameLabelText(const QString& value);
        DbPlugin* getCurrentPlugin() const;
        void setBrowsePending(bool pending);

        Ui::DbDialog *ui = nullptr;
        Mode mode;
        QStringList existingDatabaseNames;
        Db* db = nullptr;
        // QHash<QString,DbPlugin*> dbPlugins;
        QList<QWidget*> optionWidgets;
        QHash<QString,QWidget*> optionKeyToWidget;
        QHash<QString,DbPluginOption::Type> optionKeyToType;
        QHash<QWidget*,QString> helperToKey;
        QWidget* lastWidgetInTabOrder = nullptr;
        DbPluginOption::CustomBrowseHandler customBrowseHandler = nullptr;
        DbPluginOption::AsyncCustomBrowseHandler asyncCustomBrowseHandler = nullptr;
        QTimer* browseCoverTimer = nullptr;
        WidgetCover* browseCover = nullptr;
        bool disableTypeAutodetection = false;
        bool doAutoTest = false;
        bool nameManuallyEdited = false;
        bool createMode = false;
        ImmediateTooltip* connIconTooltip = nullptr;
        QString initialBrowseTooltip;

        static const constexpr int ADDITIONAL_ROWS_BEGIN_INDEX = 1;

    private slots:
        void typeChanged(int index);
        void valueForNameGenerationChanged();
        void browseForFile();
        void fileChanged(const QString &arg1);
        void browseClicked();
        void testConnectionClicked();
        void propertyChanged();
        void dbTypeChanged(int index);
        void nameModified(const QString &value);
        void updateCreateMode();
        void toggleNameEdit();

    public slots:
        void accept();
};

#endif // DBDIALOG_H
