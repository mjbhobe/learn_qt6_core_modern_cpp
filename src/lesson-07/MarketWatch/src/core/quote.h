#pragma once

#include <QDateTime>
#include <QString>

#include <cstdint>

namespace marketwatch {

  // Prices are whole numbers of the smallest unit: paise for rupee prices,
  // hundredths of a point for index levels. Same reasoning as LoanCalc's
  // Amount: no binary rounding surprises when we compare prices.
  using Price = std::int64_t;

  // Builds a Price from rupees and paise, e.g. price(1252, 40) for 1252.40.
  constexpr Price price(std::int64_t units, std::int64_t hundredths)
  {
    return units * 100 + hundredths;
  }

  // One price update for one instrument. A plain value type: copy it,
  // compare it, store it in containers. Not a QObject, on purpose.
  struct Quote {
      QString symbol;          // "INFY", "NIFTY 50"
      Price last = 0;          // last traded price
      std::int64_t volume = 0; // shares traded in this update (0 for indices)
      QDateTime timestamp;     // exchange time of the update
  };

} // namespace marketwatch
