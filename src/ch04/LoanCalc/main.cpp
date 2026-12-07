#include "amortization.h"
#include "schedulereport.h"

#include <QCoreApplication>
#include <QDate>

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);
  QCoreApplication::setApplicationName("LoanCalc");
  QCoreApplication::setApplicationVersion(LOANCALC_VERSION);

  // Hard-coded for now. Lesson 5 reads these from the command line.
  const loancalc::LoanTerms terms{
      .principal         = loancalc::toMinorUnits(500000.00),
      .annualRatePercent = 8.5,
      .months            = 24,
      .firstDueDate      = QDate(2027, 1, 31),
  };

  const auto schedule = loancalc::buildSchedule(terms);
  loancalc::printSchedule(terms, schedule);
  return 0;
}
