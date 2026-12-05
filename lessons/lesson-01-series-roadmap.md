# Qt 6 Core and Modern C++, Lesson 1: Welcome Aboard (and Where We're Headed)

*Part 1: Environment and Tooling · Lesson 1 of 44*

Hey there, and welcome to the series!

If you write C++ for a living (or for fun) and keep hearing about Qt but have never actually used it, this series is for you. We're going to learn Qt/C++ 6 the practical way: by building real programs, side by side with the C++ standard library you already know.

This first lesson has no code. Grab a coffee (or two or three ☕☕☕!) - this lesson is long, but I promise, not boring. We'll cover what Qt Core actually is, what we're going to build, and how the whole series fits together. From Lesson 2 onward, it's hands on the keyboard.

---

## Who this series is for

You'll get the most out of this if:

- You're comfortable with C++ classes, inheritance, templates, smart pointers, streams and file I/O.
- You've seen some C++20 or C++23 (ranges, `std::format`, concepts) even if you don't use them regularly.
- You've never touched Qt, or you've only poked at it.
- You've never written a `CMakeLists.txt` from scratch, or you copy-paste them and hope for the best.

I won't explain what a class is or how virtual functions work. I *will* explain every Qt class we use, every CMake line we write, and every tool setting we touch.

---

## So what is Qt, really?

Qt (pronounced "cute", not _cutie_!) is a cross-platform C++ framework. Most people know it for desktop GUIs. But underneath the widgets sits a big, solid set of non-GUI libraries, and that's what this series is about.

Qt is split into **modules**. A module is a separate library you link against only when you need it. Here are the ones we'll use:

- **Qt Core**: the foundation. Strings, containers, dates and times, files, streams, settings, the event loop, signals and slots, threads, JSON, and a lot more.
- **Qt SQL**: database access. We'll use SQLite, which needs no server.
- **Qt XML** (plus the XML stream classes in Core): reading and writing XML.
- **Qt Network**: HTTP clients, TCP and UDP sockets.
- **Qt HTTP Server**: a small embedded web server.
- **Qt Concurrent**: high-level multithreading helpers.
- **Qt Test**: Qt's unit testing framework.

We're deliberately skipping Qt Widgets and Qt Quick (QML). GUI work gets its own series later. Everything we build here runs in a terminal.

---

## Qt vs the STL: friends, not rivals

Here's a question you'll probably ask by Lesson 5: _"Why does Qt have its own string, its own list, its own date class? The standard library already has those!"_

Fair question. Short answer: Qt predates most of modern C++. When Qt started in the 1990s, the STL was patchy across compilers, so Qt built its own. Over the years those classes picked up features the standard still doesn't have, like built-in Unicode handling in `QString` and time zone support in `QDateTime` long before `std::chrono` caught up.

Today the two live together happily. You can (and we will) mix them in the same file:

- Qt containers work with STL algorithms and C++20 ranges.
- `QString` converts to and from `std::string` in one call.
- We'll print with `std::println` instead of `qDebug()` or `std::cout` most of the time.

In every lesson, the Qt class comes first, then we look at its closest standard library equivalent. You'll come away knowing when to reach for which. Sometimes the answer is "use the STL one". I'll say so when it is.

---

## What we're building

Toy examples are fine for checking that a compiler works. They're terrible for learning how a framework holds up in a real codebase. So after the first few setup lessons, everything we write feeds into one of two running projects.

### Project 1: A personal finance ledger

A command-line app that tracks your money. You'll import bank statements from CSV files, categorize transactions, store everything in a SQLite database, and print reports.

Along the way we'll handle:

- Reading and writing files, both text and binary.
- Parsing CSV exports with messy rows.
- Locale-aware amounts and dates (is `1.234,50` one thousand or one point two?).
- Settings and config files.
- A proper data-access layer with unit tests.

### Project 2: A feed and market-data aggregator

A long-running service that pulls RSS feeds and JSON price data from the web, merges them, and serves the result over a small local HTTP API.

This one is where we get into:

- XML and JSON parsing.
- HTTP requests, timeouts and retries.
- TCP and UDP sockets.
- Threads, thread pools and safe cross-thread communication.
- Logging that's actually useful when something breaks at 3 AM.

Both projects grow lesson by lesson. By the end you'll have two medium-sized codebases with a sensible folder layout, unit tests, and a CMake build that works on Linux, Windows and macOS.

---

## The roadmap: 9 parts, 44 lessons

Here's the full map. Don't worry about memorizing it. Each lesson tells you what it builds on.

### Part 1: Environment and tooling

1. **Welcome aboard** (you're here)
2. **Installing the tools**: Qt 6, clang, CMake and Ninja on Linux, Windows 11 and macOS
3. **Configuring Qt Creator**: kits, compilers, debuggers, and a smoke test
4. **Your first CMake project**: every line of `CMakeLists.txt`, explained
5. **Builds and debugging**: Debug vs Release, breakpoints, command-line arguments
6. **Project layout**: a library plus an executable, unit tests with Qt Test

### Part 2: Qt Core foundations

7. **QObject and the object model**: parent-child ownership vs smart pointers
8. **Signals and slots**: modern `connect` syntax, lambdas, vs `std::function`
9. **The event loop**: `QCoreApplication`, `QTimer`, and why console apps need one
10. **The meta-object system**: `Q_PROPERTY`, `Q_ENUM`, `QVariant` vs `std::variant` and `std::any`

### Part 3: Text and output

11. **QString in depth**: vs `std::string`, UTF-16, implicit sharing
12. **String operations**: splitting, searching, `QStringView`, `QByteArray`, `.arg()` vs `std::format`
13. **Regular expressions**: `QRegularExpression` vs `std::regex` on real log files
14. **Console I/O**: `QTextStream` vs `std::print`, and `QCommandLineParser` for proper CLI tools
15. **Qt logging**: `qDebug`, `qInfo`, `qWarning`, logging categories, message handlers
16. **Real-world logging with spdlog**: multiple sinks, a format per sink, log levels, and routing Qt's messages into spdlog

### Part 4: Data types and containers

17. **Sequential containers**: `QList`, `QStringList` vs `std::vector`
18. **Associative containers**: `QMap`, `QHash`, `QSet` vs `std::map`, `std::unordered_map`, `std::set`
19. **Algorithms and ranges**: STL algorithms and C++20 ranges on Qt containers
20. **Dates and times**: `QDate`, `QTime`, `QDateTime`, `QTimeZone` vs `std::chrono`
21. **Random numbers and UUIDs**: `QRandomGenerator` vs `<random>`, plus `QUuid`

### Part 5: Files and locale (ledger project)

22. **File I/O basics**: `QFile` open modes, reading and writing text and binary files, error handling, vs `std::fstream`
23. **Files and directories**: `QDir`, `QFileInfo`, `QStandardPaths` vs `std::filesystem`
24. **Binary and text streams**: `QDataStream`, `QTextStream`, versioned file formats
25. **Locale-aware I/O**: `QLocale` for numbers, currency and dates, in and out
26. **CSV handling**: importing bank statements with a proven CSV library
27. **Settings and configuration**: `QSettings` and INI files

### Part 6: Structured data

28. **JSON**: `QJsonDocument` and friends vs nlohmann/json
29. **Reading XML**: streaming large feeds with `QXmlStreamReader`
30. **Writing XML and the DOM**: `QXmlStreamWriter` vs `QDomDocument`

### Part 7: Databases (ledger project)

31. **Qt SQL with SQLite**: `QSqlDatabase`, connections, CMake and driver setup
32. **Queries**: `QSqlQuery`, prepared statements, error handling
33. **Transactions and schema migrations**
34. **A repository layer**: clean data access with tests, and the finished ledger

### Part 8: Networking (aggregator project)

35. **HTTP clients**: `QNetworkAccessManager`, requests, replies, timeouts
36. **REST APIs**: JSON APIs, headers, auth tokens, retries
37. **TCP and UDP sockets**: a small line-based protocol
38. **A local HTTP server** with `QHttpServer`

### Part 9: Concurrency and wrap-up

39. **Thread basics**: `QThread` vs `std::thread` and `std::jthread`, the worker-object pattern
40. **Thread-safe communication**: cross-thread signals, `QMutex`, atomics vs their `std` cousins
41. **High-level concurrency**: `QtConcurrent`, `QFuture`, `QThreadPool` vs `std::async`
42. **Processes and file watching**: `QProcess` and `QFileSystemWatcher`
43. **Internationalization**: `tr()`, translation files, switching locales
44. **Capstone and deployment**: finishing the aggregator, packaging, CMake install rules

---

## The toolchain we'll use

Same tools on every platform, as far as possible. That way a screenshot from my Linux box looks almost identical to yours on Windows.

- **Qt 6.12**, installed with Qt's online installer on every OS. Qt 6.12 is a Long-Term Support (LTS) release, which means it gets bug fixes for years, so it won't go stale halfway through the series.
- **Qt Creator** as our IDE. It knows Qt and CMake inside out.
- **clang++** as our compiler, in C++23 mode, on every OS.
- **CMake** as the build system generator. CMake doesn't compile anything itself; it writes the build files that another tool runs.
- **Ninja** as that other tool. It's a small, very fast build runner that CMake drives for us.

A few platform notes, because _"clang everywhere"_ means slightly different things on each OS:

- **Linux**: we use your distro's clang. My main machine runs **Manjaro KDE**, so that's the platform you'll see in screenshots. Lesson 2 also covers Debian, Ubuntu and Fedora.
- **Windows 11**: we use Qt's **llvm-mingw** kit. It's a clang-based toolchain that Qt's installer downloads for you. No Visual Studio, no multi-gigabyte Microsoft download.
- **macOS**: we use Apple's clang, which comes with Xcode.

### About `std::print`

I'll use `std::print` and `std::println` (C++23) for console output throughout. They're cleaner than `std::cout` and much nicer than Qt's `.arg()` chains for everyday output.

Whether `std::print` compiles depends on your **standard library**, not just your compiler. Lesson 2 checks this on every OS. Whenever we hit something that might not build on the Windows llvm-mingw kit, you'll see a box like this:

> **Windows heads-up:** what might break, why, and the workaround.

---

## How to follow along

A few conventions so we're all on the same page:

- **Code-along style.** I'll build each program step by step. Type the code yourself rather than copy-pasting. You'll catch more that way, I promise.
- **Full files, then changes.** New files appear in full. When we change an existing file, I'll show the changed parts and tell you exactly where they go.
- **Screenshots.** In the setup lessons you'll see Qt Creator screenshots wherever a dialog matters.
- **Paths.** I write Linux paths like `~/Qt`. Windows and macOS equivalents appear whenever they differ.
- **Versions.** Exact versions are given in Lesson 2, with links to where they come from. If you're reading this months later, newer patch releases (6.12.2, 6.12.3 and so on) are fine.

---

## Coming up next

In **Lesson 2**, we install everything: Qt 6.12, Qt Creator, clang, CMake and Ninja on Manjaro, Debian and Ubuntu, Fedora, Windows 11 and macOS. We'll also check that your standard library actually supports `std::print` before we rely on it.

See you there.
