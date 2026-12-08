#include "amortization.h"

#include <QDate>
#include <QTest>

#include <cstddef>

using loancalc::Amount;
using loancalc::Installment;
using loancalc::LoanTerms;

namespace {

LoanTerms makeTerms(double principal, double ratePercent, int months,
                    QDate firstDueDate = QDate(2027, 1, 31))
{
    return LoanTerms{loancalc::toMinorUnits(principal), ratePercent, months, firstDueDate};
}

// Three loans used by more than one test.
void addSampleLoans()
{
    QTest::addColumn<double>("principal");
    QTest::addColumn<double>("ratePercent");
    QTest::addColumn<int>("months");
    QTest::addColumn<Amount>("expectedPayment");

    QTest::newRow("personal loan") << 500000.00 << 8.5 << 24 << Amount{2272784};
    QTest::newRow("home loan") << 2500000.00 << 9.25 << 240 << Amount{2289667};
    QTest::newRow("short loan") << 18000.00 << 10.99 << 12 << Amount{159079};
}

} // namespace

class TestAmortization : public QObject
{
    Q_OBJECT

private slots:
    void monthlyPayment_data();
    void monthlyPayment();
    void scheduleRepaysPrincipalExactly_data();
    void scheduleRepaysPrincipalExactly();
    void zeroRateLoan();
    void dueDatesKeepTheDayOfMonth();
    void invalidTermsGiveEmptySchedule();
};

void TestAmortization::monthlyPayment_data()
{
    addSampleLoans();
}

void TestAmortization::monthlyPayment()
{
    QFETCH(double, principal);
    QFETCH(double, ratePercent);
    QFETCH(int, months);
    QFETCH(Amount, expectedPayment);

    QCOMPARE(loancalc::monthlyPayment(makeTerms(principal, ratePercent, months)),
             expectedPayment);
}

void TestAmortization::scheduleRepaysPrincipalExactly_data()
{
    addSampleLoans();
}

void TestAmortization::scheduleRepaysPrincipalExactly()
{
    QFETCH(double, principal);
    QFETCH(double, ratePercent);
    QFETCH(int, months);

    const LoanTerms terms = makeTerms(principal, ratePercent, months);
    const std::vector<Installment> schedule = loancalc::buildSchedule(terms);

    QCOMPARE(schedule.size(), static_cast<std::size_t>(months));

    Amount principalRepaid = 0;
    for (const Installment &row : schedule) {
        QCOMPARE(row.payment, row.interest + row.principal);
        principalRepaid += row.principal;
    }
    QCOMPARE(principalRepaid, terms.principal);
    QCOMPARE(schedule.back().closingBalance, Amount{0});
}

void TestAmortization::zeroRateLoan()
{
    // 1000.00 over 3 months, interest-free: 333.34 + 333.34 + 333.32
    const LoanTerms terms = makeTerms(1000.00, 0.0, 3);

    QCOMPARE(loancalc::monthlyPayment(terms), Amount{33334});

    const std::vector<Installment> schedule = loancalc::buildSchedule(terms);
    QCOMPARE(schedule.size(), std::size_t{3});
    QCOMPARE(schedule[0].payment, Amount{33334});
    QCOMPARE(schedule[1].payment, Amount{33334});
    QCOMPARE(schedule[2].payment, Amount{33332});
    QCOMPARE(schedule[2].closingBalance, Amount{0});
}

void TestAmortization::dueDatesKeepTheDayOfMonth()
{
    // 2028 is a leap year, so February has 29 days.
    const auto schedule = loancalc::buildSchedule(makeTerms(1000.00, 12.0, 4, QDate(2028, 1, 31)));

    QCOMPARE(schedule.size(), std::size_t{4});
    QCOMPARE(schedule[0].dueDate, QDate(2028, 1, 31));
    QCOMPARE(schedule[1].dueDate, QDate(2028, 2, 29));
    QCOMPARE(schedule[2].dueDate, QDate(2028, 3, 31));
    QCOMPARE(schedule[3].dueDate, QDate(2028, 4, 30));
}

void TestAmortization::invalidTermsGiveEmptySchedule()
{
    QVERIFY(loancalc::buildSchedule(makeTerms(0.0, 8.5, 12)).empty());
    QVERIFY(loancalc::buildSchedule(makeTerms(1000.00, 8.5, 0)).empty());
    QVERIFY(loancalc::buildSchedule(makeTerms(1000.00, -1.0, 12)).empty());
    QCOMPARE(loancalc::monthlyPayment(makeTerms(1000.00, 8.5, 0)), Amount{0});
}

QTEST_APPLESS_MAIN(TestAmortization)
#include "tst_amortization.moc"