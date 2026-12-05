#include "envreport.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QSysInfo>

#include <algorithm>
#include <format>
#include <print>
#include <version>

namespace envcheck {

  namespace {

    // Compiler identity comes from predefined macros. Apple clang also
    // defines __clang__, so we test for it first.
    std::string compilerName()
    {
#if defined(__apple_build_version__)
      return std::format("Apple clang {}.{}.{}", __clang_major__,
          __clang_minor__, __clang_patchlevel__);
#elif defined(__clang__)
      return std::format("clang {}.{}.{}", __clang_major__, __clang_minor__,
          __clang_patchlevel__);
#elif defined(__GNUC__)
      return std::format(
          "GCC {}.{} (not clang, check your kit)", __GNUC__, __GNUC_MINOR__);
#else
      return "unknown compiler";
#endif
    }

    // <version> defines one of these macros, depending on which
    // standard library we're compiled against.
    std::string standardLibraryName()
    {
#if defined(_LIBCPP_VERSION)
      return std::format("libc++ (version code {})", _LIBCPP_VERSION);
#elif defined(__GLIBCXX__)
      return std::format("libstdc++ from GCC {}", _GLIBCXX_RELEASE);
#else
      return "unknown standard library";
#endif
    }

    // CMake defines NDEBUG for Release-style builds.
    std::string buildType()
    {
#if defined(NDEBUG)
      return "Release (NDEBUG defined)";
#else
      return "Debug";
#endif
    }

  } // namespace

  std::vector<ReportLine> collectEnvironment()
  {
    std::vector<ReportLine> lines;

    lines.push_back({"Application",
        std::format("{} {}", QCoreApplication::applicationName().toStdString(),
            QCoreApplication::applicationVersion().toStdString())});
    lines.push_back({"Compiler", compilerName()});
    lines.push_back(
        {"C++ standard (__cplusplus)", std::format("{}", __cplusplus)});
    lines.push_back({"Standard library", standardLibraryName()});
    lines.push_back({"Build type", buildType()});

    // Compile-time vs run-time Qt version. These should match. If they
    // don't, the app found a different Qt at run time than it was built with.
    lines.push_back({"Qt (compiled against)", QT_VERSION_STR});
    lines.push_back({"Qt (running with)", qVersion()});
    lines.push_back({"Qt library build", QLibraryInfo::build()});

    lines.push_back(
        {"Operating system", QSysInfo::prettyProductName().toStdString()});
    lines.push_back(
        {"CPU architecture", QSysInfo::currentCpuArchitecture().toStdString()});

    // If these symbols come out garbled, your console isn't using UTF-8.
    lines.push_back({"Unicode check", "₹ 1,23,456.78 | € 99,99 | Grüße"});

    return lines;
  }

  void printReport(const std::vector<ReportLine> &lines)
  {
    // Find the widest label so the values line up.
    std::size_t width = 0;
    for (const ReportLine &line: lines) {
      width = std::max(width, line.label.size());
    }

    std::println("EnvCheck report");
    std::println("{}", std::string(width + 40, '-'));
    for (const ReportLine &line: lines) {
      std::println("{:<{}} : {}", line.label, width, line.value);
    }
  }

} // namespace envcheck
