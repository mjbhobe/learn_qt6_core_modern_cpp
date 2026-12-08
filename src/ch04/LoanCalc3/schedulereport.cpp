#include "schedulereport.h"

#include <QString>

#include <print>
#include <string>

namespace loancalc {

  namespace {

    constexpr int ruleWidth = 73;

    std::string isoDate(const QDate &date)
    {
      return date.toString(Qt::ISODate).toStdString();
    }

  } // namespace

  void printSchedule(
      const LoanTerms &terms, const std::vector<Installment> &schedule)
  {
    std::println("Loan amount : {}", formatAmount(terms.principal));
    std::println("Annual rate : {}%", terms.annualRatePercent);
    std::println("Term        : {} months, first payment due {}", terms.months,
        isoDate(terms.firstDueDate));
    std::println("Monthly EMI : {}", formatAmount(monthlyPayment(terms)));
    std::println("");

    std::println("{:>3}  {:<10}  {:>12}  {:>12}  {:>12}  {:>14}", "#",
        "Due date", "Payment", "Interest", "Principal", "Balance");
    std::println("{}", std::string(ruleWidth, '-'));

    Amount totalPaid     = 0;
    Amount totalInterest = 0;
    for (const Installment &row: schedule) {
      std::println("{:>3}  {:<10}  {:>12}  {:>12}  {:>12}  {:>14}", row.number,
          isoDate(row.dueDate), formatAmount(row.payment),
          formatAmount(row.interest), formatAmount(row.principal),
          formatAmount(row.closingBalance));
      totalPaid += row.payment;
      totalInterest += row.interest;
    }

    std::println("{}", std::string(ruleWidth, '-'));
    std::println("Total paid {}, of which interest {}", formatAmount(totalPaid),
        formatAmount(totalInterest));
  }

} // namespace loancalc
