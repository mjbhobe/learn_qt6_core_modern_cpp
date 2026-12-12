#pragma once

#include "amortization.h"

#include <QStringList>

#include <optional>
#include <string>

namespace loancalc {

  // The outcome of reading the command line: valid terms, or a reason why not.
  struct ParsedArguments {
      std::optional<LoanTerms> terms;
      std::string error;
  };

  // Reads: <principal> <annual-rate-%> <months> [first-due-date]
  // args is QCoreApplication::arguments(), so args[0] is the program itself.
  ParsedArguments parseArguments(const QStringList &args);

  // Usage text for --help and for error messages.
  std::string usageText();

} // namespace loancalc
