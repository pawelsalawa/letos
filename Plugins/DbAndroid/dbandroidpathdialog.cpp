#include "dbandroidpathdialog.h"
#include "ui_dbandroidpathdialog.h"
#include "common/ipvalidator.h"
#include "dbandroid.h"
#include "common/widgetcover.h"
#include "adbmanager.h"
#include "uiutils.h"
#include "iconmanager.h"
#include "dbandroidconnection.h"
#include "dbandroidconnectionfactory.h"
#include "common/lazytrigger.h"
#include "common/utils.h"
#include <QAbstractItemView>
#include <QCoreApplication>
#include <QDebug>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QStringListModel>
#include <QtConcurrent/QtConcurrentRun>

namespace {
    struct DatabaseListResult
    {
        QStringList names;
        bool appOkay = false;
        bool connected = false;
    };
}

DbAndroidPathDialog::DbAndroidPathDialog(const DbAndroid* plugin, QWidget *parent) :
    QDialog(parent),
    plugin(plugin),
    ui(new Ui::DbAndroidPathDialog)
{
    init();
}

DbAndroidPathDialog::~DbAndroidPathDialog()
{
    delete ui;
}

void DbAndroidPathDialog::setUrl(const QString& url)
{
    dbUrl = DbAndroidUrl(url);
    loadUrl();
}

void DbAndroidPathDialog::setUrl(const DbAndroidUrl& url)
{
    dbUrl = url;
    loadUrl();
}

const DbAndroidUrl& DbAndroidPathDialog::getUrl() const
{
    return dbUrl;
}

void DbAndroidPathDialog::init()
{
    ui->setupUi(this);

    dbListCover = new WidgetCover(ui->databaseCombo);
    appListModel = new QStringListModel(ui->appCombo);
    appFilterModel = new QSortFilterProxyModel(ui->appCombo);
    appFilterModel->setSourceModel(appListModel);
    appFilterModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    ui->appCombo->setModel(appFilterModel);
    ui->appCombo->setCompleter(nullptr);
    ui->appCombo->view()->installEventFilter(this);
    ui->appCombo->lineEdit()->setPlaceholderText(ui->appCombo->placeholderText());
    ui->appCombo->lineEdit()->setClearButtonEnabled(true);
    connect(ui->appCombo->lineEdit(), &QLineEdit::textEdited, this, [this](QString text)
    {
        if (!selectedApplication.isEmpty() && selectedApplication != text)
        {
            selectedApplication.clear();
            ui->databaseCombo->clear();
            scheduleDbListUpdate();
        }

        const int previousCount = ui->appCombo->count();
        filterApplications(text);
        if (text.isEmpty() || ui->appCombo->count() == 0)
        {
            ui->appCombo->hidePopup();
        }
        else if (!ui->appCombo->view()->isVisible() || previousCount != ui->appCombo->count())
        {
            const QSignalBlocker editorSignals(ui->appCombo->lineEdit());
            ui->appCombo->showPopup();
        }
    });
    connect(ui->appCombo, &QComboBox::textActivated, this, [this](const QString& application)
    {
        if (selectedApplication == application)
            return;

        selectedApplication = application;
        filterApplications(application);
        ui->databaseCombo->clear();
        scheduleDbListUpdate();
    });

    ui->createDatabaseButton->setIcon(ICONS.PLUS);
    ui->deleteDatabaseButton->setIcon(ICONS.DELETE);


    dbListUpdateTrigger = new LazyTrigger(500, this, SLOT(refreshDbList()));
    appListUpdateTrigger = new LazyTrigger(500, this, SLOT(refreshAppList()));

    connect(ui->deviceCombo, &QComboBox::currentIndexChanged, this, [this]
    {
        ui->databaseCombo->clear();
        scheduleAppListUpdate();
        scheduleDbListUpdate();
    });
    connect(ui->databaseCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(updateState()));
    connect(ui->portSpin, SIGNAL(valueChanged(int)), this, SLOT(scheduleDbListUpdate()));
    connect(ui->createDatabaseButton, SIGNAL(clicked()), this, SLOT(createNewDatabase()));
    connect(ui->deleteDatabaseButton, SIGNAL(clicked()), this, SLOT(deleteSelectedDatabase()));
    connect(ui->passwordGroup, SIGNAL(toggled(bool)), this, SLOT(updateState()));
    connect(ui->passwordGroup, SIGNAL(toggled(bool)), this, SLOT(scheduleDbListUpdate()));
    connect(ui->passwordEdit, SIGNAL(textChanged(QString)), this, SLOT(scheduleDbListUpdate()));

    connect(plugin->getAdbManager(), &AdbManager::deviceDetailsChanged, this, &DbAndroidPathDialog::updateDeviceList);
    connect(plugin, &DbAndroid::adbReady, this, [this]
    {
        ui->usbRadio->setEnabled(true);
        ui->shellRadio->setEnabled(true);
    });
    if (!plugin->isAdbValid())
    {
        ui->ipRadio->setChecked(true);
        ui->usbRadio->setEnabled(false);
        ui->shellRadio->setEnabled(false);
    }
    else
    {
        refreshDevices();
    }

    connect(ui->ipRadio, SIGNAL(toggled(bool)), this, SLOT(modeChanged(bool)));
    connect(ui->usbRadio, SIGNAL(toggled(bool)), this, SLOT(modeChanged(bool)));
    connect(ui->shellRadio, SIGNAL(toggled(bool)), this, SLOT(modeChanged(bool)));
    connect(ui->ipEdit, SIGNAL(textChanged(QString)), this, SLOT(scheduleDbListUpdate()));

    handleDbCreationUpdate(false);
    updateState();
    adjustSize();
    scheduleDbListUpdate();
}

bool DbAndroidPathDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != ui->appCombo->view() || (event->type() != QEvent::KeyPress && event->type() != QEvent::ShortcutOverride))
        return QDialog::eventFilter(watched, event);

    // The native popup receives keys while it is open. Leave list navigation
    // to Qt and send editing keys back to the combo box's built-in editor.
    auto* key = static_cast<QKeyEvent*>(event);
    const bool isText = !key->text().isEmpty() && key->text().front().isPrint();
    const bool isEditing = key->matches(QKeySequence::SelectAll) || key->matches(QKeySequence::Copy) ||
        key->matches(QKeySequence::Paste) || key->matches(QKeySequence::Cut) ||
        key->matches(QKeySequence::Undo) || key->matches(QKeySequence::Redo);
    switch (key->key())
    {
        case Qt::Key_Backspace:
        case Qt::Key_Delete:
        case Qt::Key_Left:
        case Qt::Key_Right:
        case Qt::Key_Home:
        case Qt::Key_End:
            break;
        default:
            if (!isText && !isEditing)
                return QDialog::eventFilter(watched, event);
    }

    QCoreApplication::sendEvent(ui->appCombo->lineEdit(), event);
    return true;
}

void DbAndroidPathDialog::filterApplications(const QString& text)
{
    auto* combo = ui->appCombo;
    auto* editor = combo->lineEdit();
    const int cursorPosition = editor->cursorPosition();
    const QSignalBlocker comboSignals(combo);
    const QSignalBlocker editorSignals(editor);

    appFilterModel->setFilterFixedString(selectedApplication.isEmpty() ? text : QString());
    const int selectedIndex = selectedApplication.isEmpty() ? -1 : combo->findText(selectedApplication);
    if (combo->currentIndex() != selectedIndex)
        combo->setCurrentIndex(selectedIndex);
    if (editor->text() != text)
    {
        combo->setEditText(text);
        editor->setCursorPosition(cursorPosition);
    }
}

void DbAndroidPathDialog::updateUrl()
{
    DbAndroidMode mode = getSelectedMode();
    DbAndroidUrl url(mode);
    switch (mode)
    {
        case DbAndroidMode::NETWORK:
            url.setHost(ui->ipEdit->text());
            url.setPort(ui->portSpin->value());
            break;
        case DbAndroidMode::USB:
            url.setDevice(ui->deviceCombo->currentData().toString());
            url.setPort(ui->portSpin->value());
            break;
        case DbAndroidMode::SHELL:
            url.setDevice(ui->deviceCombo->currentData().toString());
            url.setApplication(selectedApplication);
            break;
        case DbAndroidMode::null:
            qCritical() << "Unknown mode in DbAndroidPathDialog::updateUrl()";
            return;
    }

    url.setDbName(ui->databaseCombo->currentText());
    if (mode != DbAndroidMode::SHELL && ui->passwordGroup->isChecked())
        url.setPassword(ui->passwordEdit->text());

    dbUrl = url;
}

void DbAndroidPathDialog::loadUrl()
{
    if (!dbUrl.isValid())
        return;

    suspendDbListUpdates = true;
    switch (dbUrl.getMode())
    {
        case DbAndroidMode::NETWORK:
            ui->ipRadio->setChecked(true);
            ui->ipEdit->setText(dbUrl.getHost());
            break;
        case DbAndroidMode::SHELL:
            ui->shellRadio->setChecked(true);
            ui->deviceCombo->setCurrentIndex(ui->deviceCombo->findData(dbUrl.getDevice()));
            selectedApplication = dbUrl.getApplication();
            ui->appCombo->setEditText(selectedApplication);
            break;
        case DbAndroidMode::USB:
            ui->usbRadio->setChecked(true);
            ui->deviceCombo->setCurrentIndex(ui->deviceCombo->findData(dbUrl.getDevice()));
            break;
        case DbAndroidMode::null:
            qCritical() << "Cannot load URL of mode 'null' in DbAndroidPathDialog::loadUrl().";
            break;
    }

    if (dbUrl.getPort() > 0)
        ui->portSpin->setValue(dbUrl.getPort());
    if (ui->databaseCombo->findText(dbUrl.getDbName()) == -1)
        ui->databaseCombo->addItem(dbUrl.getDbName());

    ui->databaseCombo->setCurrentText(dbUrl.getDbName());

    if (!dbUrl.getPassword().isNull())
    {
        ui->passwordGroup->setChecked(true);
        ui->passwordEdit->setText(dbUrl.getPassword());
    }

    suspendDbListUpdates = false;
    scheduleAppListUpdate();
    scheduleDbListUpdate();
}

void DbAndroidPathDialog::scheduleDbListUpdate()
{
    if (suspendDbListUpdates)
        return;

    ++dbListRevision;
    dbListPending = canLoadDatabases();
    appOkay = true;
    handleDbCreationUpdate(false);

    if (dbListPending)
    {
        dbListUpdateTrigger->schedule();
        dbListCover->show();
    }
    else
    {
        dbListUpdateTrigger->cancel();
        dbListCover->hide();
    }

    updateState();
}

void DbAndroidPathDialog::scheduleAppListUpdate()
{
    ++appListRevision;
    ui->appCombo->hidePopup();
    handleUpdateAppList({});
    const bool hasDevice = getSelectedMode() == DbAndroidMode::SHELL && !ui->deviceCombo->currentData().toString().isEmpty();
    ui->appCombo->setEnabled(false);
    if (!hasDevice)
    {
        appListUpdateTrigger->cancel();
        return;
    }

    appListUpdateTrigger->schedule();
}

void DbAndroidPathDialog::refreshDbList()
{
    if (updatingDbList || !dbListPending)
        return;

    updateUrl();
    const DbAndroidUrl url = dbUrl;
    auto* factory = plugin->getConnectionFactory();
    const quint64 revision = dbListRevision;
    ui->databaseCombo->clear();
    updatingDbList = true;

    auto* watcher = new QFutureWatcher<DatabaseListResult>(this);
    connect(watcher, &QFutureWatcher<DatabaseListResult>::finished, this, [this, watcher, revision]
    {
        const DatabaseListResult result = watcher->result();
        watcher->deleteLater();
        updatingDbList = false;

        if (revision != dbListRevision)
        {
            if (dbListPending)
                dbListUpdateTrigger->schedule();
            return;
        }

        appOkay = result.appOkay;
        handleUpdateDbList(result.names);
        handleDbCreationUpdate(result.connected && result.appOkay);
        dbListPending = false;
        dbListCover->hide();
        updateState();
    });

    watcher->setFuture(QtConcurrent::run(plugin->getDialogThreadPool(), [factory, url]
    {
        DatabaseListResult result;
        DbAndroidUrl lookupUrl(url);
        if (lookupUrl.getMode() == DbAndroidMode::SHELL && lookupUrl.getDbName().isEmpty())
            lookupUrl.setDbName(":memory:");

        QScopedPointer<DbAndroidConnection> connection(factory->create(lookupUrl));
        const QDeadlineTimer deadline(AdbManager::CONNECTION_TIMEOUT_MS);
        result.connected = connection->connectToAndroid(lookupUrl, deadline);
        if (result.connected)
        {
            result.names = connection->getDbList(deadline);
            connection->disconnectFromAndroid();
        }

        result.appOkay = connection->isAppOkay();
        return result;
    }));
}

void DbAndroidPathDialog::refreshAppList()
{
    const QString device = ui->deviceCombo->currentData().toString();
    if (updatingAppList || getSelectedMode() != DbAndroidMode::SHELL || device.isEmpty())
        return;

    const quint64 revision = appListRevision;
    auto* factory = plugin->getConnectionFactory();
    updatingAppList = true;

    auto* watcher = new QFutureWatcher<QStringList>(this);
    connect(watcher, &QFutureWatcher<QStringList>::finished, this, [this, watcher, revision]
    {
        const QStringList apps = watcher->result();
        watcher->deleteLater();
        updatingAppList = false;

        if (revision != appListRevision)
        {
            if (getSelectedMode() == DbAndroidMode::SHELL && !ui->deviceCombo->currentData().toString().isEmpty())
                appListUpdateTrigger->schedule();
            return;
        }

        handleUpdateAppList(apps);
        ui->appCombo->setEnabled(true);
    });

    watcher->setFuture(QtConcurrent::run(plugin->getDialogThreadPool(), [factory, device]
    {
        DbAndroidUrl url(DbAndroidMode::SHELL);
        url.setDevice(device);
        QScopedPointer<DbAndroidConnection> connection(factory->create(url));
        return connection->getAppList();
    }));
}

void DbAndroidPathDialog::refreshDevices()
{
    static_qstring(displayNameTpl, "%1 (%2)");
    ui->deviceCombo->clear();

    QString displayName;
    QList<AdbManager::Device> deviceDetails = plugin->getAdbManager()->getDeviceDetails();
    for (const AdbManager::Device& details : deviceDetails)
    {
        if (details.fullName.isEmpty())
            displayName = details.id;
        else
            displayName = displayNameTpl.arg(details.fullName, details.id);

        ui->deviceCombo->addItem(displayName, details.id);
    }
}

DbAndroidMode DbAndroidPathDialog::getSelectedMode() const
{
    if (ui->ipRadio->isChecked())
        return DbAndroidMode::NETWORK;

    if (ui->usbRadio->isChecked())
        return DbAndroidMode::USB;

    return DbAndroidMode::SHELL;
}

bool DbAndroidPathDialog::canLoadDatabases() const
{
    const auto mode = getSelectedMode();
    if (mode == DbAndroidMode::NETWORK)
        return IpValidator::check(ui->ipEdit->text());

    return !ui->deviceCombo->currentData().toString().isEmpty() &&
        (mode != DbAndroidMode::SHELL || !selectedApplication.isEmpty());
}

void DbAndroidPathDialog::updateDeviceList()
{
    const QString oldDevice = ui->deviceCombo->currentData().toString();
    {
        const QSignalBlocker blocker(ui->deviceCombo);
        refreshDevices();
        const int index = ui->deviceCombo->findData(oldDevice);
        if (index >= 0)
            ui->deviceCombo->setCurrentIndex(index);
    }

    if (oldDevice != ui->deviceCombo->currentData().toString())
    {
        ui->databaseCombo->clear();
        scheduleAppListUpdate();
        scheduleDbListUpdate();
    }
    updateValidations();
}

void DbAndroidPathDialog::updateValidations()
{
    bool ipOk = true;
    bool deviceOk = true;
    if (ui->ipRadio->isChecked())
    {
        ipOk = IpValidator::check(ui->ipEdit->text());
        setValidState(ui->ipEdit, ipOk, tr("Enter valid IP address."));
    }
    else
    {
        deviceOk = !ui->deviceCombo->currentData().toString().isEmpty();
        setValidState(ui->deviceCombo, deviceOk, tr("Pick Android device."));
    }

    bool dbOk = !ui->databaseCombo->currentText().isEmpty();
    setValidState(ui->databaseCombo, dbOk, tr("Pick Android database."));

    const bool appSelected = getSelectedMode() != DbAndroidMode::SHELL || !selectedApplication.isEmpty();
    if (getSelectedMode() == DbAndroidMode::SHELL)
        setValidState(ui->appGroup, appSelected && appOkay,
                      appSelected ? tr("Selected Android application is unknown, or not debuggable.") : tr("Pick Android application."));

    ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(ipOk && deviceOk && dbOk && appSelected && !dbListPending);
}

void DbAndroidPathDialog::handleUpdateDbList(const QStringList& dbList)
{
    ui->databaseCombo->addItems(dbList);
    if (dbList.contains(dbUrl.getDbName()))
        ui->databaseCombo->setCurrentText(dbUrl.getDbName());
}

void DbAndroidPathDialog::handleUpdateAppList(const QStringList& apps)
{
    const QString text = ui->appCombo->currentText();
    const QSignalBlocker comboSignals(ui->appCombo);
    const QSignalBlocker editorSignals(ui->appCombo->lineEdit());
    appListModel->setStringList(apps);
    filterApplications(text);
}

void DbAndroidPathDialog::handleDbCreationUpdate(bool canCreateDatabases)
{
    ui->createDatabaseButton->setEnabled(canCreateDatabases);
}

void DbAndroidPathDialog::createNewDatabase()
{
    DbAndroidUrl tmpUrl(dbUrl);
    tmpUrl.setDbName(QString());

    DbAndroidConnection::ExecutionResult results;
    QString name;
    bool ok = false;
    while (!ok)
    {
        name = QInputDialog::getText(this, tr("Create new database"), tr("Please provide name for the new database.\n"
                                                                         "It's the name which Android application will use to connect to the database:"));

        if (name.isNull())
            break;

        if (ui->databaseCombo->findText(name) > -1)
        {
            QMessageBox::warning(this, tr("Invalid name"), tr("Database with the same name (%1) already exists on the device.\n"
                                                              "The name must be unique."));
            continue;
        }

        tmpUrl.setDbName(name);
        QScopedPointer<DbAndroidConnection> connection(plugin->getConnectionFactory()->create(tmpUrl));
        if (!connection->connectToAndroid(tmpUrl))
        {
            QMessageBox::warning(this, tr("Invalid name"), tr("Could not create database '%1', because could not connect to the device.").arg(name));
            continue;
        }

        results = connection->executeQuery("PRAGMA encoding;");
        ok = !results.wasError && results.resultDataList.size() > 0;
        connection->disconnectFromAndroid();

        if (!ok)
            QMessageBox::warning(this, tr("Invalid name"), tr("Could not create database '%1'.\nDetails: %2").arg(name, results.errorMsg));
    }

    if (ok)
    {
        ui->databaseCombo->addItem(name);
        ui->databaseCombo->setCurrentText(name);
    }
}

void DbAndroidPathDialog::deleteSelectedDatabase()
{
    updateUrl();
    QString dbName = dbUrl.getDbName();

    QMessageBox::StandardButton res = QMessageBox::question(this, tr("Delete database"), tr("Are you sure you want to delete database '%1' from %2?")
                                                            .arg(dbName, dbUrl.getDisplayName()));

    if (res != QMessageBox::Yes)
        return;

    int idx = ui->databaseCombo->findText(dbName);
    if (idx < 0)
    {
        QStringList dbList;
        for (int i = 0, total = ui->databaseCombo->count(); i < total; ++i)
            dbList << ui->databaseCombo->itemText(i);

        qCritical() << "Tried to delete database, but it's not in the list of databases:" << dbName << "and the list is:" << dbList;
        return;
    }

    // Local db instance, will close on deletion.
    QScopedPointer<DbAndroidConnection> connection(plugin->getConnectionFactory()->create(dbUrl));
    if (!connection->connectToAndroid(dbUrl))
    {
        QMessageBox::critical(this, tr("Error deleting"), tr("Could not connect to %1 in order to delete database '%2'.").arg(dbUrl.getDisplayName(), dbName));
        return;
    }

    if (!connection->deleteDatabase(dbName))
    {
        QMessageBox::critical(this, tr("Error deleting"), tr("Could not delete database named '%1' from the device.\n"
                                                             "Android device refused deletion, or it was impossible.").arg(dbName));

        connection->disconnectFromAndroid();
        return;
    }
    connection->disconnectFromAndroid();

    ui->databaseCombo->removeItem(idx);
    if (ui->databaseCombo->count() > 0)
    {
        if (idx < ui->databaseCombo->count())
            ui->databaseCombo->setCurrentIndex(idx);
        else
            ui->databaseCombo->setCurrentIndex(ui->databaseCombo->count() - 1);
    }
}

void DbAndroidPathDialog::modeChanged(bool checked)
{
    if (!checked)
        return;

    ui->databaseCombo->clear();
    updateState();
    adjustSize();
    scheduleAppListUpdate();

    scheduleDbListUpdate();
}

void DbAndroidPathDialog::accept()
{
    if (!ui->buttonBox->button(QDialogButtonBox::Ok)->isEnabled())
        return;

    updateUrl();
    QDialog::accept();
}

void DbAndroidPathDialog::updateState()
{
    DbAndroidMode mode = getSelectedMode();

    ui->deviceGroup->setVisible(mode == DbAndroidMode::SHELL || mode == DbAndroidMode::USB);
    ui->ipGroup->setVisible(mode == DbAndroidMode::NETWORK);
    ui->portGroup->setVisible(mode == DbAndroidMode::NETWORK || mode == DbAndroidMode::USB);
    ui->appGroup->setVisible(mode == DbAndroidMode::SHELL);
    ui->passwordGroup->setVisible(mode == DbAndroidMode::NETWORK || mode == DbAndroidMode::USB);

    ui->deleteDatabaseButton->setEnabled(canLoadDatabases() && !dbListPending && ui->databaseCombo->currentIndex() > -1);
    ui->passwordEdit->setEnabled(ui->passwordGroup->isChecked());
    updateValidations();
}
