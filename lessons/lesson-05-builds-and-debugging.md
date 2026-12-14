# Qt 6 Core and Modern C++, Lesson 5: Build Configurations, Arguments and the Debugger

*Part 1: Environment and Tooling · Lesson 5 of 44*

At the end of Lesson 4, `LoanCalc` printed a schedule whose last balance was **-0.05**. **The borrower overpaid by five cents** - _maybe_ ignored by borrower, but will be unacceptable to our accountant! 

In this lesson we'll find out why. And, along the way we'll cover three things you'll use in every lesson from here on:

- **Build configurations**: what Debug, Release and the others actually change, and why it matters for asserts.
- **Command-line arguments**: reading them in a Qt app, and passing them from Qt Creator.
- **The debugger**: breakpoints, conditions, stepping, the call stack, and watching expressions.

Open the LoanCalc project from Lesson 4 in Qt Creator and let's go.

---

## Build configurations

A **build configuration** is a named set of compiler settings. With a single-configuration generator like `Ninja`, CMake picks one through the `CMAKE_BUILD_TYPE` variable, and each configuration gets its own build folder.

CMake itself defines four standard build types. You can invent your own, but these are the ones every CMake user knows. With `clang` (our preferred compiler), they add these `clang` flags:

- **Debug**: `-g`. Full debug information, no optimization. The debugger shows every variable, and every line of code runs in the order you wrote it.
- **Release**: `-O3 -DNDEBUG`. Heavy optimization, no debug information.
- **RelWithDebInfo**: `-O2 -g -DNDEBUG`. Optimized, but with debug information, so crash stack traces still make sense.
- **MinSizeRel**: `-Os -DNDEBUG`. Optimized for a small binary.

The `-DNDEBUG` part is easy to overlook and it matters a lot. `NDEBUG` is the macro that switches off the standard `assert()`. In every configuration _except_ **Debug**, your asserts vanish.

## What Qt Creator gives you

Qt Creator offers **five** build configurations: the four CMake ones above (it calls them `Debug`, `Release`, `RelWithDebInfo` (Release with Debug Information) and `MinSizeRel` (Minimum Size Release), plus its own `Profile`.

`Profile` is Qt Creator's optimized build with debug information, set up for profiling and for chasing bugs that only appear with optimization turned on. Select it and look at its Build type field to see which CMake build type it passes.

When you created `LoanCalc`, the wizard only made `Debug` and `Release`. Those are the two you see when you click the monitor icon above the Run button (bottom left of Qt Creator). That selector lists only the configurations your project actually has.

To add another one, go to Projects mode (**Ctrl+5**, or **Cmd+5** on macOS), select **Build Settings** tab for your selected kit, click Add dropdown on the **Active Build Configuration:** line at the very top, and pick `Profile`, or `RelWithDebInfo` or `MiniSizeRel`. It then shows up in the monitor icon's list too. We will later work with the **Profile** configuration, where I'll mention "add Profile configuration" - you can come back here and to read how.

![Qt Creator: Projects > Build Settings > Add Configuration](images/qt-creator-project-build-settings.png)

Each configuration's Build type field shows its CMAKE_BUILD_TYPE, and the Build directory field shows where it builds. Switching configuration is cheap: each one keeps its own folder, so nothing gets rebuilt from scratch.

### Seeing the actual flags

Don't take my word for the flags. On the **Build Settings** page, under **CMake**, select **Current Configuration**, tick **Advanced**, and type `CMAKE_CXX_FLAGS` in the filter box. You'll see `CMAKE_CXX_FLAGS_DEBUG`, `CMAKE_CXX_FLAGS_RELEASE` and the rest, with their values.

![Qt Creator: Build Settings > Current Configuration with build flags for compiler](images/qt-creator-build-flags.png)

You may also spot `-DQT_QML_DEBUG` in `CMAKE_CXX_FLAGS_INIT`. Qt Creator adds that so QML apps can be debugged. We don't use QML, so it has no effect on us.

### Q_ASSERT and QT_NO_DEBUG

Qt has its own assert macro - `Q_ASSERT(condition)`. If the condition is false, it prints a message with the file and line number and aborts the program. There's also `Q_ASSERT_X(condition, where, what)`, which lets you add your own explanation.

`Q_ASSERT` doesn't look at `NDEBUG`. It's switched off by a different macro, `QT_NO_DEBUG`. Qt's CMake package defines `QT_NO_DEBUG` for you in every configuration except Debug. So in practice the two behave the same way: on in Debug, gone in Release, RelWithDebInfo and MinSizeRel.

We'll see both macros in action in a minute. First, let's stop hard-coding the loan.

---

## Reading command-line arguments

Every Qt console app can get its arguments from `QCoreApplication::arguments()`. It returns a `QStringList`, Qt's list of `QString`s (QString is equivalent to `std::string` and `QStringList` is equivalent to `std::vector<QString>`):

- Element 0 is the program's path.
- The rest are the arguments, already converted from your platform's encoding into proper Unicode strings.

That second point is why we use it instead of raw `argv`. On Windows, `argv` uses the system's legacy code page, and anything outside it gets mangled. `arguments()` handles that for us.

For `LoanCalc` we'll accept:

```text
loancalc <principal> <annual-rate-%> <months> [first-due-date]
```

This is simple enough to parse by hand - for simplicity, we assume the order above and first-due date to be optional (so 4 or 5 args). For anything with options and arguments, Qt has `QCommandLineParser`, which we'll use properly in Lesson 14.

> [!Note]
> In practice I wouldn't impose this order on command line args - that's bad coding practice! Instead, I'd use options & arguments like `-p <principle> -r <rate> -m <months> [-d first_due_date]`, so I can pass in the args (option + argument) in any order - the option (`-p -r -m`) tells me which argument (`<principle> or <rate> or <months>`) it is. But for this project we'll take the simpler route and hard-code the order of arguments (& won't use any options) - no sweat 😅.

### Copy the LoanCalc project

From your File Manager application (Dolphin/File Explorer/Finder etc.) create a copy of the `${SRC_ROOT}/lesson-04/LoanCalc`  to `${SRC_ROOT}/lesson-05/LoanCalc`.

Switch back to Qt Creator:
* If you have any project open, click anywhere in the blank area of the **Projects** view and choose **Close All Projects and Editors** to close all open projects.
* Select **File > Open Project...**, navigate to the `${SRC_ROOT}/lesson-05/LoanCalc` folder location and select the `CMakeList.txt` file.
* This will open the `LoanCalc` as a project in Qt Creator **with errors** (shows a yellow triangle next to the newly opened project)

To fix it, run the following steps:

* Right click on the **LoanCalc** project name in the **Project View** tab and select **Clear CMake Configuration**
* Right click on the **LoanCalc** project name in the **Project View** tab _again_ and this time select **Run CMake**
* The yellow triangle should dissappear!

**All the following instructions apply to the `${SRC_ROOT}/lesson-05/LoanCalc` project.

### cliargs.h and cliargs.cpp

Add two new files to the project folder.

**`cliargs.h`**:

```cpp
#pragma once

#include "amortization.h"

#include <QStringList>
#include <optional>
#include <string>

namespace loancalc {

// The outcome of reading the command line: valid terms, or a reason why not.
struct ParsedArguments {
    std::optional<LoanTerms> terms;
    std::string error;
};

// Reads: <principal> <annual-rate-%> <months> [first-due-date]
// args is QCoreApplication::arguments(), so args[0] is the program itself.
ParsedArguments parseArguments(const QStringList &args);

// Usage text for --help and for error messages.
std::string usageText();

} // namespace loancalc
```

**`cliargs.cpp`**:

```cpp
#include "cliargs.h"

#include <QDate>

#include <cmath>
#include <format>
#include <utility>

namespace loancalc {

namespace {

// Sanity limits. Anything outside these is almost certainly a typo.
// NOTE: since C++14, you can use ' as the thousands separator for long numbers
constexpr double maxPrincipal = 1'000'000'000'000.0;
constexpr double maxAnnualRatePercent = 100.0;
constexpr int maxMonths = 600; // 50 years

ParsedArguments failure(std::string message)
{
    return ParsedArguments{std::nullopt, std::move(message)};
}

} // namespace

std::string usageText()
{
    return "Usage:   loancalc <principal> <annual-rate-%> <months> [first-due-date]\n"
           "Example: loancalc 500000 8.5 24 2027-01-31";
}

ParsedArguments parseArguments(const QStringList &args)
{
    // args[0] is the program path, so we expect 4 or 5 entries in total.
    if (args.size() < 4 || args.size() > 5) {
        return failure(std::format("expected 3 or 4 arguments, got {}", args.size() - 1));
    }

    // toDouble() and toInt() always use the C locale, which expects all floats
    // to use US/UK convention, like 8.5 even if you are using some other locale.
    bool ok = false;
    const double principal = args.at(1).toDouble(&ok);
    if (!ok || !std::isfinite(principal) || principal <= 0.0 || principal > maxPrincipal) {
        return failure(std::format("principal must be a positive amount, got '{}'",
            args.at(1).toStdString()));
    }

    const double rate = args.at(2).toDouble(&ok);
    if (!ok || !std::isfinite(rate) || rate < 0.0 || rate > maxAnnualRatePercent) {
        return failure(std::format("annual rate must be between 0 and {}, got '{}'",
            maxAnnualRatePercent, args.at(2).toStdString()));
    }

    const int months = args.at(3).toInt(&ok);
    if (!ok || months < 1 || months > maxMonths) {
        return failure(std::format("months must be between 1 and {}, got '{}'",
            maxMonths, args.at(3).toStdString()));
    }

    // Without a date, the first payment falls due a month from today.
    QDate firstDueDate = QDate::currentDate().addMonths(1);
    if (args.size() == 5) {
        // user entered a first-due-date arg
        // we expect dates in ISO format YYYY-MM-DD
        firstDueDate = QDate::fromString(args.at(4), Qt::ISODate);
        if (!firstDueDate.isValid()) {
            return failure(std::format("first due date must look like 2027-01-31, got '{}'",
                args.at(4).toStdString()));
        }
    }

    const LoanTerms terms{
        .principal = toMinorUnits(principal),
        .annualRatePercent = rate,
        .months = months,
        .firstDueDate = firstDueDate,
    };
    return ParsedArguments{terms, {}};
}

} // namespace loancalc
```

A few Qt details worth pointing out:

- `QString::toDouble(&ok)` and `toInt(&ok)` report success through a *bool* instead of throwing an exception. Check `ok` every time; on failure the return value is just 0. They also always use the C locale, so `8,5` is rejected. Locale-aware parsing is Lesson 25.
- `toDouble()` happily accepts `nan` and `inf`. That's why we check `std::isfinite()`. Try removing that check and running `loancalc nan 8.5 24`.
- `QDate::fromString(text, Qt::ISODate)` returns an *invalid* date, rather than throwing, when the text isn't a real date. February 30 is rejected, so `isValid()` is all we need.

### The new main.cpp

Replace **`main.cpp`** with the following:

```cpp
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
    return "neither NDEBUG nor QT_NO_DEBUG defined: assert() and Q_ASSERT are on";
#endif
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName("LoanCalc");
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
```

Errors go to standard error with `std::println(stderr, ...)`, and the program returns `EXIT_FAILURE`. That way scripts can tell a failed run from a good one.

`QStringLiteral("--help")` builds the `QString` at compile time. Lesson 11 explains why that's a good habit; for now, read it as "a `QString` constant".

### CMakeLists.txt changes

Two edits. In `project()`, bump the version:

```cmake
project(LoanCalc
    VERSION 0.2.0
    DESCRIPTION "Loan repayment schedule calculator with cmdline args"
    LANGUAGES CXX
)
```

And add the new pair of files to `qt_add_executable`:

```cmake
qt_add_executable(loancalc
    main.cpp
    money.h money.cpp
    amortization.h amortization.cpp
    schedulereport.h schedulereport.cpp
    cliargs.h cliargs.cpp
)
```

Save. Qt Creator re-runs CMake.

---

## Passing arguments from Qt Creator

Run the program now (**Ctrl+R**, or **Cmd+R** on macOS) and you'll get the help text:

```text
loancalc: expected 3 or 4 arguments, got 0
Usage:   loancalc <principal> <annual-rate-%> <months> [first-due-date]
Example: loancalc 500000 8.5 24 2027-01-31
```

Application Output also says the process exited with code 1. Good: that's our `EXIT_FAILURE`.

To pass arguments:

1. Go to **Projects** mode and select **Run Settings** under your kit.
2. In **Command line arguments**, type `500000 8.5 24 2027-01-31`.
3. Run again (Press **Ctrl+R** or **Cmd+R** [on Mac])

[Qt Creator: Project > Run Settings > Specifying Command Line Args](images/qt-creator-run-settings.png)

A few other fields on the **Projects > Run Settings** page you'll use later:

- **Working directory**: the folder the program starts in. It matters once we read files with relative paths.
- **Run in terminal**: runs the program in a real terminal instead of the Application Output pane. You need it when a program reads from the keyboard.
- **Environment**: extra environment variables for the run. Lesson 15 uses this to switch logging categories on and off.

These settings are saved per run configuration in `CMakeLists.txt.user`, so they survive restarts.

Try a few broken inputs to check our validation: `500000 8,5 24`, `abc 8.5 24`, `500000 8.5 24 2027-02-30`. Each one should give a clear error and exit code 1.

> [!Tip]
> Instead of specifying the run arguments on the **Projects > Run Settings** page, you could run the program in the **Terminal Pane** inside Qt Creator
> * Click the **Terminal** tab along the bottom of the Qt Creator window to open the default shell (`bash` or `zsh` on Mac/Linux & `cmd` or `PowerShell` on Windows)
> * Notice that the terminal will open in the folder of the open project
> * Enter your program command like this (`$>` is command prompt - don't type it!)
>   $> `./build/Qt_6_12_1_Clang_6_12_1_Debug/loancalc` your command line args


### Debug vs Release, side by side

Set the arguments to just `--version` and run it in **Debug**:

```text
LoanCalc 0.2.0
neither NDEBUG nor QT_NO_DEBUG defined: assert() and Q_ASSERT are on
```

Now switch to **Release** with the monitor icon and run again. The arguments are per run configuration, so they carry across:

```text
LoanCalc 0.2.0
NDEBUG and QT_NO_DEBUG defined: assert() and Q_ASSERT are off
```

![Qt Creator: Application Output showing the --version line for the Release build](images/qt-creator-app-output-with-version.png)

That's the whole difference that matters for correctness: in Release, your asserts aren't there. Keep that in mind for the next section. Switch back to **Debug**.

---

## Making the bug loud

Our five-cent bug is silent. The program prints a wrong number and exits happily. Let's change that by writing down what must be true when `buildSchedule` finishes: the loan is fully repaid.

In **`amortization.cpp`**, add an include near the top:

```cpp
#include <QtGlobal>
```

Then add one line at the end of `buildSchedule`, just before `return schedule;`:

```cpp
    Q_ASSERT(balance == 0);
    return schedule;
```

Put the loan arguments back (`500000 8.5 24 2027-01-31`) and run in **Debug**. No schedule is printed this time. Instead you get something like this in the **Application Output pane** (your path and line number will differ):

```text
ASSERT: "balance == 0" in file /home/you/dev/qt-series/LoanCalc/amortization.cpp, line 66
```

and the process ends abnormally.

Now run with the same arguments in **Release** mode. The assert is compiled out, and you get the schedule with -0.05 at the bottom, as if nothing were wrong.

This is the classic trade-off. Asserts catch broken assumptions while you develop, and cost nothing in Release. But they're not error handling: anything that can go wrong because of user input, like a bad argument, needs a real check that stays in every build. That's why `parseArguments` returns errors instead of asserting.

Back to **Debug**. Time to find the bug.

---

## Debugging LoanCalc

Qt Creator talks to a command-line debugger behind the scenes: **GDB** on Linux, **LLDB** on Windows (from llvm-mingw) and macOS (from Xcode). You chose these in Lesson 3. Everything below works the same with both; I'll tell you where they differ. 

### Debugger shortcuts

Here are the ones we'll use. Every one of them is also in the **Debug** menu.

- **Start debugging**: **F5** on Linux and Windows, **Cmd+Y** on macOS
- **Continue** (when paused): same key as start
- **Step over** (run the current line, don't go into calls): **F10**, or **Cmd+Shift+O** on macOS
- **Step into** (go into the function called on this line): **F11**, or **Cmd+Shift+I** on macOS
- **Step out** (finish this function, return to the caller): **Shift+F11**, or **Cmd+Shift+T** on macOS
- **Stop debugging**: **Shift+F5** on Linux and Windows, or the red square button on the Debugger toolbar on every OS
- **Toggle a breakpoint**: click in the margin to the left of the line number

### Stop where the assert fires

Open `amortization.cpp` and click in the margin next to the `Q_ASSERT(balance == 0);` line. A red dot appears.

![Qt Creator: Adding breakpoint](images/qt-creator-breakpoint.png)

Ensure that you have selected **Debug** mode. Press **F5** (**Cmd+Y** on macOS). Qt Creator builds if needed, switches to _debugging_ mode, and stops on that line. The yellow arrow shows the line that's *about* to run.

![Qt Creator: Debugging Session](images/qt-creator-debugging-session.png)

Look at the **Locals** view on the right. You'll see:

- `balance` is **-5**. That's minus five minor units, our -0.05.
- `payment` is **2272784**, the monthly payment of 22727.84.
- `schedule` is a `std::vector<Installment>` with 24 elements. Expand it, then expand element 23 (the last row) to see its fields.
- `terms` shows the loan as passed in, including `firstDueDate` displayed as a readable date.

The readable `QDate` and `std::vector` values come from Qt Creator's **debugging helpers**, small scripts that teach GDB and LLDB how Qt and standard library types are laid out. Without them you'd be staring at raw pointers.

> [!Note]
> **On Linux and macOS:** if you run under the debugger *without* this breakpoint, the debugger also stops by itself when the assert aborts the program. Qt Creator reports a `SIGABRT` signal, and the **Stack** view shows the chain of calls. Double-click the `buildSchedule` frame in that list to jump straight to the assert with all its local variables. On Windows the program may simply exit instead, so the breakpoint approach is the one to remember.

### The call stack

While you're stopped, look at the **Stack** view (usually at the bottom of Debug mode). It lists the chain of calls that got us here, newest at the top:

```text
loancalc::buildSchedule   amortization.cpp
main                      main.cpp
```

Double-click the `main` row. The editor jumps to the line in `main.cpp` that called `buildSchedule`, and Locals now shows `main`'s variables, such as `parsed` and `args`. Expand `args` and you'll see your command-line arguments as readable strings.

Double-click the `loancalc::buildSchedule` row to go back to breakpoint line.

### A conditional breakpoint

We know the balance ends at -5. Let's catch the moment it goes wrong. It's probably the last month, so stopping on every one of 24 iterations would be tedious. A **conditional breakpoint** only stops when an expression is true.

1. Remove the breakpoint on the `Q_ASSERT` line (click the red dot).
2. In the loop, click in the margin next to `balance -= row.principal;`.
3. Right-click the new red dot and choose **Edit Breakpoint...**.
4. In **Condition**, type `n == terms.months` and click **OK**.

![Qt Creator: Conditional Breakpoint Editor](images/qt-creator-conditional-breakpoint.png)

The same dialog has an **Ignore count** field, which skips the first N hits. Handy when you know a problem shows up on, say, the 1,000th call.

Stop the current session (**Shift+F5**, or the red square button on macOS) and start a new one with **F5** (**Cmd+Y**). It stops once, at month 24 (**Tip:**: check the **Locals Pane**, it should show `n==24`).

### Watching expressions

Locals shows variables. The **Expressions** view shows anything you can write in C++ that the debugger can evaluate.

Right-click in the **Expressions** view and choose **Add New Expression Evaluator...**, then type `balance - row.principal`. Add a second one: `row.principal + row.interest`.

A quicker way: select some text in the editor, such as `balance`, right-click it, and choose **Add Expression Evaluator for "balance"**.

![Qt Creator: Debugging Session > With Expressions set](images/qt-creator-debugging-session-with-expressions.png)

Here's what we see at month 24, before the subtraction runs:

- `balance` is **2256793** (22567.93 still owed).
- `row.principal` is **2256798** (22567.98 about to be paid off).
- `balance - row.principal` is **-5**.

There it is. The last payment's principal part is five units bigger than what's still owed.

Press **F10** (**Cmd+Shift+O**) to step over the subtraction. `balance` turns into -5 in Locals and is highlighted, because Qt Creator marks values that changed during the last step.

### Stepping into the cause

So the fixed payment is slightly too big. Where does it come from? We need to stop *before* `payment` is calculated, which means a new breakpoint:

1. Remove the conditional breakpoint.
2. Put a plain breakpoint on `const Amount payment = monthlyPayment(terms);` in `buildSchedule`.
3. Stop and restart debugging. It stops on that line.
4. Press **F11** (**Cmd+Shift+I** on macOS) to step *into* `monthlyPayment`.
5. Press **F10** (**Cmd+Shift+O**) a few times until the yellow arrow reaches the `return` line.

Now look at the local `payment` in Locals: it's a `double`, roughly **2272783.744**. The `return` line rounds it to **2272784**.

So the true monthly payment is about 22727.837 and we charge 22727.84. Every month the borrower pays a fraction of a cent too much, and that extra goes towards principal. Twenty-four months of that, plus rounding on each month's interest, adds up to five cents.

Press **Shift+F11** (**Cmd+Shift+T** on macOS) to step *out* back into `buildSchedule`. Then stop debugging.

Rounding the other way doesn't help, by the way. Try a 20-year home loan with arguments `2500000 9.25 240 2027-01-05` in Release. Here the exact payment is slightly *above* the rounded one, so the borrower underpays and the schedule ends with **0.54** still owed. Any fixed, rounded payment leaves a small difference somewhere.

---

## The fix

Real lenders handle this the same way: the **last installment** settles whatever is left, so it's a few cents different from the others.

In **`amortization.cpp`**, change the loop body in `buildSchedule`. The new lines are the `if` block and its comment:

```cpp
    for (int n = 1; n <= terms.months; ++n) {
        Installment row;
        row.number = n;
        // Always count from the first date, so a loan starting on the 31st
        // goes Jan 31, Feb 28, Mar 31 instead of drifting to the 28th.
        row.dueDate = terms.firstDueDate.addMonths(n - 1);
        row.interest = static_cast<Amount>(std::llround(static_cast<double>(balance) * rate));
        row.principal = payment - row.interest;

        // The payment was rounded, so the last row never lands exactly on
        // zero. Let the final installment clear whatever is left.
        if (n == terms.months || row.principal > balance) {
            row.principal = balance;
        }

        row.payment = row.interest + row.principal;
        balance -= row.principal;
        row.closingBalance = balance;
        schedule.push_back(row);
    }

    Q_ASSERT(balance == 0);
    return schedule;
```

The `row.principal > balance` part guards against paying off more than is owed in any month, not only the last one.

Run in **Debug** with `500000 8.5 24 2027-01-31`. No assert, and the last two rows now read:

```text
 23  2028-11-30      22727.84        318.59      22409.25        22567.93
 24  2028-12-31      22727.79        159.86      22567.93            0.00
-------------------------------------------------------------------------
Total paid 545468.11, of which interest 45468.11
```

The final payment is 22727.79 instead of 22727.84, and the balance is exactly zero. Total paid minus interest is exactly the 500,000.00 we borrowed.

Try the home loan arguments too. The last payment comes out at 22897.21, slightly *more* than the usual 22896.67, to settle the 0.54.

Keep the `Q_ASSERT`. It now documents a rule of the code ("a schedule always ends at zero") and will shout if a future change breaks it.

---

## Debugging an optimized build

Most of the time you debug in Debug. But some bugs only appear with optimization on, often because of undefined behaviour that the optimizer exploits. For those, use **Profile** (RelWithDebInfo).

Switch to **Profile**, put a breakpoint inside the `buildSchedule` loop, and debug. You'll notice:

- Some variables show as `<optimized out>` in Locals. The compiler kept them in registers, merged them, or removed them entirely.
- Stepping jumps around oddly, because the optimizer reordered and inlined code.
- `Q_ASSERT` does nothing, since `QT_NO_DEBUG` is defined.

It's harder going, but you can still see the call stack and most values. Plain **Release** has no debug information at all, so the debugger can show you very little. Switch back to **Debug** when you're done.

[SCREENSHOT 8: Debug mode on the Profile configuration, with Locals showing a variable as <optimized out>]

---

## Troubleshooting

**The breakpoint is hollow or has a warning icon, and the debugger never stops there.**
You're probably on Release, which has no debug information, or the line has no code on it (a blank line or a closing brace). Switch to Debug, or move the breakpoint to a line with a statement.

**Locals shows raw memory instead of readable `QString`, `QDate` or `std::vector` values.**
The debugging helpers didn't load. Check **Preferences > Debugger > Locals & Expressions** (on macOS, **Qt Creator > Settings > Debugger**) and make sure **Use Debugging Helper** is ticked. Also check your kit's debugger has no warning icon (Lesson 3).

**On macOS, the debugger asks for a password every time.**
macOS wants permission for LLDB to attach to processes. Allow it in the **Developer Tools Access** dialog, or enable Developer Mode once with `sudo DevToolsSecurity -enable` in Terminal.

**The arguments I typed aren't used.**
Arguments belong to a run configuration, under **Projects > Run**. Check you edited the one for your current kit.

**Error messages and normal output appear in a strange order.**
Standard output and standard error are separate streams, buffered separately. Application Output shows them as they arrive, which isn't always the order the code wrote them. Error text is shown in red, which helps tell them apart.

---

## What's next

LoanCalc now reads its input, refuses bad input, and produces correct schedules. You've used build configurations, asserts and the debugger on a real bug.

But all our code still lives in one flat folder, and the only way we know it works is by running it and reading the output. In **Lesson 6** we split LoanCalc into a static library and a small executable, add unit tests with Qt Test and CTest, and set up the folder layout our two big projects will use for the rest of the series. One of those tests is going to fail the first time we run it. On purpose? You'll see.

See you there.

