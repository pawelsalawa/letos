#include "parser/lexer.h"
#include "parser/keywords.h"
#include <QString>
#include <QtTest>

class LexerTest : public QObject
{
    Q_OBJECT

    public:
        LexerTest();

    private Q_SLOTS:
        void testStringCase1();
        void testStringCase2();
        void testFloat();
        void testHex1();
        void testHex2();
        void testBindParam1();
        void testBlobLiteral();
        void testDollarId();
        void testNotEqualOperator();
        void testIllegalBang();
        void testByteOrderMark();
        void testNormalizeWhitespaceTokens();
};

LexerTest::LexerTest()
{
    initKeywords();
}

void LexerTest::testStringCase1()
{
    QString sql = "INSERT INTO tab VALUES (1, 2, :val); /* test";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QVERIFY(tokens.size() == 20);
}

void LexerTest::testStringCase2()
{
    QString sql = "SELECT 1 = '1'";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QCOMPARE(tokens.size(), 7);
    QCOMPARE(tokens[2]->type, Token::INTEGER);
    QCOMPARE(tokens[6]->type, Token::STRING);
}

void LexerTest::testFloat()
{
    QString sql = "SELECT .2";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QVERIFY(tokens.size() == 3);
    QVERIFY(tokens[2]->type == Token::FLOAT);
}

void LexerTest::testHex1()
{
    QString sql = "SELECT 0x";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QVERIFY(tokens.size() == 3);
    QVERIFY(tokens[2]->type == Token::INVALID);
}

void LexerTest::testHex2()
{
    QString sql = "SELECT 0x5zzz";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QVERIFY(tokens.size() == 4);
    QVERIFY(tokens[2]->type == Token::INTEGER);
    QVERIFY(tokens[3]->type == Token::OTHER);
    QVERIFY(tokens[3]->value == "zzz");
}

void LexerTest::testBindParam1()
{
    QString sql = "SELECT * FROM test WHERE id = ?1 OR id = ?123 OR id = ? OR id = :id OR id = @id";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    TokenList bindTokens = tokens.filter(Token::BIND_PARAM);
    QVERIFY(bindTokens.size() == 5);
    QVERIFY(bindTokens[0]->value == "?1");
    QVERIFY(bindTokens[1]->value == "?123");
    QVERIFY(bindTokens[2]->value == "?");
    QVERIFY(bindTokens[3]->value == ":id");
    QVERIFY(bindTokens[4]->value == "@id");
}

void LexerTest::testBlobLiteral()
{
    QString sql = "SELECT X'010f0E'";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QCOMPARE(tokens.size(), 3);
    QCOMPARE(tokens[2]->value, "X'010f0E'");
}

void LexerTest::testDollarId()
{
    QString sql = "SELECT v$test";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QCOMPARE(tokens.size(), 3);
    QCOMPARE(tokens[2]->value, "v$test");
    QCOMPARE(tokens[2]->type, Token::OTHER);
}

void LexerTest::testNotEqualOperator()
{
    // Regression test: "!" must not be absorbed into the preceding identifier.
    // It used to lex "a!=0" as "a!" "=" "0" and rebuild it as "a! = 0".
    QString sql = "SELECT a FROM t WHERE a!=0";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QCOMPARE(tokens.size(), 13);
    QCOMPARE(tokens[10]->type, Token::OTHER);
    QCOMPARE(tokens[10]->value, "a");
    QCOMPARE(tokens[11]->type, Token::OPERATOR);
    QCOMPARE(tokens[11]->value, "!=");
    QCOMPARE(tokens[12]->type, Token::INTEGER);
    QCOMPARE(tokens[12]->value, "0");
}

void LexerTest::testIllegalBang()
{
    // A lone "!" is an invalid token; it must not consume the following character.
    QString sql = "SELECT !x";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    QCOMPARE(tokens.size(), 4);
    QCOMPARE(tokens[2]->type, Token::INVALID);
    QCOMPARE(tokens[2]->value, "!");
    QCOMPARE(tokens[3]->type, Token::OTHER);
    QCOMPARE(tokens[3]->value, "x");
}

void LexerTest::testByteOrderMark()
{
    const QChar bom(QChar::ByteOrderMark);
    const QString sql = QString("SELECT %1id%1suffix, '%1', \"a%1b\"").arg(bom);
    const TokenList tokens = Lexer::tokenize(sql);
    QCOMPARE(tokens.size(), 9);
    QCOMPARE(tokens[1]->type, Token::SPACE);
    QCOMPARE(tokens[2]->type, Token::OTHER);
    QCOMPARE(tokens[2]->value, QString("id%1suffix").arg(bom));
    QCOMPARE(tokens[5]->type, Token::STRING);
    QCOMPARE(tokens[5]->value, QString("'%1'").arg(bom));
    QCOMPARE(tokens[8]->value, QString("\"a%1b\"").arg(bom));
}

void LexerTest::testNormalizeWhitespaceTokens()
{
    QString sql = "SELECT 1\n"
                  "   FROM test\n  \n\n"
                  "\tWHERE id = 5";

    Lexer lex;
    TokenList tokens = lex.tokenize(sql);
    tokens.normalizeWhitespaceTokens();
    int i = 0;
    QCOMPARE(tokens.size(), 20);
    QCOMPARE(tokens[i++]->type, Token::KEYWORD);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::INTEGER);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::KEYWORD);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::OTHER);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::KEYWORD);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::OTHER);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::OPERATOR);
    QCOMPARE(tokens[i++]->type, Token::SPACE);
    QCOMPARE(tokens[i++]->type, Token::INTEGER);
}

QTEST_APPLESS_MAIN(LexerTest)

#include "tst_lexertest.moc"
