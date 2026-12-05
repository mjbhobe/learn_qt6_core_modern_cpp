#include "envreport.h"

#include <QCoreApplication>

#include <print>

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);
  QCoreApplication::setApplicationName("EnvCheck");
  QCoreApplication::setApplicationVersion("1.0.0");

  const auto lines = envcheck::collectEnvironment();
  envcheck::printReport(lines);

  std::println("\nAll good. Your toolchain is ready for the series.");
  return 0;
}
