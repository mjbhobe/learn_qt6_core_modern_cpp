#include "money.h"

#include <cmath>
#include <format>

namespace loancalc {

  Amount toMinorUnits(double majorUnits)
  {
    // 0.29 * 100 is 28.999999999999996 in binary floating point.
    // Truncating would give 28, so we round to the nearest whole unit.
    return static_cast<Amount>(std::llround(majorUnits * 100.0));
  }

  std::string formatAmount(Amount minorUnits)
  {
    const bool negative   = minorUnits < 0;
    const Amount absolute = negative ? -minorUnits : minorUnits;
    return std::format(
        "{}{}.{:02}", negative ? "-" : "", absolute / 100, absolute % 100);
  }

} // namespace loancalc
