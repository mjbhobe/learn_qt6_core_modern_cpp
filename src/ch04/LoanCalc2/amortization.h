#pragma once

#include "money.h"

#include <QDate>

#include <vector>

namespace loancalc {

  // What the borrower signed up for.
  struct LoanTerms {
      Amount principal         = 0;   // in minor units
      double annualRatePercent = 0.0; // 8.5 means 8.5% a year
      int months               = 0;   // number of monthly payments
      QDate firstDueDate;             // date of the first payment
  };

  // One row of the repayment schedule. All amounts in minor units.
  struct Installment {
      int number = 0;
      QDate dueDate;
      Amount payment        = 0;
      Amount interest       = 0;
      Amount principal      = 0;
      Amount closingBalance = 0;
  };

  // The fixed monthly payment (EMI) for these terms, rounded to minor units.
  Amount monthlyPayment(const LoanTerms &terms);

  // The full month-by-month schedule. Empty if the terms make no sense.
  std::vector<Installment> buildSchedule(const LoanTerms &terms);

} // namespace loancalc
