#include "cliargs.h"

#include <QDate>

#include <cmath>
#include <format>
#include <utility>

namespace loancalc {

  namespace {

    // Sanity limits. Anything outside these is almost certainly a typo.
    // NOTE: since C++14, you can use ' as the thousands separator for long
    // numbers!
    constexpr double maxPrincipal = 1'000'000'000'000.0;
    constexpr double maxAnnualRatePercent = 100.0;
    constexpr int maxMonths = 600; // 50 years

    ParsedArguments failure(std::string message)
    {
      return ParsedArguments{std::nullopt, std::move(message)};
    }

  } // namespace

  std::string usageText()
  {
    return "Usage:   loancalc <principal> <annual-rate-%> <months> "
           "[first-due-date]\n"
           "Example: loancalc 500000 8.5 24 2027-01-31";
  }

  ParsedArguments parseArguments(const QStringList &args)
  {
    // args[0] is the program path, so we expect 4 or 5 entries in total.
    if (args.size() < 4 || args.size() > 5) {
      return failure(
          std::format("expected 3 or 4 arguments, got {}", args.size() - 1));
    }

    // toDouble() and toInt() always use the C locale, which expects all floats
    // to use US/UK convention, like 8.5 even if you are using some other
    // locale.
    bool ok = false;
    const double principal = args.at(1).toDouble(&ok);
    if (!ok || !std::isfinite(principal) || principal <= 0.0 ||
        principal > maxPrincipal) {
      return failure(
          std::format("principal must be a positive amount, got '{}'",
              args.at(1).toStdString()));
    }

    const double rate = args.at(2).toDouble(&ok);
    if (!ok || !std::isfinite(rate) || rate < 0.0 ||
        rate > maxAnnualRatePercent) {
      return failure(
          std::format("annual rate must be between 0 and {}, got '{}'",
              maxAnnualRatePercent, args.at(2).toStdString()));
    }

    const int months = args.at(3).toInt(&ok);
    if (!ok || months < 1 || months > maxMonths) {
      return failure(std::format("months must be between 1 and {}, got '{}'",
          maxMonths, args.at(3).toStdString()));
    }

    // Without a date, the first payment falls due a month from today.
    QDate firstDueDate = QDate::currentDate().addMonths(1);
    if (args.size() == 5) {
      firstDueDate = QDate::fromString(args.at(4), Qt::ISODate);
      if (!firstDueDate.isValid()) {
        return failure(
            std::format("first due date must look like 2027-01-31, got '{}'",
                args.at(4).toStdString()));
      }
    }

    const LoanTerms terms{
        .principal = toMinorUnits(principal),
        .annualRatePercent = rate,
        .months = months,
        .firstDueDate = firstDueDate,
    };
    return ParsedArguments{terms, {}};
  }

} // namespace loancalc
