#ifndef DBANDROIDPATHDIALOG_H
#define DBANDROIDPATHDIALOG_H

#include "dbandroidurl.h"
#include <QDialog>

namespace Ui {
    class DbAndroidPathDialog;
}

class DbAndroid;
class LazyTrigger;
class QSortFilterProxyModel;
class QStringListModel;
class WidgetCover;

class DbAndroidPathDialog : public QDialog
{
        Q_OBJECT

    public:
        DbAndroidPathDialog(const DbAndroid* plugin, QWidget *parent = 0);
        ~DbAndroidPathDialog();
        void setUrl(const QString& url);
        void setUrl(const DbAndroidUrl& url);
        const DbAndroidUrl& getUrl() const;

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        void init();
        void updateUrl();
        void loadUrl();
        void refreshDevices();
        DbAndroidMode getSelectedMode() const;
        bool canLoadDatabases() const;
        void filterApplications(const QString& text);

        const DbAndroid* plugin = nullptr;
        DbAndroidUrl dbUrl;
        Ui::DbAndroidPathDialog *ui;
        LazyTrigger* dbListUpdateTrigger = nullptr;
        LazyTrigger* appListUpdateTrigger = nullptr;
        WidgetCover* dbListCover = nullptr;
        QStringListModel* appListModel = nullptr;
        QSortFilterProxyModel* appFilterModel = nullptr;
        bool updatingDbList = false;
        bool updatingAppList = false;
        bool suspendDbListUpdates = false;
        bool dbListPending = false;
        bool appOkay = true;
        quint64 dbListRevision = 0;
        quint64 appListRevision = 0;
        QString selectedApplication;

    private slots:
        void scheduleDbListUpdate();
        void scheduleAppListUpdate();
        void updateState();
        void refreshDbList();
        void refreshAppList();
        void updateDeviceList();
        void updateValidations();
        void handleUpdateDbList(const QStringList& dbList);
        void handleUpdateAppList(const QStringList& apps);
        void handleDbCreationUpdate(bool canCreateDatabases);
        void createNewDatabase();
        void deleteSelectedDatabase();
        void modeChanged(bool checked);

    public slots:
        void accept();
};

#endif // DBANDROIDPATHDIALOG_H
