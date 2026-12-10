#ifndef CSVSERIALIZER_H
#define CSVSERIALIZER_H

#include "core_global.h"
#include "csvformat.h"
#include <QList>
#include <QTextStream>

class API_EXPORT CsvSerializer
{
    public:
        static QString serialize(const QList<QStringList>& data, const CsvFormat& format);
        static QString serialize(const QStringList& data, const CsvFormat& format);
        static QList<QStringList> deserialize(const QString& data, const CsvFormat& format);
        static QList<QList<QByteArray>> deserialize(const QByteArray& data, const CsvFormat& format);
        static QList<QStringList> deserialize(QTextStream& data, const CsvFormat& format);
        static QStringList deserializeOneEntry(QTextStream& data, const CsvFormat& format);
};

class API_EXPORT CsvReader
{
    public:
        // The stream must outlive the reader.
        CsvReader(QTextStream& stream, const CsvFormat& format);
        bool atEnd() const;
        QStringList next();

    private:
        Q_DISABLE_COPY_MOVE(CsvReader)

        QTextStream& stream;
        CsvFormat format;
        QList<QChar> ahead;
};

#endif // CSVSERIALIZER_H
