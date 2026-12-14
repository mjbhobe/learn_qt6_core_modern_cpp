#pragma once

#include "amortization.h"

#include <vector>

namespace loancalc {

  // Prints the loan summary and the full schedule to standard output.
  void printSchedule(
      const LoanTerms &terms, const std::vector<Installment> &schedule);

} // namespace loancalc
