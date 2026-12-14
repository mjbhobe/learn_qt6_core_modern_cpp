#include "amortization.h"
#include "cliargs.h"
#include "schedulereport.h"

#include <QCoreApplication>
#include <QStringList>

#include <cstdio>
#include <cstdlib>
#include <print>

namespace {

  // Which build is this? Handy when someone sends you a bug report.
  const char *buildDescription()
  {
#if defined(NDEBUG) && defined(QT_NO_DEBUG)
    return "NDEBUG and QT_NO_DEBUG defined: assert() and Q_ASSERT are off";
#elif defined(NDEBUG)
    return "NDEBUG defined, QT_NO_DEBUG not defined";
#elif defined(QT_NO_DEBUG)
    return "QT_NO_DEBUG defined, NDEBUG not defined";
#else
    return "neither NDEBUG nor QT_NO_DEBUG defined: assert() and Q_ASSERT are "
           "on";
#endif
  }

} // namespace

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);
  QCoreApplication::setApplicationName("LoanCalc2");
  QCoreApplication::setApplicationVersion(LOANCALC_VERSION);

  const QStringList args = QCoreApplication::arguments();

  if (args.contains(QStringLiteral("--help"))) {
    std::println("{}", loancalc::usageText());
    return EXIT_SUCCESS;
  }
  if (args.contains(QStringLiteral("--version"))) {
    std::println("LoanCalc {}\n{}", LOANCALC_VERSION, buildDescription());
    return EXIT_SUCCESS;
  }

  const loancalc::ParsedArguments parsed = loancalc::parseArguments(args);
  if (!parsed.terms) {
    std::println(stderr, "loancalc: {}", parsed.error);
    std::println(stderr, "{}", loancalc::usageText());
    return EXIT_FAILURE;
  }

  const auto schedule = loancalc::buildSchedule(*parsed.terms);
  loancalc::printSchedule(*parsed.terms, schedule);
  return EXIT_SUCCESS;
}
