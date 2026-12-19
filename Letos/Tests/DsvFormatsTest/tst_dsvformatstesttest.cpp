#include <QString>
#include <QList>
#include <QStringList>
#include <QtTest>
#include <QBuffer>
#include <QStringEncoder>
#include "tsvserializer.h"
#include "csvserializer.h"
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#include <QtSystemDetection>
#else
#include <qsystemdetection.h>
#endif

// TODO Add tests for CsvSerializer

class DsvFormatsTestTest : public QObject
{
        Q_OBJECT

    public:
        DsvFormatsTestTest();

private:
        QString toString(const QList<QStringList>& input);

        QList<QStringList> sampleData;
        QList<QStringList> sampleDeserializedData;
        QString sampleTsv;

    private Q_SLOTS:
        void initTestCase();
        void cleanupTestCase();
        void testTsv1();
        void testTsv2();
        void testTsvSerializeCrLf();
        void testTsvDeserializeCrLf();
        void testCsv1();
        void testCsv2Unix();
        void testCsv2Win();
        void testCsv2Mac();
        void testCsv3Unix();
        void testCsv3Win();
        void testCsv3Mac();
        void testCsvReaderUnicode_data();
        void testCsvReaderUnicode();
        void testCsvReaderLookahead_data();
        void testCsvReaderLookahead();
        void testCsvReaderLongSeparator();
        void testCsvPerformance();
};

DsvFormatsTestTest::DsvFormatsTestTest()
{
}

QString DsvFormatsTestTest::toString(const QList<QStringList>& input)
{
    QStringList outputLines;
    for (const QStringList& list : input)
        outputLines << "QStringList("+list.join(", ")+")";

    return "QList(\n    "+outputLines.join(",\n    ")+"\n)";
}

void DsvFormatsTestTest::initTestCase()
{
    sampleData << QStringList{"a", "b c", "\"d\""};
    sampleData << QStringList{"a\"a\"", "\"b\"c\"", "d\"\"e"};
    sampleData << QStringList{"a\na", "b\tc", "d\t\"e"};
    sampleData << QStringList{"a", "", "b", ""};

#ifdef Q_OS_MACX
    QString lineSep = "\r";
#else
    QString lineSep = "\n";
#endif

    sampleTsv = "";
    sampleTsv += "a\tb c\t\"d\"";
    sampleTsv += lineSep;
    sampleTsv += "a\"a\"\t\"b\"c\"\td\"\"e";
    sampleTsv += lineSep;
    sampleTsv += "\"a\na\"\t\"b\tc\"\t\"d\t\"\"e\"";
    sampleTsv += lineSep;
    sampleTsv += "a\t\tb\t";

    sampleDeserializedData << QStringList{"a", "b c", "\"d\""};
    sampleDeserializedData << QStringList{"a\"a\"", "\"b\"c\"", "d\"\"e"};
    sampleDeserializedData << QStringList{"a\na", "\"b", "c\"", "\"d", "\"\"e\""};
    sampleDeserializedData << QStringList{"a", "", "b", ""};
}

void DsvFormatsTestTest::cleanupTestCase()
{
}

void DsvFormatsTestTest::testTsv1()
{
    QString result = TsvSerializer::serialize(sampleData);

    QString common = "";
    int i = 0;
    if (result != sampleTsv)
    {
        int lgt = qMax(result.length(), sampleTsv.length());
        for (i = 0; i < lgt && result[i] == sampleTsv[i]; i++)
            common.append(result[i]);
    }

    QVERIFY2(result == sampleTsv, QString("Mismatch after %1: %2\nSample: %3\nGot   : %4").arg(i).arg(common, sampleTsv, result).toLocal8Bit().data());
}

void DsvFormatsTestTest::testTsv2()
{
    QList<QStringList> result = TsvSerializer::deserialize(sampleTsv);

    QVERIFY2(result == sampleDeserializedData, QString("Sample: %1\nGot: %2").arg(toString(sampleDeserializedData), toString(result)).toLocal8Bit().data());
}

void DsvFormatsTestTest::testTsvSerializeCrLf()
{
    QList<QStringList> rows = {
        {"a\rb", "c\"d\re"}
    };
    QString serialized = TsvSerializer::serialize(rows);
    QCOMPARE(serialized, QString("\"a\rb\"\t\"c\"\"d\re\""));
}

void DsvFormatsTestTest::testTsvDeserializeCrLf()
{
    QString excelData = "a\tb\r\nc\td\r\n";
    QList<QStringList> expected = {
        {"a", "b"},
        {"c", "d"}
    };
    QCOMPARE(TsvSerializer::deserialize(excelData), expected);
}

void DsvFormatsTestTest::testCsv1()
{
    QList<QStringList> result = CsvSerializer::deserialize(QString("a,\"\""), CsvFormat::DEFAULT);

    QVERIFY(result.size() == 1);
    QVERIFY(result.first().size() == 2);
}

void DsvFormatsTestTest::testCsv2Unix()
{
    QString data = "v1,v2\nv3,v4\n";
    QList<QStringList> result = CsvSerializer::deserialize(data, CsvFormat::DEFAULT);
    QCOMPARE(result.size(), 2);
    QCOMPARE(result[0].size(), 2);
    QCOMPARE(result[0][0], "v1");
    QCOMPARE(result[0][1], "v2");
    QCOMPARE(result[1].size(), 2);
    QCOMPARE(result[1][0], "v3");
    QCOMPARE(result[1][1], "v4");
}

void DsvFormatsTestTest::testCsv2Win()
{
    QString data = "v1,v2\r\nv3,v4\r\n";
    QList<QStringList> result = CsvSerializer::deserialize(data, CsvFormat::DEFAULT);
    QCOMPARE(result.size(), 2);
    QCOMPARE(result[0].size(), 2);
    QCOMPARE(result[0][0], "v1");
    QCOMPARE(result[0][1], "v2");
    QCOMPARE(result[1].size(), 2);
    QCOMPARE(result[1][0], "v3");
    QCOMPARE(result[1][1], "v4");
}

void DsvFormatsTestTest::testCsv2Mac()
{
    QString data = "v1,v2\rv3,v4\r";
    QList<QStringList> result = CsvSerializer::deserialize(data, CsvFormat::DEFAULT);
    QCOMPARE(result.size(), 2);
    QCOMPARE(result[0].size(), 2);
    QCOMPARE(result[0][0], "v1");
    QCOMPARE(result[0][1], "v2");
    QCOMPARE(result[1].size(), 2);
    QCOMPARE(result[1][0], "v3");
    QCOMPARE(result[1][1], "v4");
}

void DsvFormatsTestTest::testCsv3Unix()
{
    QString data = "v1,v2\nv3,v4\n";
    QTextStream stream(&data);
    QList<QStringList> result;
    result << CsvSerializer::deserializeOneEntry(stream, CsvFormat::DEFAULT);
    result << CsvSerializer::deserializeOneEntry(stream, CsvFormat::DEFAULT);

    QCOMPARE(result.size(), 2);
    QCOMPARE(result[0].size(), 2);
    QCOMPARE(result[0][0], "v1");
    QCOMPARE(result[0][1], "v2");
    QCOMPARE(result[1].size(), 2);
    QCOMPARE(result[1][0], "v3");
    QCOMPARE(result[1][1], "v4");
}

void DsvFormatsTestTest::testCsv3Win()
{
    QString data = "v1,v2\r\nv3,v4\r\n";
    QTextStream stream(&data);
    QList<QStringList> result;
    result << CsvSerializer::deserializeOneEntry(stream, CsvFormat::DEFAULT);
    result << CsvSerializer::deserializeOneEntry(stream, CsvFormat::DEFAULT);

    QCOMPARE(result.size(), 2);
    QCOMPARE(result[0].size(), 2);
    QCOMPARE(result[0][0], "v1");
    QCOMPARE(result[0][1], "v2");
    QCOMPARE(result[1].size(), 2);
    QCOMPARE(result[1][0], "v3");
    QCOMPARE(result[1][1], "v4");
}

void DsvFormatsTestTest::testCsv3Mac()
{
    QString data = "v1,v2\rv3,v4\r";
    QTextStream stream(&data);
    QList<QStringList> result;
    result << CsvSerializer::deserializeOneEntry(stream, CsvFormat::DEFAULT);
    result << CsvSerializer::deserializeOneEntry(stream, CsvFormat::DEFAULT);

    QCOMPARE(result.size(), 2);
    QCOMPARE(result[0].size(), 2);
    QCOMPARE(result[0][0], "v1");
    QCOMPARE(result[0][1], "v2");
    QCOMPARE(result[1].size(), 2);
    QCOMPARE(result[1][0], "v3");
    QCOMPARE(result[1][1], "v4");
}

void DsvFormatsTestTest::testCsvReaderUnicode_data()
{
    QTest::addColumn<int>("encoding");
    QTest::addColumn<QString>("lineEnding");

    for (auto encoding : {QStringConverter::Utf8, QStringConverter::Utf16LE, QStringConverter::Utf16BE})
    {
        for (const QString& lineEnding : {QString("\n"), QString("\r\n"), QString("\r")})
        {
            QByteArray name = QByteArray(QStringConverter::nameForEncoding(encoding)) + '-' + lineEnding.toLatin1().toHex();
            QTest::newRow(name.constData()) << int(encoding) << lineEnding;
        }
    }
}

void DsvFormatsTestTest::testCsvReaderUnicode()
{
    QFETCH(int, encoding);
    QFETCH(QString, lineEnding);

    const QStringList input = {"name,value", QStringLiteral("\u0141\u00f3d\u017a,one"),
                               QStringLiteral("\U0001f680,\"two, \"\"quoted\"\"\nlines\"")};
    QByteArray bytes = QStringEncoder(QStringConverter::Encoding(encoding))(input.join(lineEnding));
    QBuffer buffer(&bytes);
    QVERIFY(buffer.open(QIODevice::ReadOnly));
    QTextStream stream(&buffer);
    stream.setEncoding(QStringConverter::Encoding(encoding));
    CsvReader reader(stream, CsvFormat::DEFAULT);

    QCOMPARE(reader.next(), (QStringList{"name", "value"}));
    QCOMPARE(reader.next(), (QStringList{QStringLiteral("\u0141\u00f3d\u017a"), "one"}));
    QCOMPARE(reader.next(), (QStringList{QStringLiteral("\U0001f680"), "two, \"quoted\"\nlines"}));
    QVERIFY(reader.atEnd());
    QVERIFY(reader.next().isEmpty());
}

void DsvFormatsTestTest::testCsvReaderLookahead_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<QStringList>("expected");
    QTest::newRow("invalid-utf8-after-cr") << QByteArray::fromHex("610dff620d63")
                                           << QStringList{"a", QStringLiteral("\ufffdb"), "c"};
    QTest::newRow("embedded-bom-after-cr") << QByteArray::fromHex("610defbbbf620d63")
                                            << QStringList{"a", QStringLiteral("\ufeffb"), "c"};
    QTest::newRow("last-character-buffered") << QByteArray("a\rb") << QStringList{"a", "b"};
    QTest::newRow("last-supplementary-character") << QByteArray::fromHex("610df09f9a80")
                                                  << QStringList{"a", QStringLiteral("\U0001f680")};
    QTest::newRow("last-row-empty") << QByteArray("a\r\r") << QStringList{"a", ""};
}

void DsvFormatsTestTest::testCsvReaderLookahead()
{
    QFETCH(QByteArray, bytes);
    QFETCH(QStringList, expected);

    QTemporaryFile file;
    QVERIFY(file.open());
    QCOMPARE(file.write(bytes), bytes.size());
    QVERIFY(file.seek(0));
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    CsvReader reader(stream, CsvFormat::DEFAULT);

    for (const QString& field : expected)
    {
        QVERIFY(!reader.atEnd());
        QCOMPARE(reader.next(), QStringList{field});
    }
    QVERIFY(reader.atEnd());
    QVERIFY(reader.next().isEmpty());
}

void DsvFormatsTestTest::testCsvReaderLongSeparator()
{
    QString input = QStringLiteral("name|||value\nfull|||one|\n\U0001f680|||three");
    QTextStream stream(&input);
    CsvFormat format(QStringList{"|||"}, QStringList{"\r\n", "\n", "\r"});
    format.strictColumnSeparator = true;
    CsvReader reader(stream, format);

    QCOMPARE(reader.next(), (QStringList{"name", "value"}));
    QCOMPARE(reader.next(), (QStringList{"full", "one|"}));
    QCOMPARE(reader.next(), (QStringList{QStringLiteral("\U0001f680"), "three"}));
    QVERIFY(reader.atEnd());
}

void DsvFormatsTestTest::testCsvPerformance()
{
    QString input;
    for (int i = 0; i < 10000; i++)
        input += "abc,d,g,\"jkl\nh\",mno\r\n";

    QTemporaryFile theFile;
    if (!theFile.open())
    {
        qCritical() << "Failed to open" << theFile.fileName();
        return;
    }
    theFile.write(input.toLatin1());
    theFile.seek(0);
    QTextStream stream(&theFile);

    QElapsedTimer timer;
    timer.start();
    QList<QStringList> result = CsvSerializer::deserialize(stream, CsvFormat::DEFAULT);
    int time = timer.elapsed();

    QVERIFY(result.size() == 10000);
    QVERIFY(result.first().size() == 5);
    QVERIFY(result.last().size() == 5);

    qDebug() << "Deserialization time:" << time;
}

QTEST_APPLESS_MAIN(DsvFormatsTestTest)

#include "tst_dsvformatstesttest.moc"
