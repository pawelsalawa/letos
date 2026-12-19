#include "sqlformatterplugin.h"
#include "parser/parser.h"
#include "db/db.h"
#include <QDebug>

QString SqlFormatterPlugin::format(const QString& code, Db* contextDb)
{
    Q_UNUSED(contextDb);
    Parser parser;
    if (!parser.parse(code))
    {
        qWarning() << "Could not parse SQL in order to format it. The SQL was:" << code;
        return code;
    }

    QString result;
    for (SqliteQueryPtr query : parser.getQueries())
    {
        QString formatted = format(query);
        if (!result.isEmpty() && !result.endsWith('\n'))
            result += '\n';

        result += formatted;
    }

    return result;
}

QString SqlFormatterPlugin::getLanguage() const
{
    return "sql";
}
