#pragma once

#include <string>
#include <vector>

namespace envcheck {

  // One line of the report, e.g. { "Compiler", "clang 23.1.5" }
  struct ReportLine {
      std::string label;
      std::string value;
  };

  // Gathers facts about the compiler, standard library, Qt and OS.
  std::vector<ReportLine> collectEnvironment();

  // Prints the lines as an aligned two-column table.
  void printReport(const std::vector<ReportLine> &lines);

} // namespace envcheck
