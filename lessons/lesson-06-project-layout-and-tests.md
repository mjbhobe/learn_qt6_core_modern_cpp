# Qt 6 Core and Modern C++, Lesson 6: Project Layout, a Static Library and Unit Tests

*Part 1: Environment and Tooling · Lesson 6 of 44*

LoanCalc works. It reads its input, refuses nonsense, and prints a schedule that ends at exactly zero. But look at how it's organized: seven files in one folder, compiled straight into one executable, and the only way to know it still works is to run it and squint at the output.

That's fine for a tool you write once. It won't hold up for the two projects we're about to start. So in this last setup lesson we'll:

- split LoanCalc into a **static library** with all the logic, and a thin **executable** on top,
- move the shared compiler settings into a reusable **CMake module**,
- add **unit tests** with **Qt Test**, run by **CTest**, from Qt Creator and from a terminal,
- fix the bug the tests find (yes, there's another one),
- and settle the **folder layout** that the personal finance ledger and the feed aggregator will both use.

By the end, LoanCalc is the template you'll copy when we start each big project.

---

## Why split into a library?

The idea is simple. Everything that *does* something goes into a library. The executable just reads input, calls the library, and prints. Then anything else that needs the logic, like a test program, links the same library.

Three wins:

- **Testable.** A test executable links the library and calls its functions directly. No need to run the app and parse its output.
- **Reusable.** A second front end (a GUI in the next series, a small HTTP service) can link the same library.
- **Faster builds.** Each library compiles once, however many executables use it.

### Why static?

A **static library** (`.a` on Linux, macOS and llvm-mingw) is a bundle of compiled object files that gets copied into each executable at link time. A **shared library** (`.so`, `.dylib`, `.dll`) is loaded at run time instead.

For our own project code, static is the easy choice:

- **No export macros.** On Windows, a DLL only exposes functions you explicitly mark with `__declspec(dllexport)`. Qt has helper macros for this, but it's extra noise for no gain here.
- **Nothing extra to deploy.** The library is inside the executable.
- **Only what's used gets linked.** The linker pulls in the object files the executable actually needs.

We still link Qt itself as shared libraries, the way Qt's installer gives it to us.

---

## The new layout

Here's where we're going:

```text
LoanCalc/
├── CMakeLists.txt              top level: project settings, Qt, subfolders
├── cmake/
│   └── ProjectWarnings.cmake   reusable CMake helper
├── src/
│   ├── core/                   loancalc_core: the static library
│   │   ├── CMakeLists.txt
│   │   ├── money.h / money.cpp
│   │   ├── amortization.h / amortization.cpp
│   │   └── cliargs.h / cliargs.cpp
│   └── app/                    loancalc: the executable
│       ├── CMakeLists.txt
│       ├── main.cpp
│       └── schedulereport.h / schedulereport.cpp
└── tests/
    ├── CMakeLists.txt
    ├── tst_money.cpp
    └── tst_amortization.cpp
```

Notice where each file landed:

- `cliargs` goes into the **core** library. It's pure logic (strings in, `LoanTerms` or an error out), so we'll want to test it.
- `schedulereport` stays in the **app**. It prints to the console, and that's the app's job. The core library never prints anything; it returns data and lets the caller decide what to do with it.

Each folder with code gets its own `CMakeLists.txt` that defines one target. The top-level file pulls them in.

---

## Step 1: Move the files

Close the project in Qt Creator first (**File > Close Project "LoanCalc"**), so it doesn't trip over files moving under its feet.

Then move the files from a terminal.

**Linux and macOS:**

```bash
cd ~/dev/qt-series/LoanCalc
mkdir -p cmake src/core src/app tests
mv money.h money.cpp amortization.h amortization.cpp cliargs.h cliargs.cpp src/core/
mv main.cpp schedulereport.h schedulereport.cpp src/app/
```

**Windows (PowerShell):**

```powershell
cd C:\dev\qt-series\LoanCalc
New-Item -ItemType Directory -Force cmake, src\core, src\app, tests | Out-Null
Move-Item money.h, money.cpp, amortization.h, amortization.cpp, cliargs.h, cliargs.cpp src\core\
Move-Item main.cpp, schedulereport.h, schedulereport.cpp src\app\
```

Using Git? Use `git mv` instead of `mv`, so the history follows the files.

We don't need to change a single `#include` line. You'll see why when we write the library's `CMakeLists.txt`.

---

## Step 2: A reusable warnings module

In Lesson 4 we put `-Wall -Wextra -Wpedantic` directly on the executable. Now we have three kinds of targets (library, app, tests) and every one of them should get the same warnings. Copy-pasting the flags three times is how they drift apart.

So we write a tiny **CMake module**: a `.cmake` file holding a function we can `include` and call. Create **`cmake/ProjectWarnings.cmake`**:

```cmake
# enable_project_warnings(<target>)
#
# Turns on the clang warnings we want on every target we build.
# Kept in its own file so every project in the series can share it.
function(enable_project_warnings target)
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
    )
endfunction()
```

`function(name args...)` defines a CMake function, and `${target}` is its argument. We've added `-Wshadow`, which warns when a local variable hides another one with the same name. It catches real bugs, especially in constructors.

These flags work with clang on every platform we use: Linux clang, llvm-mingw and Apple clang.

---

## Step 3: The top-level CMakeLists.txt

Replace the top-level **`CMakeLists.txt`** with:

```cmake
cmake_minimum_required(VERSION 3.22)

project(LoanCalc
    VERSION 0.3.0
    DESCRIPTION "Loan repayment schedule calculator"
    LANGUAGES CXX
)

# C++23, with no compiler-specific extensions
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LOANCALC_BUILD_TESTS "Build the LoanCalc unit tests" ON)

# Every Qt module the project uses, listed once
find_package(Qt6 6.12 REQUIRED COMPONENTS Core Test)
qt_standard_project_setup()

# Make our own CMake modules available to include()
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ProjectWarnings)

add_subdirectory(src/core)
add_subdirectory(src/app)

if(LOANCALC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
```

What's new compared with Lesson 4:

- **`cmake_minimum_required(VERSION 3.22)`**: up from 3.21, because the test setup below uses a feature added in CMake 3.22. Qt's installer ships a much newer CMake, so nothing changes for you.
- **`project(... VERSION 0.3.0 ...)`**: new layout, new version.
- **`option(LOANCALC_BUILD_TESTS ...)`**: a yes/no cache variable, `ON` by default. Anyone who just wants the app can configure with `-DLOANCALC_BUILD_TESTS=OFF` and skip the tests. We prefix it with the project name because options are global, and a library we pull in later might have its own `BUILD_TESTS`.
- **`COMPONENTS Core Test`**: there's the module pattern from Lesson 4. Qt Test is a Qt module like any other, so it goes in the list. We find every module once, at the top, so all subfolders can use them.
- **`list(APPEND CMAKE_MODULE_PATH ...)` and `include(ProjectWarnings)`**: `include()` searches the folders in `CMAKE_MODULE_PATH` for `ProjectWarnings.cmake` and runs it. After that, `enable_project_warnings()` is available everywhere below.
- **`add_subdirectory(src/core)`**: processes `src/core/CMakeLists.txt`. Variables defined up here (like `PROJECT_VERSION`) are visible in the subfolder. The library comes before the app because the app links to it.
- **`enable_testing()`**: switches on CTest support. It has to be in the top-level file, so `ctest` finds the tests when run from the top of the build folder.

---

## Step 4: The library

Create **`src/core/CMakeLists.txt`**:

```cmake
qt_add_library(loancalc_core STATIC
    money.h money.cpp
    amortization.h amortization.cpp
    cliargs.h cliargs.cpp
)

# Anyone who links loancalc_core can #include "amortization.h" and friends
target_include_directories(loancalc_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

# PUBLIC: our headers include <QDate> and <QStringList>, so whoever
# includes them needs Qt Core too
target_link_libraries(loancalc_core PUBLIC Qt6::Core)

enable_project_warnings(loancalc_core)
```

### `qt_add_library(loancalc_core STATIC ...)`

Qt's wrapper around `add_library`, just as `qt_add_executable` wraps `add_executable`. `STATIC` is the library type. Always spell it out: without it, `qt_add_library` picks static or shared based on how *Qt* was built, which is shared for us.

`CMAKE_CURRENT_SOURCE_DIR` is the folder of the `CMakeLists.txt` being processed, here `src/core`. File names in the list are relative to it.

### PRIVATE, PUBLIC and INTERFACE

Here's the rule we skipped over in Lesson 4. Commands like `target_include_directories` and `target_link_libraries` take one of three keywords:

- **PRIVATE**: this target needs it, but anyone linking this target doesn't.
- **INTERFACE**: this target doesn't need it, but anyone linking it does.
- **PUBLIC**: both. It's PRIVATE plus INTERFACE.

The test is simple: **does it show up in your public headers?**

- `amortization.h` includes `<QDate>`. Anyone who includes `amortization.h` therefore needs Qt Core's include folders. So `Qt6::Core` is **PUBLIC**.
- The include folder `src/core` is where our public headers live, so it's **PUBLIC** too. That's why `main.cpp` and the tests can write `#include "amortization.h"` without any path, and why we didn't have to edit a single include line after moving the files.
- If the library used, say, `<cmath>` only inside its `.cpp` files and some other library only in its implementation, that other library would be **PRIVATE**.

This is what people mean by "transitive" usage requirements: link one target, and you automatically get what its public headers need. Get it right and nobody using your library ever writes an include path by hand.

---

## Step 5: The executable

Create **`src/app/CMakeLists.txt`**:

```cmake
qt_add_executable(loancalc
    main.cpp
    schedulereport.h schedulereport.cpp
)

# Brings in Qt6::Core and the core headers too, because both are PUBLIC there
target_link_libraries(loancalc PRIVATE loancalc_core)

target_compile_definitions(loancalc PRIVATE LOANCALC_VERSION="${PROJECT_VERSION}")

enable_project_warnings(loancalc)
```

Short, right? The app only lists its own two files and says "I use `loancalc_core`". The include path and Qt Core come along through the library's PUBLIC settings.

`PROJECT_VERSION` still works here, because the subfolder inherits variables from the top-level file.

---

## Step 6: Reopen and build

Back in Qt Creator, open the project again with **File > Open File or Project...** and pick the top-level `CMakeLists.txt`. Your kit and build settings come back from `CMakeLists.txt.user`. If Qt Creator asks you to configure the project, select your clang kit again.

Before going further, comment out the tests line so we can build what we have. In the top-level file, change:

```cmake
    add_subdirectory(tests)
```

to:

```cmake
    # add_subdirectory(tests)
```

We'll uncomment it in a few minutes once the tests exist.

Now build (**Ctrl+B**, or **Cmd+B** on macOS). The project tree shows three groups: the top level, `src/core` with the `loancalc_core` target, and `src/app` with `loancalc`.

[SCREENSHOT 1: Projects view showing the new layout, with loancalc_core and loancalc targets and their files]

Run it. Your command-line arguments from Lesson 5 should still be set, and the output is identical. Same program, better shape.

Where's the executable now? On Linux and macOS it's `src/app/loancalc` inside the build folder, mirroring the source layout. On Windows it's `loancalc.exe` in the top of the build folder, because `qt_standard_project_setup()` sends all Windows executables there (so they sit next to each other and their DLLs are easy to find).

---

## Unit tests with Qt Test

**Qt Test** is Qt's unit testing framework. It's small and needs nothing outside Qt, which is why we use it. If you've used GoogleTest or Catch2, the ideas map across directly.

The basics:

- A **test case** is a class derived from `QObject`, with the `Q_OBJECT` macro.
- Every **private slot** in that class is a **test function**. Qt Test finds and runs them in order. (A *slot* is a special kind of member function that Qt's meta-object system knows about. Lesson 8 explains them properly. For now, read `private slots:` as "a list of test functions".)
- Inside a test function, you check things with macros:
  - `QVERIFY(condition)` fails if the condition is false.
  - `QCOMPARE(actual, expected)` fails if the two differ, and prints both values. Prefer it whenever you're comparing, because the failure message is much more useful.
- On failure, the macro reports the file and line, then **returns from the test function**. The remaining test functions still run.
- A macro at the bottom of the file, like `QTEST_APPLESS_MAIN(TestMoney)`, generates `main()` for you.

Each test file is its own executable. That keeps each one small and fast to build, and a crash in one doesn't take down the rest.

### Data-driven tests

Testing the same function with ten inputs? Don't write ten functions. Qt Test lets you pair a test function `foo()` with a function `foo_data()` that builds a table:

- `QTest::addColumn<Type>("name")` declares a column.
- `QTest::newRow("label") << value1 << value2` adds a row. The label appears in the output, so make it descriptive.
- In `foo()`, `QFETCH(Type, name)` declares a local variable holding the current row's value.

Qt Test then runs `foo()` once per row. One thing to watch: the value you stream into a row must have *exactly* the column's type. If the column is `Amount` (which is `std::int64_t`), write `Amount{29}`, not plain `29`, which is an `int`. A mismatch stops the test at run time with a message saying it expected one type and got another.

### tst_money.cpp

Create **`tests/tst_money.cpp`**:

```cpp
#include "money.h"

#include <QString>
#include <QTest>

using loancalc::Amount;

class TestMoney : public QObject
{
    Q_OBJECT

private slots:
    void toMinorUnits_data();
    void toMinorUnits();
    void formatAmount_data();
    void formatAmount();
};

void TestMoney::toMinorUnits_data()
{
    QTest::addColumn<double>("major");
    QTest::addColumn<Amount>("expected");

    QTest::newRow("zero") << 0.0 << Amount{0};
    QTest::newRow("ten cents") << 0.10 << Amount{10};
    QTest::newRow("binary trap") << 0.29 << Amount{29};
    QTest::newRow("typical") << 1234.56 << Amount{123456};
    QTest::newRow("large") << 500000.00 << Amount{50000000};
    QTest::newRow("negative") << -2.50 << Amount{-250};
}

void TestMoney::toMinorUnits()
{
    QFETCH(double, major);
    QFETCH(Amount, expected);

    // Qualified, because this test function has the same name.
    QCOMPARE(loancalc::toMinorUnits(major), expected);
}

void TestMoney::formatAmount_data()
{
    QTest::addColumn<Amount>("minor");
    QTest::addColumn<QString>("expected");

    QTest::newRow("zero") << Amount{0} << QString("0.00");
    QTest::newRow("cents only") << Amount{5} << QString("0.05");
    QTest::newRow("typical") << Amount{123456} << QString("1234.56");
    QTest::newRow("negative cents") << Amount{-5} << QString("-0.05");
    QTest::newRow("negative") << Amount{-123456} << QString("-1234.56");
}

void TestMoney::formatAmount()
{
    QFETCH(Amount, minor);
    QFETCH(QString, expected);

    QCOMPARE(QString::fromStdString(loancalc::formatAmount(minor)), expected);
}

QTEST_APPLESS_MAIN(TestMoney)
#include "tst_money.moc"
```

Two things to notice at the bottom of the file:

- `QTEST_APPLESS_MAIN` generates a `main()` that runs the tests *without* creating a `QCoreApplication`. That's all we need for plain logic. Tests that need an event loop (timers, networking) use `QTEST_GUILESS_MAIN` instead, which creates one. We'll get there in Part 2.
- `#include "tst_money.moc"` pulls in the code that moc generated for `TestMoney`. When a `Q_OBJECT` class is declared in a `.cpp` file rather than a header, you need this line, named after the `.cpp` file. AUTOMOC sees it and does the rest.

### tst_amortization.cpp

Create **`tests/tst_amortization.cpp`**:

```cpp
#include "amortization.h"

#include <QDate>
#include <QTest>

#include <cstddef>

using loancalc::Amount;
using loancalc::Installment;
using loancalc::LoanTerms;

namespace {

LoanTerms makeTerms(double principal, double ratePercent, int months,
                    QDate firstDueDate = QDate(2027, 1, 31))
{
    return LoanTerms{loancalc::toMinorUnits(principal), ratePercent, months, firstDueDate};
}

// Three loans used by more than one test.
void addSampleLoans()
{
    QTest::addColumn<double>("principal");
    QTest::addColumn<double>("ratePercent");
    QTest::addColumn<int>("months");
    QTest::addColumn<Amount>("expectedPayment");

    QTest::newRow("personal loan") << 500000.00 << 8.5 << 24 << Amount{2272784};
    QTest::newRow("home loan") << 2500000.00 << 9.25 << 240 << Amount{2289667};
    QTest::newRow("short loan") << 18000.00 << 10.99 << 12 << Amount{159079};
}

} // namespace

class TestAmortization : public QObject
{
    Q_OBJECT

private slots:
    void monthlyPayment_data();
    void monthlyPayment();
    void scheduleRepaysPrincipalExactly_data();
    void scheduleRepaysPrincipalExactly();
    void zeroRateLoan();
    void dueDatesKeepTheDayOfMonth();
    void invalidTermsGiveEmptySchedule();
};

void TestAmortization::monthlyPayment_data()
{
    addSampleLoans();
}

void TestAmortization::monthlyPayment()
{
    QFETCH(double, principal);
    QFETCH(double, ratePercent);
    QFETCH(int, months);
    QFETCH(Amount, expectedPayment);

    QCOMPARE(loancalc::monthlyPayment(makeTerms(principal, ratePercent, months)),
             expectedPayment);
}

void TestAmortization::scheduleRepaysPrincipalExactly_data()
{
    addSampleLoans();
}

void TestAmortization::scheduleRepaysPrincipalExactly()
{
    QFETCH(double, principal);
    QFETCH(double, ratePercent);
    QFETCH(int, months);

    const LoanTerms terms = makeTerms(principal, ratePercent, months);
    const std::vector<Installment> schedule = loancalc::buildSchedule(terms);

    QCOMPARE(schedule.size(), static_cast<std::size_t>(months));

    Amount principalRepaid = 0;
    for (const Installment &row : schedule) {
        QCOMPARE(row.payment, row.interest + row.principal);
        principalRepaid += row.principal;
    }
    QCOMPARE(principalRepaid, terms.principal);
    QCOMPARE(schedule.back().closingBalance, Amount{0});
}

void TestAmortization::zeroRateLoan()
{
    // 1000.00 over 3 months, interest-free: 333.34 + 333.34 + 333.32
    const LoanTerms terms = makeTerms(1000.00, 0.0, 3);

    QCOMPARE(loancalc::monthlyPayment(terms), Amount{33334});

    const std::vector<Installment> schedule = loancalc::buildSchedule(terms);
    QCOMPARE(schedule.size(), std::size_t{3});
    QCOMPARE(schedule[0].payment, Amount{33334});
    QCOMPARE(schedule[1].payment, Amount{33334});
    QCOMPARE(schedule[2].payment, Amount{33332});
    QCOMPARE(schedule[2].closingBalance, Amount{0});
}

void TestAmortization::dueDatesKeepTheDayOfMonth()
{
    // 2028 is a leap year, so February has 29 days.
    const auto schedule = loancalc::buildSchedule(makeTerms(1000.00, 12.0, 4, QDate(2028, 1, 31)));

    QCOMPARE(schedule.size(), std::size_t{4});
    QCOMPARE(schedule[0].dueDate, QDate(2028, 1, 31));
    QCOMPARE(schedule[1].dueDate, QDate(2028, 2, 29));
    QCOMPARE(schedule[2].dueDate, QDate(2028, 3, 31));
    QCOMPARE(schedule[3].dueDate, QDate(2028, 4, 30));
}

void TestAmortization::invalidTermsGiveEmptySchedule()
{
    QVERIFY(loancalc::buildSchedule(makeTerms(0.0, 8.5, 12)).empty());
    QVERIFY(loancalc::buildSchedule(makeTerms(1000.00, 8.5, 0)).empty());
    QVERIFY(loancalc::buildSchedule(makeTerms(1000.00, -1.0, 12)).empty());
    QCOMPARE(loancalc::monthlyPayment(makeTerms(1000.00, 8.5, 0)), Amount{0});
}

QTEST_APPLESS_MAIN(TestAmortization)
#include "tst_amortization.moc"
```

What each test pins down:

- `monthlyPayment`: the EMI for three sample loans. I checked these values against the annuity formula independently; they're illustrative loans, not quotes from any lender. `addSampleLoans()` is a plain helper that both `_data` functions share, so the loans are defined once.
- `scheduleRepaysPrincipalExactly`: the rule from Lesson 5's fix. Every row adds up, the principal repaid equals the loan, and the last balance is zero.
- `zeroRateLoan`: an interest-free loan, the kind shops offer on appliances. Nothing special should happen.
- `dueDatesKeepTheDayOfMonth`: the month-end behaviour from Lesson 4, including a leap year.
- `invalidTermsGiveEmptySchedule`: nonsense in, empty schedule out, no crash.

### tests/CMakeLists.txt

Every test executable needs the same four steps: build it, link it, add warnings, register it with CTest. Time for another small function. Create **`tests/CMakeLists.txt`**:

```cmake
# loancalc_add_test(<name>)
#
# Builds <name>.cpp into a Qt Test executable linked against the core
# library, and registers it with CTest under the same name.
function(loancalc_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE loancalc_core Qt6::Test)
    enable_project_warnings(${name})

    add_test(NAME ${name} COMMAND ${name})

    if(WIN32)
        # Windows finds DLLs through PATH. Qt Creator sets that up when it
        # runs tests; this does the same for ctest in a terminal.
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()
endfunction()

loancalc_add_test(tst_money)
loancalc_add_test(tst_amortization)
```

Line by line:

- `qt_add_executable(${name} ${name}.cpp)`: one source file per test, named after the test.
- `target_link_libraries(... loancalc_core Qt6::Test)`: the code under test, plus the Qt Test module. There's the module pattern again: `Test` in `find_package`, `Qt6::Test` here.
- `add_test(NAME ... COMMAND ...)`: registers the executable with **CTest**, CMake's test runner. CTest runs each registered command and treats exit code 0 as a pass. Qt Test executables return the number of failed test functions, so this just works.
- `if(WIN32) ... endif()`: on Windows only, we tell CTest to put Qt's `bin` folder at the front of `PATH` while running the test. `$<TARGET_FILE_DIR:Qt6::Core>` is a **generator expression**: CMake replaces it, at generate time, with the folder containing `Qt6Core.dll`. `ENVIRONMENT_MODIFICATION` is the CMake 3.22 feature we bumped the minimum version for.

Now uncomment the line in the top-level `CMakeLists.txt`:

```cmake
    add_subdirectory(tests)
```

Save. Qt Creator re-runs CMake and two new targets appear: `tst_money` and `tst_amortization`.

---

## Running the tests

### In Qt Creator

Qt Creator scans your project for Qt Test code and for tests registered with CTest. To see them, open the sidebar's view dropdown (the one that normally says **Projects**) and choose **Tests**.

Run them all with **Tools > Tests > Run All Tests**. Results appear in the **Test Results** output pane, with a green or red marker for every test function and every data row.

[SCREENSHOT 2: The Tests view in the sidebar listing TestMoney and TestAmortization with their test functions]

You'll get one red line:

```text
FAIL!  : TestAmortization::zeroRateLoan() Compared values are not the same
   Actual   (loancalc::monthlyPayment(terms)): -9223372036854775808
   Expected (Amount{33334})                   : 33334
   Loc: [/home/you/dev/qt-series/LoanCalc/tests/tst_amortization.cpp(95)]
```

[SCREENSHOT 3: Test Results pane with every test green except zeroRateLoan, which is red with its failure message]

The actual value on your machine may be different; it depends on your CPU. Either way, it's garbage. Double-click the failure in Test Results and Qt Creator jumps to the failing line.

### What went wrong

Look at the formula in `monthlyPayment` with a rate of zero:

```text
growth  = (1 + 0)^n = 1
payment = P * 0 * 1 / (1 - 1) = 0 / 0
```

Zero divided by zero is **NaN** ("not a number") in floating point. Then `std::llround(NaN)` has no sensible answer, so it returns whatever your CPU produces for an invalid conversion.

Here's the uncomfortable part: Lesson 5's argument check happily accepts a rate of 0. So `loancalc 1000 0 3` has been broken all along, and we never noticed because we never tried it. That's exactly the kind of case unit tests are for.

### The fix

In **`src/core/amortization.cpp`**, replace `monthlyPayment` with this version. The new part is the `if (rate == 0.0)` block:

```cpp
Amount monthlyPayment(const LoanTerms &terms)
{
    if (!termsAreUsable(terms)) {
        return 0;
    }

    const double rate = monthlyRate(terms);
    if (rate == 0.0) {
        // Interest-free: split the principal evenly, rounding up so the
        // payments cover the whole loan. The last one absorbs the excess.
        return (terms.principal + terms.months - 1) / terms.months;
    }

    // Standard annuity formula: P * r * (1 + r)^n / ((1 + r)^n - 1)
    const double growth = std::pow(1.0 + rate, terms.months);
    const double payment = static_cast<double>(terms.principal) * rate * growth / (growth - 1.0);
    return static_cast<Amount>(std::llround(payment));
}
```

`(a + b - 1) / b` is the usual integer trick for "divide and round up". For 100000 over 3 months, that's 33334, and the last-row rule from Lesson 5 makes the final payment 33332.

Comparing a `double` with `== 0.0` is normally a red flag. Here it's fine: `rate` comes from dividing the user's rate by constants, and it's exactly zero only when the user typed 0.

Run all tests again. All green.

[SCREENSHOT 4: Test Results pane with every test passing]

### From a terminal with CTest

Using the terminal build folder from Lesson 4, build, then run `ctest`.

**Linux:**

```bash
cd ~/dev/qt-series/LoanCalc
~/Qt/Tools/CMake/bin/cmake --build build/terminal-debug
~/Qt/Tools/CMake/bin/ctest --test-dir build/terminal-debug --output-on-failure
```

**Windows (PowerShell):**

```powershell
cd C:\dev\qt-series\LoanCalc
$env:PATH = "C:\Qt\Tools\llvm-mingw2217_64\bin;C:\Qt\Tools\Ninja;$env:PATH"
C:\Qt\Tools\CMake_64\bin\cmake.exe --build build\terminal-debug
C:\Qt\Tools\CMake_64\bin\ctest.exe --test-dir build\terminal-debug --output-on-failure
```

**macOS:**

```bash
cd ~/dev/qt-series/LoanCalc
~/Qt/Tools/CMake/CMake.app/Contents/bin/cmake --build build/terminal-debug
~/Qt/Tools/CMake/CMake.app/Contents/bin/ctest --test-dir build/terminal-debug --output-on-failure
```

`cmake --build` notices that `CMakeLists.txt` changed and re-runs the configure step by itself, reusing the settings in the cache. Notice that the Windows `PATH` line no longer needs Qt's `bin` folder for the tests, because our `ENVIRONMENT_MODIFICATION` setting handles it. You'd still need it to run `loancalc.exe` by hand.

The output looks like this (timings will differ):

```text
Test project /home/you/dev/qt-series/LoanCalc/build/terminal-debug
    Start 1: tst_money
1/2 Test #1: tst_money ........................   Passed    0.01 sec
    Start 2: tst_amortization
2/2 Test #2: tst_amortization .................   Passed    0.01 sec

100% tests passed, 0 tests failed out of 2
```

`--output-on-failure` prints a test's full output only when it fails, which keeps passing runs quiet.

[SCREENSHOT 5: Konsole on Manjaro showing ctest output with both tests passing]

### Running one test executable directly

Each test is an ordinary program, and Qt Test gives it some handy options. On Linux, from the build folder:

```bash
./tests/tst_amortization                       # run everything
./tests/tst_amortization -functions            # list the test functions
./tests/tst_amortization zeroRateLoan          # run just one function
./tests/tst_amortization "monthlyPayment:home loan"   # one data row
./tests/tst_amortization -v2                   # show every QCOMPARE and QVERIFY
./tests/tst_amortization -o results.xml,junitxml      # JUnit XML for CI servers
```

On Windows the executables are in the top of the build folder (`.\tst_amortization.exe`), with Qt's `bin` folder on `PATH`. On macOS the paths match Linux.

In Qt Creator you can do the same: the run configuration selector (the monitor icon) lists each test executable, and you can set its arguments under **Projects > Run** as in Lesson 5. That's also how you debug a failing test: select the test executable, put a breakpoint in the test function, and press **F5** (**Cmd+Y** on macOS).

---

## Exercise: test the argument parser

`cliargs` lives in the core library precisely so we can test it, and it's the one piece without tests. Add `tests/tst_cliargs.cpp` with a `TestCliArgs` class, and register it with one more line:

```cmake
loancalc_add_test(tst_cliargs)
```

Some cases worth covering: a valid set of four arguments; a missing argument; `8,5` as a rate; `nan` as a principal; `2027-02-30` as a date; and 601 months. Build a `QStringList` for each, like `{"loancalc", "500000", "8.5", "24"}`, and check whether `parsed.terms` has a value.

Leave the "no date given" case out, or only check that the date is valid. That path uses `QDate::currentDate()`, and a test whose result depends on today's date fails on some random day next year. We'll see how to deal with time in tests when we reach dates in Lesson 20.

---

## The layout for our two projects

Everything we did today becomes the starting point for both running projects. Here's how they'll look on disk when we start them.

**The personal finance ledger** (starts in Part 5):

```text
ledger/
├── CMakeLists.txt
├── cmake/
│   └── ProjectWarnings.cmake
├── src/
│   ├── core/        ledger_core: transactions, categories, CSV import, storage
│   └── app/         ledger: main.cpp, command handling, console reports
├── tests/           one tst_*.cpp per area of the core library
└── testdata/        small sample CSV statements that the tests read
```

**The feed and market-data aggregator** (starts in Part 6):

```text
aggregator/
├── CMakeLists.txt
├── cmake/
│   └── ProjectWarnings.cmake
├── src/
│   ├── core/        aggregator_core: feed parsing, price data, merging
│   └── service/     aggregator: the long-running service and its HTTP API
├── tests/           one tst_*.cpp per area of the core library
└── testdata/        saved RSS and JSON responses, so tests never touch the network
```

The rules that go with the layout:

- **`main.cpp` stays thin.** It wires things together and handles the console. Logic goes in `core`.
- **The core library never prints.** It returns data or errors. The app decides what to show and where.
- **Public headers decide PUBLIC vs PRIVATE.** If a type appears in a header that other targets include, link its library PUBLIC.
- **Every target lists its headers** and calls `enable_project_warnings()`.
- **One test executable per area**, registered through a small `<project>_add_test()` function.
- **Tests never depend on the network, the clock or the machine.** That's what `testdata/` is for.
- **Each Qt module appears once** in the top-level `find_package`, and is linked by the targets that use it.

When a project grows, `core` may split into a few libraries (for example `ledger_storage` and `ledger_import`). The pattern stays the same: a folder, a `CMakeLists.txt`, a `qt_add_library`, and PUBLIC links for whatever its headers expose.

If you use Git, start each project with the `.gitignore` from Lesson 4:

```text
build/
CMakeLists.txt.user*
```

---

## Troubleshooting

**`fatal error: 'amortization.h' file not found` in the app or a test.**
The `target_include_directories` line in `src/core/CMakeLists.txt` is missing or says `PRIVATE`. It has to be `PUBLIC` so linking targets inherit it.

**`Unknown CMake command "enable_project_warnings"`.**
`include(ProjectWarnings)` must come before the `add_subdirectory` lines, and `CMAKE_MODULE_PATH` must point at the `cmake` folder. Also check the file name matches exactly, including case: `ProjectWarnings.cmake`.

**Link errors like `undefined reference to 'vtable for TestMoney'` (or `undefined symbol: TestMoney::staticMetaObject`).**
moc didn't run for the test class. Check the `#include "tst_money.moc"` line at the bottom of the test file, and that its name matches the `.cpp` file.

**A data-driven test stops with a message about expecting data of one type and getting another.**
A value in `newRow()` doesn't have exactly the column's type. Wrap it: `Amount{29}`, not `29`; `QString("0.05")`, not `"0.05"`.

**CTest says "No tests were found!!!".**
`enable_testing()` must be in the top-level `CMakeLists.txt`, and you must run `ctest` against the top of the build folder. Also check `LOANCALC_BUILD_TESTS` is `ON`.

**On Windows, a test fails from ctest with exit code `0xc0000135`.**
That code means "DLL not found". Check the `if(WIN32)` block in `tests/CMakeLists.txt`, and that you're running Qt's CMake and CTest (3.22 or later), not an older copy from somewhere else on your `PATH`.

**Qt Creator's Tests view is empty.**
Build the project once, so the test targets exist. If it's still empty, check **Preferences > Testing** (on macOS, **Qt Creator > Settings > Testing**) and make sure **Qt Test** and **CTest** are enabled.

---

## What's next

That's Part 1 done. You have a working toolchain on your OS, you can read and write a CMake project with libraries, an app and tests, and you can find bugs with the debugger and pin them down with Qt Test.

In **Part 2** we get into Qt itself. **Lesson 7** starts with `QObject`, the base class behind `Q_OBJECT`, moc, slots and Qt's parent-child ownership model, and compares that ownership model with the smart pointers you already know.

See you there.

---

## Sources

All accessed December 5, 2026.

- [qt_add_library](https://doc.qt.io/qt-6.12/qt-add-library.html), Qt 6.12 documentation. Library types and the default type when none is given.
- [qt_standard_project_setup](https://doc.qt.io/qt-6.12/qt-standard-project-setup.html), Qt 6.12 documentation. Windows executable output folder.
- [Qt Test Overview](https://doc.qt.io/qt-6.12/qtest-overview.html), Qt 6.12 documentation. Test functions, data-driven tests, command-line options, and building tests with CMake and CTest.
- [Create CTest Based Tests](https://doc.qt.io/qtcreator/creator-how-to-create-ctests.html), Qt Creator documentation. Registering tests with `enable_testing()` and `add_test()`.
