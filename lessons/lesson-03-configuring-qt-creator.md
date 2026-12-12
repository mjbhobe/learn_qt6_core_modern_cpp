# Qt 6 Core and Modern C++, Lesson 3: Configuring Qt Creator (and Proving It All Works)

*Part 1: Environment and Tooling · Lesson 3 of 44*

In Lesson 2 we installed everything and checked it from a terminal. Now we hand it all to Qt Creator.

By the end of this lesson you'll have:

- A **clang C++23 kit** set up in Qt Creator on your OS.
- A small Qt console app called **EnvCheck** that reports your compiler, standard library, Qt version and OS.
- That app built, run, and stepped through in the debugger.

Yes, `EnvCheck` is a toy program. It's the last one, I promise. From Lesson 4 we start writing code that matters.

---

## First, what's a kit?

You'll see the word **kit** everywhere in Qt Creator, so let's pin it down.

A kit is a named bundle of everything needed to build and run a project for one target:

- a **Qt version** (which Qt prefix to build against),
- a **C and C++ compiler**,
- a **debugger**,
- a **CMake tool** (which `cmake` binary to run),
- a **CMake generator** (we use Ninja).

When you open a project, you pick one or more kits for it. Switch kits and you switch the whole toolchain in one click. That's handy later if you want to try your code with GCC or a different Qt version.

One thing a kit does *not* hold: the C++ standard. We set C++23 in each project's `CMakeLists.txt`, so the setting travels with the code rather than living in your IDE.

---

## Opening Qt Creator and finding the kit settings

Start Qt Creator:

- **Manjaro, Debian, Ubuntu, Fedora**: from your application menu (search "Qt Creator"), or run `~/Qt/Tools/QtCreator/bin/qtcreator`.
- **Windows 11**: from the Start menu, "Qt Creator 21.x".
- **macOS**: open `~/Qt/Qt Creator.app`. Drag it to the Dock if you like.

On first launch Qt Creator may offer a short tour or ask about its AI assistant features. Skip both for now; nothing in this series depends on them.

Now open the kit settings:

- **Linux and Windows**: **Edit > Preferences > Kits**
- **macOS**: **Qt Creator > Settings > Kits** (or press **Cmd+,** and choose **Kits**)

You'll see four tabs along the top: **Kits**, **Qt Versions**, **Compilers** and **Debuggers** and you'll see a **CMake** option in the list on the left (which I have highlighted with a red rectangle). We'll walk through them right to left, because a kit is just a selection from the other four.

![Qt Creator: Preferences > Kits on Manjaro](images/qt-creator-select-kits.png)

---

## Tab by tab: what Qt Creator found

Qt Creator auto-detects most things on startup - that's why we installed the compilers before we ran the Qt installer 💡. Our job is to check what it found and fix anything that's off.

### CMake option

Click on the "CMake" option in the list and you should see an auto-detected entry for the CMake that Qt's installer put in `~/Qt/Tools/CMake` (or `C:\Qt\Tools\CMake_64`). It's usually labeled with "(Qt)" or the Qt path.

On Linux you might also see your distro's `/usr/bin/cmake`. Either works, but pick the Qt one and click **Make Default**, if enabled. Same CMake on every OS means fewer surprises.

![CMake Options](images/qt-creator-cmake-config.png)

### Kits -> Debuggers tab

Check that the debugger you need is listed and has no red error icon:

- **Linux**: **GDB** at `/usr/bin/gdb`. GDB is the most mature debugger inside Qt Creator on Linux, and it works fine with clang-built code.
- **Windows**: **LLDB** from the llvm-mingw toolchain, at `C:\Qt\Tools\llvm-mingw2217_64\bin\lldb.exe`.
- **macOS**: **LLDB** from Xcode (Qt Creator finds it through `xcrun`).

If it's missing, click **Add**, give it a name, and browse to the path above.

![Qt Creator GDB Config](images/qt-creator-gdb-config.png)

### Kits -> Compilers tab

- **Linux**: look for **Clang (C, ...)** and **Clang (C++, ...)** pointing at `/usr/bin/clang` and `/usr/bin/clang++`. You'll also see GCC entries. That's normal; leave them.
- **Windows**: look for entries pointing into `C:\Qt\Tools\llvm-mingw2217_64\bin` with `clang.exe` and `clang++.exe`. These may be grouped under the Qt-installed tools rather than plain auto-detected.
- **macOS**: look for **Apple Clang (arm64)** on Apple Silicon or **Apple Clang (x86_64)** on Intel Macs.

Clang not listed on Linux? Click **Re-detect**. Still nothing? Click **Add > Clang > C++**, set the path to `/usr/bin/clang++`, then repeat with **Add > Clang > C** and `/usr/bin/clang`.

![Qt Creator Clang config](images/qt-creator-compiler-config.png)

### Qt Versions tab

You should see **Qt 6.12.1** pointing to your Qt prefix from Lesson 2:

- Linux: `~/Qt/6.12.1/gcc_64/bin/qmake` (or `qtpaths`)
- Windows: `C:\Qt\6.12.1\llvm-mingw_64\bin\qmake.exe`
- macOS: `~/Qt/6.12.1/macos/bin/qmake`

Don't worry about seeing `qmake` here. We aren't using qmake to build anything; Qt Creator just uses it (or `qtpaths`) to ask the Qt install about itself.

If Qt 6.12.1 is missing, click **Add** and browse to `qmake` (or `qtpaths`) in your Qt prefix's `bin` folder.

![Qt Creator with Qt Versions](images/qt-creator-qt-version.png)

---

## Building our clang C++23 kit

Now the main event. The steps differ a little per OS, because on Windows and macOS the auto-detected kit is already clang, while on Linux it's GCC.

### Manjaro, Debian, Ubuntu, Fedora

On Linux, Qt Creator builds an auto-detected kit called something like **Desktop Qt 6.12.1** that uses **GCC**. That's because Qt's Linux binaries were built with GCC. We'll make a clang copy of it.

1. Go to the **Kits** tab and select **Desktop Qt 6.12.1** under Auto-detected.
2. Click **Clone**. A copy appears under **Manual**.
3. Select the copy and set these fields:
   - **Name**: `Qt 6.12.1 Clang`
   - **Compiler > C**: the **Clang (C, ...)** entry at `/usr/bin/clang`
   - **Compiler > C++**: the **Clang (C++, ...)** entry at `/usr/bin/clang++`
   - **Debugger**: **System GDB at /usr/bin/gdb**
   - **Qt version**: **Qt 6.12.1**
   - **CMake Tool**: the Qt-installed CMake
   - **CMake generator**: click **Change...** and pick **Ninja**
4. Click **Make Default**.
5. Click **Apply**.

![Qt Creator - Cloned Kit Clang](images/qt-creator-cloned-kit-clang.png)

There's a field called **CMake Configuration** further down. Leave it alone; Qt Creator fills it from the fields above.

### Windows 11

The auto-detected kit should be called something like **Desktop Qt 6.12.1 llvm-mingw 64-bit**. It's already clang, so we're just checking it.

1. Select it on the **Kits** tab.
2. Confirm these fields:
   - **Compiler > C** and **C++**: the clang entries in `C:\Qt\Tools\llvm-mingw2217_64\bin`
   - **Debugger**: the LLDB from the same folder
   - **Qt version**: **Qt 6.12.1 llvm-mingw 64-bit**
   - **CMake Tool**: the Qt-installed CMake
   - **CMake generator**: **Ninja**
3. Fix anything that's off. If the debugger field says **None**, pick the LLDB entry from the Debuggers tab.
4. Click **Make Default**, then **Apply**.

If you also see a **MinGW** kit (GCC) or an **MSVC** kit, ignore them. Better still, remove MinGW and MSVC with the Maintenance Tool so you don't pick one by accident.

> [!Note]
> **TODO:** Add screenshot of Kits tab on Windows 11, the llvm-mingw kit selected with all fields visible

### macOS

The auto-detected kit is usually called **Qt 6.12.1 for macOS**, and it already uses Apple Clang and LLDB.

1. Select it on the **Kits** tab.
2. Confirm:
   - **Compiler > C** and **C++**: **Apple Clang** for your Mac's architecture (arm64 on Apple Silicon, x86_64 on Intel)
   - **Debugger**: **LLDB**
   - **Qt version**: **Qt 6.12.1 for macOS**
   - **CMake Tool**: the Qt-installed CMake
   - **CMake generator**: **Ninja**
3. Click **Make Default**, then **Apply**.

### A healthy kit has no warning icons

Look at the kit's entry in the list. A yellow triangle means "works but something looks odd", and a red icon means "won't work". Hover over it and Qt Creator tells you why. Fix every red one before moving on. Yellow ones about missing Android or iOS bits don't matter to us.

---

## The smoke test: EnvCheck

Time to prove the kit works end to end: CMake configure, compile, link, run and debug.

### 1. Create the project

1. **File > New Project...**
2. Choose **Application (Qt) > Qt Console Application**, then click the **Choose...** button
![Qt Creator New Project](images/qt-creator-new-project-console.png)
3. **Name**: `EnvCheck`. **Create in**: choose a folder where to create this project (click "Browse" button to choose folder). Click **Next**.
![Qt Creator New Project Location](images/qt-creator-new-project-location.png)
4. **Build system**: **CMake**. Click **Next**.
![Qt Creator Build System - CMake](images/qt-creator-build-system-cmake.png)
5. **Translation File**: leave it as **<none>**. Click **Next**.
6. **Kit Selection**: tick only your clang kit from above. 
![Qt Creator Project Kit Selection](images/qt-creator-project-kit-selection.png)
7. Click **Next**, then **Finish**.

> [!Note]
> All the projects created in this series go into sub-folders of the `src` folder, and within a chapter sub-folder under `src`. I will refer to this `src` folder as `${SRC_ROOT}` in all future lessons. Projects in `lesson-XX...` are in folder `${SRC_ROOT}/lesson-XX`.
>
> Find this project in `${SRC_ROOT}/ch03/EnvCheck` folder.

Qt Creator generates a `CMakeLists.txt` and a `main.cpp`, then runs CMake straight away. Watch the **General Messages** pane at the bottom; it should end with something like "Build files have been written to...".

![Qt Creator : Project Files Created](images/qt-creator-project-files-created.png)

### 2. Replace the generated files

The wizard's files are fine, but I want every project in this series to start from the same, cleaner template. Lesson 4 explains every line, so for now just type them in.

Replace **`CMakeLists.txt`** with:

```cmake
cmake_minimum_required(VERSION 3.21)

project(EnvCheck VERSION 1.0.0 LANGUAGES CXX)

# C++23, with no compiler-specific extensions
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
qt_standard_project_setup()

qt_add_executable(EnvCheck
    main.cpp
    envreport.h
    envreport.cpp
)

target_link_libraries(EnvCheck PRIVATE Qt6::Core)
```

We're keeping `main()` small and putting the real work in its own pair of files. That's a habit we'll keep for the whole series.

Add the two new files with **File > New File... > C/C++ > C++ Class**, or the quicker way: **C/C++ > C++ Header File** and **C++ Source File**. Name them `envreport.h` and `envreport.cpp`, and put them in the project folder next to `main.cpp`. If Qt Creator offers to add them to the project, you can say no; we already listed them in `CMakeLists.txt`.

**`envreport.h`**:

```cpp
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
```

**`envreport.cpp`**:

```cpp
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
    return std::format("Apple clang {}.{}.{}",
                       __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__clang__)
    return std::format("clang {}.{}.{}",
                       __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__GNUC__)
    return std::format("GCC {}.{} (not clang, check your kit)",
                       __GNUC__, __GNUC_MINOR__);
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
                     std::format("{} {}",
                                 QCoreApplication::applicationName().toStdString(),
                                 QCoreApplication::applicationVersion().toStdString())});
    lines.push_back({"Compiler", compilerName()});
    lines.push_back({"C++ standard (__cplusplus)", std::format("{}", __cplusplus)});
    lines.push_back({"Standard library", standardLibraryName()});
    lines.push_back({"Build type", buildType()});

    // Compile-time vs run-time Qt version. These should match. If they
    // don't, the app found a different Qt at run time than it was built with.
    lines.push_back({"Qt (compiled against)", QT_VERSION_STR});
    lines.push_back({"Qt (running with)", qVersion()});
    lines.push_back({"Qt library build", QLibraryInfo::build()});

    lines.push_back({"Operating system", QSysInfo::prettyProductName().toStdString()});
    lines.push_back({"CPU architecture", QSysInfo::currentCpuArchitecture().toStdString()});

    // If these symbols come out garbled, your console isn't using UTF-8.
    lines.push_back({"Unicode check", "₹ 1,23,456.78 | € 99,99 | Grüße"});

    return lines;
}

void printReport(const std::vector<ReportLine> &lines)
{
    // Find the widest label so the values line up.
    std::size_t width = 0;
    for (const ReportLine &line : lines) {
        width = std::max(width, line.label.size());
    }

    std::println("EnvCheck report");
    std::println("{}", std::string(width + 40, '-'));
    for (const ReportLine &line : lines) {
        std::println("{:<{}} : {}", line.label, width, line.value);
    }
}

} // namespace envcheck
```

Finally, replace **`main.cpp`**:

```cpp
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
```

A few things worth noticing, even before we cover them properly:

- `QCoreApplication` is the heart of every non-GUI Qt program. We create it but never call `app.exec()`, because this program has nothing to wait for. Lesson 9 is all about why `exec()` matters.
- `QString` values need `.toStdString()` before `std::format` will take them. Lesson 11 digs into `QString` vs `std::string`.
- `"{:<{}}"` is a `std::format` spec meaning "left-align, padded to a width given by the next argument". Handy for tables.

### 3. Build and run

Save everything (**Ctrl+S**, or **Cmd+S** on macOS).

Because we changed `CMakeLists.txt`, Qt Creator re-runs CMake on save. If it doesn't, use **Build > Run CMake**.

Now build and run:

- **Linux and Windows**: **Ctrl+R** (Run builds first if needed)
- **macOS**: **Cmd+R**

Or click the green **Run** arrow at the bottom left.

The output appears in the **Application Output** pane. On my Manjaro machine it looks like the example below. Your values will differ; this sample is illustrative, not something to match exactly.

```text
EnvCheck report
------------------------------------------------------------------
Application                : EnvCheck 1.0.0
Compiler                   : clang 23.1.5
C++ standard (__cplusplus) : 202302
Standard library           : libstdc++ from GCC 16
Build type                 : Debug
Qt (compiled against)      : 6.12.1
Qt (running with)          : 6.12.1
Qt library build           : Qt 6.12.1 (x86_64-little_endian-lp64 shared (dynamic) release build; by GCC ...)
Operating system           : Manjaro Linux
CPU architecture           : x86_64
Unicode check              : ₹ 1,23,456.78 | € 99,99 | Grüße

All good. Your toolchain is ready for the series.
```
![Qt Creator Project Run - Output](images/qt-creator-project-run.png)

Check these lines carefully:

- **Compiler** says clang (or Apple clang). If it says GCC, the project isn't using your clang kit.
- **C++ standard** is `202302`. Anything lower means C++23 isn't switched on.
- **Standard library** says libstdc++ on Linux, libc++ on Windows and macOS.
- **Qt library build** says "by GCC" on Linux. That's expected; Qt itself was built with GCC, and our clang code links to it just fine.
- **Unicode check** shows the rupee sign, the euro sign and the umlaut correctly.

> **Windows heads-up:** if the Unicode line looks garbled in Application Output, the code is fine; the problem is how the output is being decoded. Try **Projects > Run > Run in terminal**, which runs the app in a real console window, where libc++'s `std::print` writes Unicode through the Windows console API. We'll handle console encoding properly in Lesson 14.

### 4. Try a Release build

At the bottom left, above the Run arrow, there's a little monitor icon. Click it and switch the build configuration from **Debug** to **Release**, then run again.

The **Build type** line should now say Release. Qt Creator keeps each configuration in its own build folder, so switching back and forth is cheap. Lesson 5 covers build configurations in detail. Switch back to **Debug** before the next step.

### 5. Debug it

Last check: the debugger.

1. Open `envreport.cpp` and find the `for` loop in `printReport` that calls `std::println`.
2. Click in the margin just left of the line number of the `std::println` line inside the loop. A red dot appears. That's a **breakpoint**: the program will pause there.
3. Start debugging:
   - **Linux and Windows**: **F5**
   - **macOS**: **Cmd+Y**
4. The program stops at your breakpoint and Qt Creator switches to **Debug** mode.

![Qt Creator Debugger Run](images/qt-creator-project-debugger.png)

Now poke around:

- In the **Locals** view (top right), expand `lines`. You should see the vector's elements with readable `label` and `value` strings, not raw memory. Qt Creator's debugging helpers format standard and Qt types for you.
- Expand `line` to see the current element.
- **Step over** one line: **F10** on Linux and Windows, **Cmd+Shift+O** on macOS. Watch a new row appear in Application Output.
- **Continue** to the next hit of the breakpoint: **F5**, or **Cmd+Y** on macOS.
- Stop debugging with the red square button, or **Shift+F5** on Linux and Windows.

On macOS, the very first debug session may pop up a **Developer Tools Access** dialog asking for your password. That's macOS asking permission for LLDB to attach to a process. Allow it.

Remove the breakpoint by clicking the red dot again.

If you got this far with readable values in **Locals**, congratulations. Your environment is fully working: compiler, Qt, CMake, Ninja and debugger.

---

## Troubleshooting

**CMake fails with "Could not find a package configuration file provided by Qt6".**
The kit has no Qt version set, or CMake ran before you fixed the kit. Check the kit's **Qt version** field, then **Build > Clear CMake Configuration** followed by **Build > Run CMake**.

**The report says GCC even though the kit is clang.**
CMake caches the compiler from its first run and never changes it afterwards. Use **Build > Clear CMake Configuration**, then **Build > Run CMake**.

**`'print' file not found` on Linux.**
Your GCC is older than 14. See the Lesson 2 troubleshooting section.

**The kit shows a red icon next to the debugger.**
Hover over it for the reason. Usually the path is wrong. Go to the **Debuggers** tab, fix or re-add the entry, then select it in the kit again.

**Locals shows raw memory instead of nice values.**
Make sure you're running a **Debug** build. In Release builds, the optimizer removes or merges many variables.

**Run does nothing on Windows and the output is empty.**
Check the **Compile Output** pane (Alt+4) for build errors, and make sure the selected kit at the bottom left is the llvm-mingw one.

---

## What's next

Your toolchain is set, and you've built, run and debugged a Qt program. In **Lesson 4**, we start a fresh project and go through `CMakeLists.txt` line by line: what `find_package` really does, why `qt_add_executable` instead of plain `add_executable`, and the pattern we'll use every time a lesson needs a new Qt module.

See you there.
