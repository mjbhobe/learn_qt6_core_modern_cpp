#include "money.h"

#include <QString>
#include <QTest>

using loancalc::Amount;

class TestMoney : public QObject
{
    Q_OBJECT

private slots:
    void toMinorUnits_data();
    void toMinorUnits();
    void formatAmount_data();
    void formatAmount();
};

void TestMoney::toMinorUnits_data()
{
    QTest::addColumn<double>("major");
    QTest::addColumn<Amount>("expected");

    QTest::newRow("zero") << 0.0 << Amount{0};
    QTest::newRow("ten cents") << 0.10 << Amount{10};
    QTest::newRow("binary trap") << 0.29 << Amount{29};
    QTest::newRow("typical") << 1234.56 << Amount{123456};
    QTest::newRow("large") << 500000.00 << Amount{50000000};
    QTest::newRow("negative") << -2.50 << Amount{-250};
}

void TestMoney::toMinorUnits()
{
    // NOTE: this function will run for _every row_
    // you added in the toMinorUnits_data() function

    // retrieves data from _current row_
    QFETCH(double, major);
    QFETCH(Amount, expected);

    // Qualified, because this test function has the same name.
    QCOMPARE(loancalc::toMinorUnits(major), expected);
}

void TestMoney::formatAmount_data()
{
    QTest::addColumn<Amount>("minor");
    QTest::addColumn<QString>("expected");

    QTest::newRow("zero") << Amount{0} << QString("0.00");
    QTest::newRow("cents only") << Amount{5} << QString("0.05");
    QTest::newRow("typical") << Amount{123456} << QString("1234.56");
    QTest::newRow("negative cents") << Amount{-5} << QString("-0.05");
    QTest::newRow("negative") << Amount{-123456} << QString("-1234.56");
}

void TestMoney::formatAmount()
{
    QFETCH(Amount, minor);
    QFETCH(QString, expected);

    QCOMPARE(QString::fromStdString(loancalc::formatAmount(minor)), expected);
}

QTEST_APPLESS_MAIN(TestMoney)
#include "tst_money.moc"
