#pragma once

#include <cstdint>
#include <string>

namespace loancalc {

  // Money is held as a whole number of minor units (cents, paise, pence),
  // so adding up a schedule never picks up floating-point dust.
  using Amount = std::int64_t;

  // Rounds an amount in major units (e.g. 1234.56) to minor units (123456).
  Amount toMinorUnits(double majorUnits);

  // Formats minor units as plain text, e.g. 123456 -> "1234.56", -5 -> "-0.05".
  std::string formatAmount(Amount minorUnits);

} // namespace loancalc
