# Qt 6 Core and Modern C++, Lesson 4: Your First CMake Project, Line by Line

*Part 1: Environment and Tooling · Lesson 4 of 44*

In Lesson 3 I handed you a `CMakeLists.txt` and said "just type it in" with absolutely no explanation. Time to explain the details now.

In this lesson we start a fresh project and go through its build file one line at a time. By the end you'll know:

- What CMake actually does, and when it does it,
- What every line of our standard `CMakeLists.txt` means,
- The two-line pattern we'll use every time a lesson needs another Qt module,
- How to build the same project from a terminal, without Qt Creator.

We also need something worth building. So we'll write **LoanCalc**, a small loan repayment calculator. You give it an amount, an interest rate and a term, and it prints a month-by-month schedule. It's small, but it's real: there's money handling, some date arithmetic, and (spoiler) a bug we'll hunt down in Lesson 5. In Lesson 6 it becomes the template for our two big projects.

---

## How CMake thinks

Let's get the mental model right first, because most CMake confusion comes from skipping this bit.

CMake is a **build system generator**. It doesn't compile anything. It reads your `CMakeLists.txt` and writes build files for another tool. In our case that other tool is **Ninja**, which then runs clang.

A build goes through three phases:

1. **Configure.** CMake runs your `CMakeLists.txt` top to bottom like a script. It finds the compiler, finds Qt, and records what it found in a file called `CMakeCache.txt` in the build folder.
2. **Generate.** CMake writes `build.ninja`, a file listing every compile and link command.
3. **Build.** Ninja reads `build.ninja` and runs the commands. It only rebuilds what changed.

Qt Creator runs phases 1 and 2 for you whenever `CMakeLists.txt` changes (that's the "Running CMake..." you see in **General Messages**). Phase 3 happens when you press **Build** or **Run**.

Two consequences worth remembering:

- **The cache is sticky.** Once CMake has found a compiler and written it into `CMakeCache.txt`, it won't look again. That's why Lesson 3's troubleshooting said to use **Build > Clear CMake Configuration** after changing your kit's compiler.
- **Source and build folders are separate.** Your source folder holds code and `CMakeLists.txt`. All generated files go in a build folder. You can delete a build folder at any time and nothing of value is lost.

The other word you'll hear constantly is **target**. A target is something CMake builds: an executable or a library. Almost every interesting CMake command takes a target name as its first argument and changes how that one target is built. Modern CMake is all about targets. If you've seen old CMake that sets global variables for include paths and compiler flags, forget it; we won't do that.

---

## Create the project

Same wizard as Lesson 3:

1. **File > New Project...**
2. **Application (Qt) > Qt Console Application**, then **Choose...**
3. **Name**: `LoanCalc`. **Create in**: your series folder, for example `${SRC_ROOT}/lesson-04. Click **Next**.
4. **Build system**: **CMake**. **Next**.
5. **Translation File**: **<none>**. **Next**.
6. **Kit Selection**: tick only your clang kit & **Debug** and **Release** below. 
7. Click **Next**, then **Finish**.

![Qt Creator - New LoanCalc project](images/loancalc-new-project.png)

> [!Note]
> All the projects created in this series go into sub-folders of the `src` folder. Each lesson has a sub-folder under `src` in which all projects of that lesson go. For example, projects of `lesson-03` will go under `src/lesson-04` and so on. Henceforth, I will refer to this `src` folder as `${SRC_ROOT}`

Open the generated `CMakeLists.txt` and have a look before we replace it. Depending on your Qt Creator version, you'll _may_ see some or all of these:

- a `find_package(QT NAMES Qt6 Qt5 ...)` line followed by `find_package(Qt${QT_VERSION_MAJOR} ...)`. That trick lets one file build with either Qt 5 or Qt 6. We only care about Qt 6, so we'll delete it.
- `set(CMAKE_AUTOMOC ON)`. We'll get that from `qt_standard_project_setup()` instead, so if you don't see it, that's ok.
- `CMAKE_CXX_STANDARD` set to 17. We want 23. 
- some `install(...)` rules at the bottom. We'll cover installing in Lesson 44.

Nothing wrong with the wizard's version. It's just written for every Qt user at once, and ours is written for this series, which we'll modify later in this lesson. **No changes to make to CMakeLists.txt _yet_.**

---

## The LoanCalc source files

Let's write the code first, then the build file that ties it together. Here's the plan:

- `money.h` / `money.cpp`: how we store and print amounts.
- `amortization.h` / `amortization.cpp`: the loan maths.
- `schedulereport.h` / `schedulereport.cpp`: printing the schedule.
- `main.cpp`: wires it all up. It stays short.

Create each file with **File > New File...** and pick **C/C++ > C++ Header File** or **C++ Source File**. Save them in the project folder next to `main.cpp`. If Qt Creator offers to add a file to the project, you can let it or decline; we'll write the file list into `CMakeLists.txt` ourselves in a minute either way.

> [!Note]
>
> On Linux/Mac, there is a faster way to create _empty_ new files. 
> * Start your terminal
> * Navigate to the project folder (the `${SRC_ROOT}/lesson-04/LoanCalc` folder)
> * Type in `touch money.h money.cpp amortization.h amortization.cpp schedulereport.h schedulereport.cpp` to create all the files at once. These are empty/blank files as noted above.

### Money as whole numbers

**First decision:** how do we store money? Not as `double`. Floating point can't represent most decimal fractions exactly, so `0.1 + 0.2` isn't quite `0.3`, and over a 240-month schedule those crumbs add up.

The standard fix is to store amounts as a whole number of **minor units**: cents, paise, pence. For example, ₹1,234.56 becomes `123456`. Addition and subtraction are then exact. We only touch floating point where the maths really needs it (interest rates, powers), and we round back to whole units straight away.

**`money.h`**:

```cpp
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
```

**`money.cpp`**:

```cpp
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
    const bool negative = minorUnits < 0;
    const Amount absolute = negative ? -minorUnits : minorUnits;
    return std::format("{}{}.{:02}", negative ? "-" : "", absolute / 100, absolute % 100);
}

} // namespace loancalc
```

> [!Note]
> We are not dipping into printing locale-aware currency numbers yet. So you won't see the currency symbol and no thousands separators _yet_. 
>
> Whether ₹5,00,000 prints as `5,00,000.00` or `500,000.00` or `500.000,00` depends on the user's locale, which we will defer to the locale lesson coming up later in the series. 

### The loan maths

A standard loan has a fixed monthly payment, often called the **EMI** (equated monthly installment). Each month, interest is charged on the outstanding balance, and whatever's left of the payment reduces the balance. Early on most of the payment is interest; by the end it's nearly all principal.

The fixed payment comes from the annuity formula, where `P` is the principal, `r` the monthly rate and `n` the number of months:

```text
payment = P * r * (1 + r)^n / ((1 + r)^n - 1)
```

**`amortization.h`**:

```cpp
#pragma once

#include "money.h"
#include <QDate>
#include <vector>

namespace loancalc {

// What the borrower signed up for.
struct LoanTerms {
    Amount principal = 0;           // in minor units
    double annualRatePercent = 0.0; // 8.5 means 8.5% a year
    int months = 0;                 // number of monthly payments
    QDate firstDueDate;             // date of the first payment
};

// One row of the repayment schedule. All amounts in minor units.
struct Installment {
    int number = 0;
    QDate dueDate;
    Amount payment = 0;
    Amount interest = 0;
    Amount principal = 0;
    Amount closingBalance = 0;
};

// The fixed monthly payment (EMI) for these terms, rounded to minor units.
Amount monthlyPayment(const LoanTerms &terms);

// The full month-by-month schedule. Empty if the terms make no sense.
std::vector<Installment> buildSchedule(const LoanTerms &terms);

} // namespace loancalc
```

Our first real Qt class shows up here: **`QDate`**, a calendar date with no time and no time zone. We use it for due dates because it does month arithmetic properly. Lesson 20 compares it with `std::chrono::year_month_day` in depth; for now we need one method, `addMonths()`.

**`amortization.cpp`**:

```cpp
#include "amortization.h"

#include <cmath>

namespace loancalc {

namespace {

double monthlyRate(const LoanTerms &terms)
{
    return terms.annualRatePercent / 100.0 / 12.0;
}

bool termsAreUsable(const LoanTerms &terms)
{
    return terms.principal > 0 && terms.months > 0 && terms.annualRatePercent >= 0.0;
}

} // namespace

Amount monthlyPayment(const LoanTerms &terms)
{
    if (!termsAreUsable(terms)) {
        return 0;
    }

    // Standard annuity formula: P * r * (1 + r)^n / ((1 + r)^n - 1)
    const double rate = monthlyRate(terms);
    const double growth = std::pow(1.0 + rate, terms.months);
    const double payment = static_cast<double>(terms.principal) * rate * growth / (growth - 1.0);
    return static_cast<Amount>(std::llround(payment));
}

std::vector<Installment> buildSchedule(const LoanTerms &terms)
{
    std::vector<Installment> schedule;
    if (!termsAreUsable(terms)) {
        return schedule;
    }

    const double rate = monthlyRate(terms);
    const Amount payment = monthlyPayment(terms);
    Amount balance = terms.principal;

    schedule.reserve(static_cast<std::size_t>(terms.months));
    for (int n = 1; n <= terms.months; ++n) {
        Installment row;
        row.number = n;
        // Always count from the first date, so a loan starting on the 31st
        // goes Jan 31, Feb 28, Mar 31 instead of drifting to the 28th.
        row.dueDate = terms.firstDueDate.addMonths(n - 1);
        row.interest = static_cast<Amount>(std::llround(static_cast<double>(balance) * rate));
        row.principal = payment - row.interest;
        row.payment = row.interest + row.principal;
        balance -= row.principal;
        row.closingBalance = balance;
        schedule.push_back(row);
    }

    return schedule;
}

} // namespace loancalc
```

That comment about the 31st is worth a second look. `QDate::addMonths()` clamps to the end of a short month, so January 31 plus one month is February 28. If we kept adding one month to the *previous* due date, we'd get stuck on the 28th for the rest of the loan. Adding `n - 1` months to the *first* date avoids that.

### Printing the schedule

**`schedulereport.h`**:

```cpp
#pragma once

#include "amortization.h"

#include <vector>

namespace loancalc {

// Prints the loan summary and the full schedule to standard output.
void printSchedule(const LoanTerms &terms, const std::vector<Installment> &schedule);

} // namespace loancalc
```

**`schedulereport.cpp`**:

```cpp
#include "schedulereport.h"

#include <QString>

#include <print>
#include <string>

namespace loancalc {

namespace {

constexpr int ruleWidth = 73;

std::string isoDate(const QDate &date)
{
    return date.toString(Qt::ISODate).toStdString();
}

} // namespace

void printSchedule(const LoanTerms &terms, const std::vector<Installment> &schedule)
{
    std::println("Loan amount : {}", formatAmount(terms.principal));
    std::println("Annual rate : {}%", terms.annualRatePercent);
    std::println("Term        : {} months, first payment due {}",
                 terms.months, isoDate(terms.firstDueDate));
    std::println("Monthly EMI : {}", formatAmount(monthlyPayment(terms)));
    std::println("");

    std::println("{:>3}  {:<10}  {:>12}  {:>12}  {:>12}  {:>14}",
        "#", "Due date", "Payment", "Interest", "Principal", "Balance");
    std::println("{}", std::string(ruleWidth, '-'));

    Amount totalPaid = 0;
    Amount totalInterest = 0;
    for (const Installment &row : schedule) {
        std::println("{:>3}  {:<10}  {:>12}  {:>12}  {:>12}  {:>14}",
            row.number, isoDate(row.dueDate),
            formatAmount(row.payment), formatAmount(row.interest),
            formatAmount(row.principal), formatAmount(row.closingBalance));
        totalPaid += row.payment;
        totalInterest += row.interest;
    }

    std::println("{}", std::string(ruleWidth, '-'));
    std::println("Total paid {}, of which interest {}",
                 formatAmount(totalPaid), formatAmount(totalInterest));
}

} // namespace loancalc
```

`QDate::toString(Qt::ISODate)` gives us `2027-01-31`, as a `QString`. Then `.toStdString()` converts it so `std::format` can use it. You'll write that conversion a lot until Lesson 11, where we look at smoother options.

### main.cpp

Replace the generated **`main.cpp`** with:

```cpp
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
        .principal = loancalc::toMinorUnits(500000.00),
        .annualRatePercent = 8.5,
        .months = 24,
        .firstDueDate = QDate(2027, 1, 31),
    };

    const auto schedule = loancalc::buildSchedule(terms);
    loancalc::printSchedule(terms, schedule);
    return 0;
}
```

See `LOANCALC_VERSION`? It isn't defined anywhere in our C++ code. It comes from `CMakeLists.txt`, which is exactly where we're headed next.

---

## The build file, line by line

Replace **`CMakeLists.txt`** with this:

```cmake
cmake_minimum_required(VERSION 3.21)

project(LoanCalc
    VERSION 0.1.0
    DESCRIPTION "Loan repayment schedule calculator"
    LANGUAGES CXX
)

# C++23, with no compiler-specific extensions
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
qt_standard_project_setup()

qt_add_executable(loancalc
    main.cpp
    money.h money.cpp
    amortization.h amortization.cpp
    schedulereport.h schedulereport.cpp
)

target_link_libraries(loancalc PRIVATE Qt6::Core)

# Pass the project version into the code as a string literal
target_compile_definitions(loancalc PRIVATE LOANCALC_VERSION="${PROJECT_VERSION}")

# Turn on the warnings an experienced reviewer would want
target_compile_options(loancalc PRIVATE -Wall -Wextra -Wpedantic)
```

It's nearly the same as Lesson 3's, with three extra lines at the bottom. Let's go through it.

### `cmake_minimum_required(VERSION 3.21)`

Always the first line. It does two jobs:

- It stops with a clear error if someone runs an older CMake.
- More importantly, it sets CMake's **policies** to how CMake 3.21 behaved. CMake changes default behaviour over the years, and each change is a numbered policy. Pinning a version means a newer CMake won't quietly change how your project builds.

Qt's installer gave us a much newer CMake, so this is only a floor. Qt 6 works with CMake 3.16 and up, and the deferred finalization that `qt_add_executable` uses (more on that below) needs 3.19. We pick 3.21 as a comfortable floor above both. We'll raise it in Lesson 6 when we use a newer feature.

### `project(LoanCalc VERSION 0.1.0 ...)`

Names the project and sets a few variables we can use later:

- `PROJECT_NAME` becomes `LoanCalc`.
- `PROJECT_VERSION` becomes `0.1.0`, and you also get `PROJECT_VERSION_MAJOR`, `_MINOR` and `_PATCH`.
- `LANGUAGES CXX` says we only need a C++ compiler. Without it, CMake also looks for a C compiler, which wastes time and can fail for no good reason.

Note that the **project** name and the **target** name don't have to match. The project is `LoanCalc`; the executable target is `loancalc` - lowercase (as is the convention for most executables on Linux/Mac).

### The three `CMAKE_CXX_*` lines

```cmake
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
```

- `CMAKE_CXX_STANDARD 23` asks for C++23. CMake turns this into `-std=c++23` (or whatever spelling your compiler wants).
- `CMAKE_CXX_STANDARD_REQUIRED ON` makes it a hard requirement. Without it, CMake silently falls back to an older standard if the compiler doesn't support 23, and you get baffling errors about `std::print` later.
- `CMAKE_CXX_EXTENSIONS OFF` gives you `-std=c++23` rather than `-std=gnu++23`. We want standard C++, so code that builds on Linux also builds on Windows and macOS.

### `find_package(Qt6 6.12 REQUIRED COMPONENTS Core)`

This is the line that finds Qt. Piece by piece:

- `Qt6`: the package name. CMake looks for a file called `Qt6Config.cmake`, which every Qt 6 install ships with.
- `6.12`: the minimum version. Qt 6.11 would be rejected; 6.12.1 and 6.12.2 are fine.
- `REQUIRED`: stop with an error if Qt isn't found, instead of carrying on without it.
- `COMPONENTS Core`: which Qt modules we need. Each Qt module, such as `Core`, `Sql`, `Xml` etc., is a component. For this project, we'll need just `Core`.

How does CMake know where Qt lives? Your kit tells it. Qt Creator passes `CMAKE_PREFIX_PATH` pointing at your Qt prefix (the folder from your Lesson 2 environment card). You can see it in **Projects > Build Settings > CMake > Current Configuration**.

![Qt Creator: Project > Build Settings](images/qt-creator-project-build-settings.png)

If this line fails, the error says something like `Could not find a package configuration file provided by "Qt6"`. That nearly always means the kit has no Qt version set.

### `qt_standard_project_setup()`

This is a Qt helper command, available once `find_package(Qt6...)` has run. It applies the settings almost every Qt project wants. The main ones:

- Turns on `CMAKE_AUTOMOC` (and `CMAKE_AUTOUIC`, which only matters for GUI forms). **moc** is Qt's Meta-Object Compiler, a code generator that Qt classes with signals and slots need. With `AUTOMOC` on, CMake runs it for you whenever a file needs it. We'll meet `moc` properly in Lesson 7.
- Includes CMake's `GNUInstallDirs` module, which defines standard install folders like `bin` and `lib`. We'll use those in Lesson 44.
- On Linux, sets up the install **RPATH** (the list of folders an installed executable searches for shared libraries) so an installed app can find libraries next to it.
- On Windows, puts every built executable straight into the top-level build folder.

Call it right after the first `find_package(Qt6 ...)` and before you create any targets, because it sets defaults that targets pick up when they're created.

### `qt_add_executable(loancalc ...)`

Creates the executable target `loancalc` from the listed source files.

It's Qt's wrapper around CMake's own `add_executable`. On desktop it passes everything through, links `Qt6::Core` for you, and then runs Qt's **finalization** step at the end of the directory, which handles platform-specific extras. For a console app on desktop there isn't much to finalize, but using the Qt version everywhere means the same pattern works when you move to Android or static Qt builds later.

> [!Note]
> **Good practice:** Why list the headers? The compiler doesn't need them; only the `.cpp` files get compiled. Listing headers puts them in Qt Creator's project tree, and lets AUTOMOC scan them for Qt classes. **So list them**.

I put each header next to its `.cpp` on one line. It keeps the list short and makes a missing pair easy to spot.

### `target_link_libraries(loancalc PRIVATE Qt6::Core)`

Links our executable against Qt Core. `Qt6::Core` is an **imported target**: a target that `find_package` created to describe an already-built library. Linking to it brings along everything needed to use it:

- The library file to link,
- Qt's include folders, so `#include <QDate>` works,
- Any compile definitions and flags Qt requires.

That's why we never write include paths for Qt by hand.

`PRIVATE` means "loancalc uses this, but nothing that links to loancalc needs to know". For an executable it hardly matters, since nothing links to an executable. It matters a lot for libraries, and Lesson 6 goes into `PRIVATE`, `PUBLIC` and `INTERFACE` properly.

Yes, `qt_add_executable` already linked `Qt6::Core`. We still say it explicitly. Build files should state what they depend on rather than rely on a helper's side effects.

### `target_compile_definitions(loancalc PRIVATE LOANCALC_VERSION="${PROJECT_VERSION}")`

Defines a preprocessor macro for this target, the same as passing `-DLOANCALC_VERSION="0.1.0"` to the compiler. `${PROJECT_VERSION}` is replaced by `0.1.0` before the compiler sees it. The quotes are part of the value, so in C++ it's a string literal.

Now the version lives in exactly one place. Bump it in `project()`, re-run CMake, and the program reports the new number.

### `target_compile_options(loancalc PRIVATE -Wall -Wextra -Wpedantic)`

Adds compiler flags to this target:

- `-Wall` and `-Wextra`: the common warnings, despite the name `-Wall` not being quite "all".
- `-Wpedantic`: warns about anything that isn't standard C++.

These flags work with clang on every platform we use, including llvm-mingw and Apple clang. Qt's own headers won't flood you with warnings, because CMake adds imported targets' include folders as *system* include folders, and compilers stay quiet about system headers.

In Lesson 6 we'll move these flags into a small reusable CMake function.

---

## Build and run

1. Save everything (**Ctrl+Shift+S** [or on Mac **Cmd+Shift+S**]). Qt Creator re-runs CMake because `CMakeLists.txt` changed. Watch **General Messages**; it should end without errors. Your source files now show up in the project tree under `loancalc`.

![Qt Creator Project View](images/qt-creator-project-components.png)

2. Press **Ctrl+R** (**Cmd+R** on macOS). The project starts building and the `Compile Output` tab at the bottom shows the build progress. If you copied the code as-is, it should build without any errors and your `Compile Output' tab should look something like this.

![Qt Creator: Compile output](images/qt-creator-compile-output.png)

3. Immediately after successful build, the program starts executing and Qt Creator activates the **Application Output** tab at the bottom, which should show content like this. 

The numbers come from the program itself, for an illustrative loan of `500,000.00 at 8.5% a year over 24 months`. I've cut the middle rows:

![Qt Creator - Application Output](images/qt-creator-application-output.png)

Check the due dates: January 31, February 28, March 31, and in 2028 (a leap year) February 29. `QDate` handled all of that.

Now look at the very last row. The closing balance is **-0.05**. The borrower overpaid by five cents. That's a real bug, the kind that makes accountants send you unfriendly emails. Leave it alone for now; it's the bug we'll chase with the debugger in Lesson 5.

---

## The module pattern

Here's the part you'll reuse for the rest of the series. Whenever a lesson needs another Qt module, the change to `CMakeLists.txt` is always the same two lines:

1. Add the module's **component name** to `find_package`.
2. Add the module's **target** to `target_link_libraries`.

For example, when the ledger project gets a database in Lesson 31, it'll look like this:

```cmake
find_package(Qt6 6.12 REQUIRED COMPONENTS Core Sql)

# ...

target_link_libraries(ledger PRIVATE Qt6::Core Qt6::Sql)
```

That's it. No include paths, no library file names, no per-platform branches.

Here are the component names and targets we'll use in this series:

- **Qt Core**: component `Core`, target `Qt6::Core`
- **Qt SQL**: component `Sql`, target `Qt6::Sql`
- **Qt XML**: component `Xml`, target `Qt6::Xml`
- **Qt Network**: component `Network`, target `Qt6::Network`
- **Qt Concurrent**: component `Concurrent`, target `Qt6::Concurrent`
- **Qt Test**: component `Test`, target `Qt6::Test`
- **Qt HTTP Server**: component `HttpServer`, target `Qt6::HttpServer` (an add-on; install it with the Maintenance Tool first, as shown in Lesson 2)

If a component isn't installed, configuring fails with a message naming the missing component, for example `Failed to find required Qt component "HttpServer"`. That's your cue to open the Maintenance Tool.

You'll also see `Qt::Core` (no 6) in Qt's docs. Those are version-less aliases for the same targets. We'll stick with `Qt6::` so it's obvious which Qt we're talking about.

From now on, when a lesson says "add Qt Network to the project", this is what it means.

---

## Where did everything go?

Open **Projects** mode (**Ctrl+5**, or **Cmd+5** on macOS) and look at **Build Settings**. The **Build directory** field tells you where Qt Creator put the build. Recent Qt Creator versions use a `build` folder inside your project, with one subfolder per kit and configuration, something like `build/Qt_6_12_1_Clang-Debug`. Older versions put it next to the project folder.

![Qt Creator: Projects > Build Settings](images/qt-creator-projects-build-settings.png)

Open that folder in your file manager and you'll find:

- `CMakeCache.txt`: everything CMake found during configure.
- `build.ninja`: the generated build commands.
- `loancalc` (or `loancalc.exe` on Windows): our program.
- `loancalc_autogen/`: where AUTOMOC puts generated code. Empty-ish for now.
- hidden folders whose names start with `.qtc` or `.cmake`: Qt Creator's and CMake's own bookkeeping.

Also notice a file called `CMakeLists.txt.user` in your *source* folder. That's Qt Creator's per-user settings for this project: chosen kits, run arguments and so on. If you use Git, don't commit it, and add `build/` to `.gitignore` too:

```text
build/
CMakeLists.txt.user
```

---

## Same project, no IDE

Qt Creator is great, but it's worth seeing that there's no magic. Here's the same configure and build from a terminal. This comes back in Lesson 6, when we run tests with `ctest`.

We'll build into `build/terminal-debug` so we don't trample on Qt Creator's folders.

### Linux (Manjaro, Debian, Ubuntu, Fedora)

```bash
# in the line below, cd to the directory where
# you created the project, if different from one shown below
cd ~/dev/qt-series/LoanCalc

# run cmake to build intermediate build files
~/Qt/Tools/CMake/bin/cmake -S . \
    -B build/terminal-debug -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/gcc_64" \
    -DCMAKE_MAKE_PROGRAM="$HOME/Qt/Tools/Ninja/ninja"

# build our executable
~/Qt/Tools/CMake/bin/cmake --build build/terminal-debug

# run the executable
./build/terminal-debug/loancalc
```

Here's a screenshot of my terminal showing everything _before_ I run the `loancalc` executable.

![Terminal Build](images/terminal-build.png)

After I run `./build/terminal-debug/loancalc`, here is what the output looks like on terminal - same as in Qt Creator's **Application Output** tab.

![Terminal Run](images/terminal-run.png)

### Windows 11 (PowerShell)

```powershell
cd C:\dev\qt-series\LoanCalc

# Toolchain, Ninja and Qt's DLLs on PATH, for this window only
$env:PATH = "C:\Qt\Tools\llvm-mingw2217_64\bin;C:\Qt\Tools\Ninja;C:\Qt\6.12.1\llvm-mingw_64\bin;$env:PATH"

C:\Qt\Tools\CMake_64\bin\cmake.exe -S . -B build\terminal-debug -G Ninja `
    -DCMAKE_BUILD_TYPE=Debug `
    -DCMAKE_CXX_COMPILER=clang++ `
    -DCMAKE_PREFIX_PATH=C:\Qt\6.12.1\llvm-mingw_64

C:\Qt\Tools\CMake_64\bin\cmake.exe --build build\terminal-debug

.\build\terminal-debug\loancalc.exe
```

> **Windows heads-up:** Windows finds DLLs through `PATH`, so `Qt6Core.dll` and the llvm-mingw runtime DLLs must be on it when you run the program. That's why the `PATH` line includes `C:\Qt\6.12.1\llvm-mingw_64\bin`. Qt Creator does this for you automatically when it runs a program. If you skip it, Windows shows a "DLL was not found" error or the program exits silently.

### macOS (Terminal)

```bash
cd ~/dev/qt-series/LoanCalc

~/Qt/Tools/CMake/CMake.app/Contents/bin/cmake -S . -B build/terminal-debug -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/macos" \
    -DCMAKE_MAKE_PROGRAM="$HOME/Qt/Tools/Ninja/ninja"

~/Qt/Tools/CMake/CMake.app/Contents/bin/cmake --build build/terminal-debug

./build/terminal-debug/loancalc
```

### What those flags mean

- `-S .` is the source folder, `-B build/terminal-debug` the build folder. CMake creates it if needed.
- `-G Ninja` picks the generator.
- `-DNAME=value` sets a cache variable, the same thing Qt Creator does through its **Initial Configuration** list. We set the build type (more on that in Lesson 5), the compiler, the Qt prefix, and on Linux and macOS the path to Qt's Ninja, because it isn't on `PATH`.
- `cmake --build <folder>` runs the build tool for you, whichever one it is.

These `-D` values go into `CMakeCache.txt` on the first run. Later runs of `cmake --build` reuse them, so you only type the long command once.

[SCREENSHOT 6: Konsole on Manjaro showing the configure, build and run commands with the schedule output]

---

## Troubleshooting

**`Unknown CMake command "qt_standard_project_setup"` (or `qt_add_executable`).**
These commands only exist after `find_package(Qt6 ...)` succeeds. Check the line order, and check that `find_package` didn't fail earlier in the output.

**`'LOANCALC_VERSION' was not declared in this scope` (or `use of undeclared identifier`).**
The `target_compile_definitions` line is missing or names a different target. The target name must match the one in `qt_add_executable` exactly, including case.

**A new `.cpp` file gives "undefined reference" or "undefined symbol" errors at link time.**
You created the file but didn't add it to the `qt_add_executable` list. CMake only compiles what it's told about.

**Qt Creator doesn't show a new file in the project tree.**
Same cause. Add it to `CMakeLists.txt` and save.

**Terminal build: `CMake was unable to find a build program corresponding to "Ninja"`.**
Ninja isn't on your `PATH` and `CMAKE_MAKE_PROGRAM` wasn't set. Check the path to Qt's Ninja on your environment card. If you fix a cache variable like this, delete the `build/terminal-debug` folder and configure again; the cache is sticky.

---

## What's next

You now know what every line of our standard `CMakeLists.txt` does, and how to add any Qt module with two small edits.

In **Lesson 5** we look at build configurations (Debug, Release and friends) and what they change, pass command-line arguments to LoanCalc instead of hard-coding the loan, and use Qt Creator's debugger to find out where those five cents went.

See you there.

