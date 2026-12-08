#include "amortization.h"
#include <QtGlobal>

#include <cmath>

namespace loancalc {

  namespace {

    double monthlyRate(const LoanTerms &terms)
    {
      return terms.annualRatePercent / 100.0 / 12.0;
    }

    bool termsAreUsable(const LoanTerms &terms)
    {
      return terms.principal > 0 && terms.months > 0 &&
          terms.annualRatePercent >= 0.0;
    }

  } // namespace

  /*
    Amount monthlyPayment(const LoanTerms &terms)
    {
      if (!termsAreUsable(terms)) {
        return 0;
      }

      // Standard annuity formula: P * r * (1 + r)^n / ((1 + r)^n - 1)
      const double rate   = monthlyRate(terms);
      const double growth = std::pow(1.0 + rate, terms.months);
      const double payment =
          static_cast<double>(terms.principal) * rate * growth / (growth - 1.0);
      return static_cast<Amount>(std::llround(payment));
    }
  */
  Amount monthlyPayment(const LoanTerms &terms)
  {
    if (!termsAreUsable(terms)) {
      return 0;
    }

    const double rate = monthlyRate(terms);
    if (rate == 0.0) {
      // Interest-free: split the principal evenly, rounding up so the
      // payments cover the whole loan. The last one absorbs the excess.
      return (terms.principal + terms.months - 1) / terms.months;
    }

    // Standard annuity formula: P * r * (1 + r)^n / ((1 + r)^n - 1)
    const double growth = std::pow(1.0 + rate, terms.months);
    const double payment =
        static_cast<double>(terms.principal) * rate * growth / (growth - 1.0);
    return static_cast<Amount>(std::llround(payment));
  }

  std::vector<Installment> buildSchedule(const LoanTerms &terms)
  {
    std::vector<Installment> schedule;
    if (!termsAreUsable(terms)) {
      return schedule;
    }

    const double rate    = monthlyRate(terms);
    const Amount payment = monthlyPayment(terms);
    Amount balance       = terms.principal;

    schedule.reserve(static_cast<std::size_t>(terms.months));
    for (int n = 1; n <= terms.months; ++n) {
      Installment row;
      row.number = n;
      // Always count from the first date, so a loan starting on the 31st
      // goes Jan 31, Feb 28, Mar 31 instead of drifting to the 28th.
      row.dueDate  = terms.firstDueDate.addMonths(n - 1);
      row.interest = static_cast<Amount>(
          std::llround(static_cast<double>(balance) * rate));
      row.principal = payment - row.interest;

      // The payment was rounded, so the last row never lands exactly on
      // zero. Let the final installment clear whatever is left.
      if (n == terms.months || row.principal > balance) {
        row.principal = balance;
      }

      row.payment   = row.interest + row.principal;
      balance -= row.principal;
      row.closingBalance = balance;
      schedule.push_back(row);
    }
    Q_ASSERT(balance == 0);
    return schedule;
  }

} // namespace loancalc
