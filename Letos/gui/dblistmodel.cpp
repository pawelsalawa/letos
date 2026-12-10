#include "dblistmodel.h"
#include "services/dbmanager.h"
#include "dbtree/dbtree.h"
#include "dbtree/dbtreemodel.h"
#include "uiconfig.h"
#include <QComboBox>
#include <algorithm>

DbListModel::DbListModel(QObject *parent) :
    QAbstractListModel(parent)
{
    unsortedList = DBLIST->getConnectedDbList();

    connect(DBLIST, SIGNAL(dbConnected(Db*)), this, SLOT(dbConnected(Db*)));
    connect(DBLIST, SIGNAL(dbDisconnected(Db*)), this, SLOT(dbDisconnected(Db*)));

    setSortMode(CFG_UI.General.SqlEditorDbListOrder.get());
}

DbListModel::~DbListModel()
{
}

QVariant DbListModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= dbList.size())
        return QVariant();

    if (role == Qt::DisplayRole || role == Qt::EditRole)
        return dbList[index.row()]->getName();

    return QVariant();
}

int DbListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;

    return dbList.count();
}

QModelIndex DbListModel::sibling(int row, int column, const QModelIndex &idx) const
{
    if (!idx.isValid() || column != 0 || row >= dbList.count())
        return QModelIndex();

    return createIndex(row, 0);
}

Db* DbListModel::getDb(int index)
{
    if (index < 0 || index >= dbList.size())
        return nullptr;

    return dbList[index];
}

int DbListModel::getIndexForDb(Db* db)
{
    return dbList.indexOf(db);
}

void DbListModel::setSortMode(DbListModel::SortMode sortMode)
{
    this->sortMode = sortMode;
    if (sortMode == SortMode::LikeDbTree)
        connect(DBTREE->getModel(), &DbTreeModel::databaseOrderChanged, this, &DbListModel::treeDatabaseOrderChanged, Qt::UniqueConnection);

    sort();
}

DbListModel::SortMode DbListModel::getSortMode() const
{
    return sortMode;
}

void DbListModel::setSortMode(const QString& sortMode)
{
    if (sortMode == "LikeDbTree")
        setSortMode(SortMode::LikeDbTree);
    else if (sortMode == "Alphabetical")
        setSortMode(SortMode::Alphabetical);
    else if (sortMode == "AlphabeticalCaseInsensitive")
        setSortMode(SortMode::AlphabeticalCaseInsensitive);
    else
        setSortMode(SortMode::ConnectionOrder);
}

QString DbListModel::getSortModeString() const
{
    switch (sortMode)
    {
        case DbListModel::SortMode::LikeDbTree:
            return "LikeDbTree";
        case DbListModel::SortMode::Alphabetical:
            return "Alphabetical";
        case DbListModel::SortMode::AlphabeticalCaseInsensitive:
            return "AlphabeticalCaseInsensitive";
        case DbListModel::SortMode::ConnectionOrder:
            break;
    }
    return "ConnectionOrder";
}

void DbListModel::setCombo(QComboBox* combo)
{
    comboBox = combo;
}

void DbListModel::sort()
{
    dbList = unsortedList;
    switch (sortMode)
    {
        case DbListModel::SortMode::LikeDbTree:
        {
            DbTreeComparer comparer;
            std::stable_sort(dbList.begin(), dbList.end(), comparer);
            break;
        }
        case DbListModel::SortMode::Alphabetical:
        {
            AlphaComparer comparer;
            std::sort(dbList.begin(), dbList.end(), comparer);
            break;
        }
        case DbListModel::SortMode::AlphabeticalCaseInsensitive:
        {
            AlphaComparer comparer(Qt::CaseInsensitive);
            std::sort(dbList.begin(), dbList.end(), comparer);
            break;
        }
        case DbListModel::SortMode::ConnectionOrder:
            break;
    }
}

void DbListModel::treeDatabaseOrderChanged()
{
    if (sortMode != SortMode::LikeDbTree || dbList.size() < 2)
        return;

    QList<Db*> ordered = dbList;
    std::stable_sort(ordered.begin(), ordered.end(), DbTreeComparer());
    if (dbList == ordered)
        return;

    emit layoutAboutToBeChanged({}, VerticalSortHint);
    const auto previousIndexes = persistentIndexList();
    QModelIndexList newIndexes;
    newIndexes.reserve(previousIndexes.size());
    for (const auto& index : previousIndexes)
        newIndexes.append(createIndex(ordered.indexOf(dbList[index.row()]), 0));

    dbList = ordered;
    changePersistentIndexList(previousIndexes, newIndexes);
    emit layoutChanged({}, VerticalSortHint);
}

void DbListModel::dbConnected(Db* db)
{
    // Db::open() emits connected() also when the database is already open.
    if (unsortedList.contains(db))
        return;

    QString current;
    if (comboBox)
    {
        current = comboBox->currentText();
        if (!current.isNull())
            comboBox->blockSignals(true);
    }

    beginResetModel();
    unsortedList += db;
    sort();
    endResetModel();

    if (comboBox)
    {
        if (!current.isNull())
            comboBox->setCurrentText(current);
        else
            comboBox->setCurrentText(dbList.first()->getName());

        comboBox->blockSignals(false);
    }
}

void DbListModel::dbDisconnected(Db* db)
{
    QString current;
    int newIdx = -1;
    if (comboBox)
    {
        if (db->getName() == comboBox->currentText())
            newIdx = 0;
        else
            current = comboBox->currentText();

        if (dbList.size() == 1 && dbList[0]->getName() == db->getName())
            comboBox->blockSignals(true);
    }

    beginResetModel();
    dbList.removeAll(db);
    unsortedList.removeAll(db);
    endResetModel();

    if (comboBox)
    {
        if (!dbList.isEmpty())
        {
            if (!current.isNull())
                comboBox->setCurrentText(current);
            else if (newIdx > -1)
                comboBox->setCurrentIndex(newIdx);
        }
        comboBox->blockSignals(false);
    }

    if (dbList.isEmpty())
        emit listCleared();
}

DbListModel::DbTreeComparer::DbTreeComparer()
{
    QList<DbTreeItem*> allItems = DBTREE->getModel()->getAllItemsAsFlatList();
    dbTreeOrder.clear();
    for (DbTreeItem* item : allItems)
    {
        if (item->getType() != DbTreeItem::Type::DB)
            continue;

        dbTreeOrder << item->text();
    }
}

bool DbListModel::DbTreeComparer::operator()(Db* db1, Db* db2)
{
    return dbTreeOrder.indexOf(db1->getName()) < dbTreeOrder.indexOf(db2->getName());
}

DbListModel::AlphaComparer::AlphaComparer(Qt::CaseSensitivity cs) :
    cs(cs)
{
}

bool DbListModel::AlphaComparer::operator()(Db* db1, Db* db2)
{
    return db1->getName().compare(db2->getName(), cs) < 0;
}
