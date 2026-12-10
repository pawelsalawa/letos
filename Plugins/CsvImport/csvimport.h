#ifndef CSVIMPORT_H
#define CSVIMPORT_H

#include "csvimport_global.h"
#include "plugins/importplugin.h"
#include "plugins/genericplugin.h"
#include "config_builder.h"
#include "csvserializer.h"
#include <optional>

CFG_CATEGORIES_EX(CsvImportConfig, CSVIMPORTSHARED_EXPORT,
     CFG_CATEGORY_EX(CsvImport, CSVIMPORTSHARED_EXPORT,
         CFG_ENTRY(bool,    FirstRowAsColumns, false)
         CFG_ENTRY(int,     Separator,         0)
         CFG_ENTRY(QString, CustomSeparator,   QString())
         CFG_ENTRY(bool,    NullValues,        false)
         CFG_ENTRY(QString, NullValueString,   QString())
         CFG_ENTRY(bool,    QuotationMark,     true)
     )
)

class QFile;
class QTextStream;

class CSVIMPORTSHARED_EXPORT CsvImport : public GenericPlugin, public ImportPlugin
{
        Q_OBJECT
        LETOS_PLUGIN("csvimport.json")

    public:
        CsvImport();

        QString getDataSourceTypeName() const;
        ImportManager::StandardConfigFlags standardOptionsToEnable() const;
        bool beforeImport(const ImportManager::StandardImportConfig& config);
        void afterImport();
        QList<ColumnDefinition> getColumns() const;
        QList<QVariant> next();
        CfgMain* getConfig();
        QString getImportConfigFormName() const;
        bool validateOptions();
        QString getFileFilter() const;
        bool init();
        void deinit();

    private:
        bool extractColumns();
        CsvFormat defineCsvFormat();

        QFile* file = nullptr;
        QTextStream* stream = nullptr;
        std::optional<CsvReader> reader;
        QStringList firstDataRow;
        QStringList columnNames;
        CFG_LOCAL_PERSISTABLE(CsvImportConfig, cfg)
};

#endif // CSVIMPORT_H
