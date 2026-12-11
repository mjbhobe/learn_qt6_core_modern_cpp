# Qt 6 Core and Modern C++, Lesson 7: QObject, Ownership and Object Trees

*Part 2: Qt Core Foundations · Lesson 7 of 44*

Part 1 was all about tools. We can build, debug and test a CMake project on every OS, and `LoanCalc` proved it. Now we get into Qt itself.

Almost everything interesting in Qt Core sits on one class: `QObject`. Signals and slots, timers, the event loop, properties, networking, threads. All of it assumes you're working with `QObject`s. 

In this lesson we'll:

- Look at what `QObject` is for, and when a class should *not* be one,
- Start a new project, **MarketWatch**, that we'll grow through all four lessons of Part 2,
- Build our first `QObject` subclasses, with the `Q_OBJECT` macro,
- Organize them in a **parent-child tree** and let Qt handle the deleting,
- Compare that ownership model with `std::unique_ptr`, `std::shared_ptr` and `std::weak_ptr`,
- And, prove the ownership rules with unit tests.

---

## What we're building in Part 2

Remember the second running project from Lesson 1, the feed and market-data aggregator? Its heart is an engine that pulls prices from several sources, keeps the latest price per instrument, raises alerts, and copes when a source goes down. That engine is pure Qt Core, so we can build it right now, before we know anything about networking.

That's **MarketWatch**. Over Lessons 7 to 10 it grows like this:

- **Lesson 7**: quote sources owned by a session, in a `QObject` tree.
- **Lesson 8**: sources announce new prices with **signals**; a price book and price alerts react through **slots**.
- **Lesson 9**: an **event loop** and **timers** poll each source at its own pace, and back off when a source fails.
- **Lesson 10**: the **meta-object system** lets us inspect the whole running session and configure it by property name.

Where do the prices come from? For now, from a **replay source**: a recorded "tape" of quotes that it plays back one at a time. Trading systems use the same trick to test strategies against yesterday's market. It lets us build and test the whole engine offline. In Part 8 we'll add a source that fetches live prices over HTTP, and it will plug into the same interface. In Part 6, MarketWatch's core library moves into the aggregator project.

Our tape holds a few seconds of an NSE (National Stock Exchange of India) morning session: four shares (RELIANCE, INFY, TCS, HDFCBANK) and two indices (NIFTY 50 and NIFTY BANK). The prices are invented for illustration. Please don't trade on them.

---

## Two kinds of classes

Before writing any code, here's the most useful idea in this lesson. C++ classes come in two flavours.

**Value types** are defined by their contents. Two `QDate`s holding 4 December 2026 are interchangeable. You copy them, compare them, put them in containers, return them from functions. `std::string`, `QString`, `QDate` and LoanCalc's `Installment` are all value types.

**Identity types** are defined by *which one* they are. A connection to the NSE price feed is not interchangeable with another connection that happens to have the same settings. It has a lifetime, other objects talk to it, and copying it makes no sense. What would a copy of an open network connection even be?

`QObject` is Qt's base class for identity types. And Qt enforces it: **`QObject` can't be copied or moved**. Its copy and move operations are deleted (Qt uses a macro called `Q_DISABLE_COPY_MOVE` for this). You handle `QObject`s through pointers and references, never by value.

So the first design question for any new class is: value or identity?

- A quote (symbol, price, volume, time) is a **value**. It's a plain `struct`, not a `QObject`.
- A quote source has a lifetime, state and listeners. It's an **identity** type, so it derives from `QObject`.

Don't make everything a `QObject`. Each one carries a small overhead (a private data block on the heap, a name, a list of children, connection bookkeeping), and you lose copying. Use it when you need what it offers.

---

## What QObject gives you

Here's the list. We'll cover each item in the next four lessons.

- **Object trees**: every `QObject` can have a parent and children. A parent deletes its children when it's destroyed. That's this lesson.
- **Object names**: `objectName()` and `setObjectName()`, plus `findChild()` and `findChildren()` to look objects up in a tree.
- **Signals and slots**: type-safe notifications between objects that don't know about each other. Lesson 8.
- **Events and timers**: the event loop delivers timer ticks, network data and deferred work to objects. Lesson 9.
- **Run-time type information**: class names, properties, enums and callable methods, readable at run time. Lesson 10.
- **Thread affinity**: every `QObject` belongs to one thread, which decides where its slots run. Part 9.

---

## The Q_OBJECT macro and moc

Every `QObject` subclass we write starts like this:

```cpp
class QuoteSource : public QObject
{
    Q_OBJECT

public:
    explicit QuoteSource(const QString &sourceId, QObject *parent = nullptr);
    // ...
};
```

`Q_OBJECT` declares a handful of extra members: a static `QMetaObject` describing the class, and a few functions that return it. Somebody has to *define* those members, and that somebody is **moc**, the Meta-Object Compiler.

`moc` is a code generator that ships with Qt. It reads your header, finds classes with `Q_OBJECT`, and writes a `moc_<header>.cpp` file full of tables and glue code. The `qt_standard_project_setup()` call in `CMakeLists.txt` turns on CMake's **AUTOMOC**, which runs `moc` for you on every header listed in a target that contains `Q_OBJECT`.

Two habits that keep `moc` happy:

- **Always add `Q_OBJECT`** to a `QObject` subclass, even if you don't think you need it yet. Without it, `qobject_cast`, `findChild<T>()`, signals and the class name all quietly break or refuse to compile.
- **List your headers** in `qt_add_library` or `qt_add_executable`. AUTOMOC only scans the files it knows about.

We'll look at `moc`'s output and read it in Lesson 10. For now, treat it as a black box that makes the `Q_OBJECT` features work.

### The constructor convention

Notice the constructor: `explicit`, with `QObject *parent = nullptr` as the **last** parameter. That's the convention throughout Qt, and should be used in your `QObject` derived (direct or indirect) classes as well:

- the parent is always last, so it reads the same everywhere,
- it defaults to `nullptr`, so a top-level object needs no extra argument,
- `explicit` stops a stray pointer from being converted into a new object by accident.

---

## Set up the project

MarketWatch uses the same layout as the end of Lesson 6: a static core library, a thin app and a tests folder.

```text
MarketWatch/
├── CMakeLists.txt
├── cmake/
│   └── ProjectWarnings.cmake
├── src/
│   ├── core/       marketwatch_core: sources, the session, utilities
│   └── app/        marketwatch: main.cpp and console output
└── tests/
```

Create the folders and copy the warnings module from LoanCalc.

**Linux and macOS:**

```bash
cd ~/dev/qt-series
mkdir -p MarketWatch/cmake MarketWatch/src/core MarketWatch/src/app MarketWatch/tests
cp LoanCalc/cmake/ProjectWarnings.cmake MarketWatch/cmake/
```

**Windows (PowerShell):**

```powershell
cd C:\dev\qt-series
New-Item -ItemType Directory -Force MarketWatch\cmake, MarketWatch\src\core, MarketWatch\src\app, MarketWatch\tests | Out-Null
Copy-Item LoanCalc\cmake\ProjectWarnings.cmake MarketWatch\cmake\
```

We'll write the files first, then open the project in Qt Creator. Create every file in this lesson with your favourite editor, or create empty files now and fill them in from Qt Creator once the project is open. Either works.

### The top-level CMakeLists.txt

Create **`MarketWatch/CMakeLists.txt`**:

```cmake
cmake_minimum_required(VERSION 3.22)

project(MarketWatch
    VERSION 0.1.0
    DESCRIPTION "Market data watcher: the engine room of the aggregator"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MARKETWATCH_BUILD_TESTS "Build the MarketWatch unit tests" ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Test)
qt_standard_project_setup()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ProjectWarnings)

add_subdirectory(src/core)
add_subdirectory(src/app)

if(MARKETWATCH_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
```

Nothing here is new. It's Lesson 6's file with the names changed. The option is called `MARKETWATCH_BUILD_TESTS`, and Qt Core plus Qt Test are the only modules so far.

### src/core/CMakeLists.txt

```cmake
qt_add_library(marketwatch_core STATIC
    price.h price.cpp
    quote.h
    quotesource.h quotesource.cpp
    replaysource.h replaysource.cpp
    sampletapes.h sampletapes.cpp
    marketsession.h marketsession.cpp
    objecttree.h objecttree.cpp
)

target_include_directories(marketwatch_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(marketwatch_core PUBLIC Qt6::Core)

enable_project_warnings(marketwatch_core)
```

### src/app/CMakeLists.txt

```cmake
qt_add_executable(marketwatch
    main.cpp
    consoleticker.h consoleticker.cpp
)

target_link_libraries(marketwatch PRIVATE marketwatch_core)
target_compile_definitions(marketwatch PRIVATE MARKETWATCH_VERSION="${PROJECT_VERSION}")

enable_project_warnings(marketwatch)
```

### tests/CMakeLists.txt

```cmake
function(marketwatch_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE marketwatch_core Qt6::Test)
    enable_project_warnings(${name})

    add_test(NAME ${name} COMMAND ${name})

    if(WIN32)
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()
endfunction()

marketwatch_add_test(tst_marketsession)
```

Same function as Lesson 6, renamed to `marketwatch_add_test`.

---

## Prices and quotes

### price.h and price.cpp

LoanCalc taught us not to keep money in a `double`. Prices are the same. We store them as whole numbers of the smallest unit: paise for share prices, hundredths of a point for index levels.

Create **`src/core/price.h`**:

```cpp
#pragma once

#include <cstdint>
#include <string>

namespace marketwatch {

// Prices are whole numbers of the smallest unit: paise for rupee prices,
// hundredths of a point for index levels. Same reasoning as LoanCalc's
// Amount: no binary rounding surprises when we compare prices.
using Price = std::int64_t;

// Builds a Price from rupees and paise, e.g. price(1252, 40) for 1252.40.
constexpr Price price(std::int64_t units, std::int64_t hundredths)
{
    return units * 100 + hundredths;
}

// "1252.40", "-0.05"
std::string formatPrice(Price value);

} // namespace marketwatch
```

`price(1252, 40)` reads much better in the sample data than `125240`. It's `constexpr`, so the compiler can work it out at compile time.

Create **`src/core/price.cpp`**:

```cpp
#include "price.h"

#include <format>

namespace marketwatch {

std::string formatPrice(Price value)
{
    const char *sign = value < 0 ? "-" : "";
    const Price magnitude = value < 0 ? -value : value;
    return std::format("{}{}.{:02}", sign, magnitude / 100, magnitude % 100);
}

} // namespace marketwatch
```

### quote.h

Here's our value type. Create **`src/core/quote.h`**:

```cpp
#pragma once

#include "price.h"

#include <QDateTime>
#include <QString>

#include <cstdint>

namespace marketwatch {

// One price update for one instrument. A plain value type: copy it,
// compare it, store it in containers. Not a QObject, on purpose.
struct Quote
{
    QString symbol;          // "INFY", "NIFTY 50"
    Price last = 0;          // last traded price
    std::int64_t volume = 0; // shares traded in this update (0 for indices)
    QDateTime timestamp;     // exchange time of the update
};

} // namespace marketwatch
```

Just a `struct`. It copies, it moves, it lives happily in a `std::vector`. No `QObject` in sight.

`QDateTime` is Qt's date-and-time class. We'll give it a full lesson in Lesson 20, including how it compares with `std::chrono`. Today we only create a few and print the time part.

---

## Our first QObject: QuoteSource

`QuoteSource` is the base class for anything that produces quotes. Create **`src/core/quotesource.h`**:

```cpp
#pragma once

#include "quote.h"

#include <QObject>
#include <QString>

#include <optional>

namespace marketwatch {

// Base class for anything that produces quotes: a replayed tape today,
// an HTTP price API in Part 8.
class QuoteSource : public QObject
{
    Q_OBJECT

public:
    explicit QuoteSource(const QString &sourceId, QObject *parent = nullptr);
    ~QuoteSource() override;

    // The id doubles as the QObject's objectName, so findChild() can use it.
    QString sourceId() const;

    // Next quote, or std::nullopt once the source has nothing more to give.
    virtual std::optional<Quote> nextQuote() = 0;
    virtual bool atEnd() const = 0;
};

} // namespace marketwatch
```

And **`src/core/quotesource.cpp`**:

```cpp
#include "quotesource.h"

namespace marketwatch {

QuoteSource::QuoteSource(const QString &sourceId, QObject *parent)
    : QObject(parent)
{
    setObjectName(sourceId);
}

QuoteSource::~QuoteSource() = default;

QString QuoteSource::sourceId() const
{
    return objectName();
}

} // namespace marketwatch
```

A few things to notice.

**The parent goes straight to `QObject`.** `QObject(parent)` in the initializer list is what puts the new object into its parent's tree. That one argument is the whole ownership story, as you'll see in a minute.

**The id is the object name.** Every `QObject` has an `objectName` string. It's empty by default and Qt never uses it for anything important. It's there for *you*: for debugging, for finding objects in a tree, and (in Lesson 10) for configuring them by name. Using it as the source id means we get lookups for free.

**The destructor is `override`.** `QObject`'s destructor is already virtual, so deleting a `ReplaySource` through a `QObject *` or a `QuoteSource *` runs the right destructor. That matters, because a parent deletes its children through `QObject *` pointers.

**`nextQuote()` returns `std::optional<Quote>`.** A pull interface: the caller asks, the source answers, `std::nullopt` means "nothing left". It's simple, and it's what we'll replace in Lesson 8 when we see its limits.

---

## A replay source and its tapes

### replaysource.h and replaysource.cpp

Create **`src/core/replaysource.h`**:

```cpp
#pragma once

#include "quotesource.h"

#include <cstddef>
#include <vector>

namespace marketwatch {

// Replays a recorded "tape" of quotes, one per call. Lets us build and
// test the whole engine offline, long before we touch the network.
class ReplaySource : public QuoteSource
{
    Q_OBJECT

public:
    ReplaySource(const QString &sourceId, std::vector<Quote> tape,
                 QObject *parent = nullptr);

    std::optional<Quote> nextQuote() override;
    bool atEnd() const override;

    qsizetype remaining() const;

private:
    std::vector<Quote> m_tape;
    std::size_t m_next = 0;
};

} // namespace marketwatch
```

And **`src/core/replaysource.cpp`**:

```cpp
#include "replaysource.h"

#include <utility>

namespace marketwatch {

ReplaySource::ReplaySource(const QString &sourceId, std::vector<Quote> tape,
                           QObject *parent)
    : QuoteSource(sourceId, parent)
    , m_tape(std::move(tape))
{
}

std::optional<Quote> ReplaySource::nextQuote()
{
    if (atEnd())
        return std::nullopt;
    return m_tape[m_next++];
}

bool ReplaySource::atEnd() const
{
    return m_next >= m_tape.size();
}

qsizetype ReplaySource::remaining() const
{
    return static_cast<qsizetype>(m_tape.size() - m_next);
}

} // namespace marketwatch
```

`ReplaySource` has `Q_OBJECT` too. Every class in the hierarchy needs its own, or Qt will think a `ReplaySource` is just a `QuoteSource`.

`qsizetype` is Qt's size type. It's a *signed* integer the size of a pointer, and every Qt container uses it for sizes and indexes. The standard library uses the unsigned `std::size_t`. We'll come back to why Qt chose signed in Lesson 17. For now, notice the explicit `static_cast` where the two worlds meet.

### sampletapes.h and sampletapes.cpp

Create **`src/core/sampletapes.h`**:

```cpp
#pragma once

#include "quote.h"

#include <vector>

namespace marketwatch {

// Short recorded sessions for offline development and tests.
// Prices are invented for illustration. Don't trade on them.
std::vector<Quote> equitiesMorningTape();
std::vector<Quote> indicesMorningTape();

} // namespace marketwatch
```

And **`src/core/sampletapes.cpp`**:

```cpp
#include "sampletapes.h"

#include <QDate>
#include <QTime>
#include <QTimeZone>

namespace marketwatch {

namespace {

// Indian Standard Time is a fixed UTC+05:30, with no daylight saving.
const QTimeZone kIst(5 * 3600 + 30 * 60);

Quote tick(const char *symbol, Price last, std::int64_t volume, int second)
{
    const QDate sessionDate(2026, 12, 4);
    return Quote{QString::fromLatin1(symbol), last, volume,
                 QDateTime(sessionDate, QTime(9, 15, second), kIst)};
}

} // namespace

std::vector<Quote> equitiesMorningTape()
{
    return {
        tick("RELIANCE", price(1252, 40), 18400, 1),
        tick("INFY",     price(1528, 10),  9200, 1),
        tick("TCS",      price(3141, 55),  4100, 2),
        tick("HDFCBANK", price(998, 20),  22600, 2),
        tick("RELIANCE", price(1250, 85), 12100, 3),
        tick("INFY",     price(1530, 95),  7800, 4),
        tick("TCS",      price(3138, 0),   3900, 4),
        tick("RELIANCE", price(1247, 60), 15300, 5),
        tick("INFY",     price(1533, 40),  8800, 6),
        tick("HDFCBANK", price(999, 75),  19800, 6),
        tick("RELIANCE", price(1248, 90),  9700, 7),
        tick("INFY",     price(1531, 20),  6400, 8),
    };
}

std::vector<Quote> indicesMorningTape()
{
    return {
        tick("NIFTY 50",   price(26112, 35), 0, 1),
        tick("NIFTY BANK", price(59240, 10), 0, 2),
        tick("NIFTY 50",   price(26138, 80), 0, 4),
        tick("NIFTY BANK", price(59198, 45), 0, 5),
        tick("NIFTY 50",   price(26156, 20), 0, 7),
        tick("NIFTY BANK", price(59215, 60), 0, 8),
    };
}

} // namespace marketwatch
```

`QTimeZone(5 * 3600 + 30 * 60)` makes a fixed-offset zone, 5 hours 30 minutes ahead of UTC. That's Indian Standard Time, which has no daylight saving, so a fixed offset is exact. Lesson 20 does time zones properly.

In Part 6, tapes like these move out of the code and into the `testdata/` folder as recorded files. Same idea, more data.

---

## The session: a parent-child tree

Now the main event. `MarketSession` is the root of a running session. It owns every source.

Create **`src/core/marketsession.h`**:

```cpp
#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

namespace marketwatch {

class QuoteSource;

// The root of a running session. Owns every quote source through
// Qt's parent-child tree.
class MarketSession : public QObject
{
    Q_OBJECT

public:
    explicit MarketSession(QObject *parent = nullptr);

    // Takes ownership. Returns the source, now a child of the session,
    // or nullptr (and the source is destroyed) if the id is already in use.
    QuoteSource *addSource(std::unique_ptr<QuoteSource> source);

    QuoteSource *source(const QString &sourceId) const;
    QList<QuoteSource *> sources() const;

    // Deletes the source. Returns false if there is no such id.
    bool removeSource(const QString &sourceId);

    bool allSourcesAtEnd() const;
};

} // namespace marketwatch
```

And **`src/core/marketsession.cpp`**:

```cpp
#include "marketsession.h"

#include "quotesource.h"

#include <algorithm>

namespace marketwatch {

MarketSession::MarketSession(QObject *parent)
    : QObject(parent)
{
    setObjectName("session");
}

QuoteSource *MarketSession::addSource(std::unique_ptr<QuoteSource> source)
{
    if (!source || this->source(source->sourceId()) != nullptr)
        return nullptr; // unique_ptr deletes the rejected source

    source->setParent(this); // the session owns it from here...
    return source.release(); // ...so the unique_ptr must let go
}

QuoteSource *MarketSession::source(const QString &sourceId) const
{
    return findChild<QuoteSource *>(sourceId, Qt::FindDirectChildrenOnly);
}

QList<QuoteSource *> MarketSession::sources() const
{
    return findChildren<QuoteSource *>(Qt::FindDirectChildrenOnly);
}

bool MarketSession::removeSource(const QString &sourceId)
{
    QuoteSource *found = source(sourceId);
    if (found == nullptr)
        return false;

    delete found; // also removes it from our list of children
    return true;
}

bool MarketSession::allSourcesAtEnd() const
{
    const QList<QuoteSource *> all = sources();
    return std::ranges::all_of(all, [](const QuoteSource *s) { return s->atEnd(); });
}

} // namespace marketwatch
```

Let's go through it piece by piece, because this is how ownership works in Qt.

### setParent: joining the tree

```cpp
source->setParent(this);
```

From this line on, the source is a **child** of the session. The session keeps a list of its children, and the source knows its parent. When the session is destroyed, its destructor deletes every child. When a child is destroyed, it removes itself from its parent's list first.

Passing the parent to the constructor does the same thing as calling `setParent` later. Use whichever is convenient.

### unique_ptr in, raw pointer out

Look at the signature again:

```cpp
QuoteSource *addSource(std::unique_ptr<QuoteSource> source);
```

The parameter type says, in code, "I take ownership". The caller writes `std::make_unique<ReplaySource>(...)` and can't accidentally keep a second owner. That's standard C++ ownership, and it's a good way to *hand over* objects.

Inside, ownership moves from the `unique_ptr` to the Qt tree. The order matters:

1. `source->setParent(this)`: the tree now owns it too. For one line, there are two owners.
2. `source.release()`: the `unique_ptr` gives up ownership without deleting anything. Back to one owner.

Forget step 2 and you have a double delete: the `unique_ptr` deletes the source at the end of the function, and later the session deletes the same pointer again. That's a crash, usually at exit, far from the bug.

The function returns a plain `QuoteSource *`. In Qt code, a raw pointer means "here's an object, you don't own it". The caller can use it, but must not delete it.

### The rejected source

If the id is already taken, we just `return nullptr`. The `unique_ptr` still owns the source, so it deletes it at the end of the function. No leak, no special code. This is exactly why `unique_ptr` is a good parameter type.

### findChild and findChildren

```cpp
findChild<QuoteSource *>(sourceId, Qt::FindDirectChildrenOnly);
findChildren<QuoteSource *>(Qt::FindDirectChildrenOnly);
```

`findChild<T>(name)` searches the children for an object of type `T` with that object name, and returns the first match or `nullptr`. `findChildren<T>()` returns a `QList<T>` of all of them.

By default, both search **recursively**: children, grandchildren and so on. `Qt::FindDirectChildrenOnly` limits the search to direct children, which is what we want here, and is faster.

The type check is a `qobject_cast` under the hood, which needs `Q_OBJECT` in the class. That's one of the "quietly breaks" cases from earlier.

`QList` is Qt's main sequential container, roughly Qt's `std::vector`. Lesson 17 covers it in depth. It works with range-based `for` and standard algorithms, so `std::ranges::all_of` in `allSourcesAtEnd()` just works.

### delete: leaving the tree

```cpp
delete found; // also removes it from our list of children
```

Deleting a child directly is completely safe. Its destructor tells the parent to forget it, so the parent won't try to delete it again later. You'll see a test prove that in a moment.

There's one case where a plain `delete` is dangerous: deleting an object while one of its own functions is still running further up the call stack. We'll meet that in Lesson 9, along with the fix, `deleteLater()`.

---

## Seeing the tree

The session builds a tree, so let's print it. Qt has a built-in `dumpObjectTree()` that prints through Qt's logging, which we haven't covered yet (Lesson 15). It's also not under our control. So let's write our own, in the core library, returning lines like LoanCalc's report did.

Create **`src/core/objecttree.h`**:

```cpp
#pragma once

#include <string>
#include <vector>

class QObject;

namespace marketwatch {

// One line per object, children indented under their parent:
//   MarketSession "session"
//     ReplaySource "nse-equities"
// The core library never prints, so we return lines and let the app decide.
std::vector<std::string> describeObjectTree(const QObject *root);

} // namespace marketwatch
```

And **`src/core/objecttree.cpp`**:

```cpp
#include "objecttree.h"

#include <QObject>

#include <format>

namespace marketwatch {

namespace {

void describe(const QObject *object, int depth, std::vector<std::string> &lines)
{
    const std::string name = object->objectName().isEmpty()
                                 ? std::string("(unnamed)")
                                 : std::format("\"{}\"", object->objectName().toStdString());

    lines.push_back(std::format("{:{}}{} {}", "", depth * 2,
                                object->metaObject()->className(), name));

    for (const QObject *child : object->children())
        describe(child, depth + 1, lines);
}

} // namespace

std::vector<std::string> describeObjectTree(const QObject *root)
{
    std::vector<std::string> lines;
    if (root != nullptr)
        describe(root, 0, lines);
    return lines;
}

} // namespace marketwatch
```

Two `QObject` functions do the work:

- **`children()`** returns the direct children, in the order they were added.
- **`metaObject()->className()`** returns the real class name of the object, as a C string. Through a `const QObject *`, it still says `marketwatch::ReplaySource`. That's the meta-object system peeking through; Lesson 10 explains how it works.

The `{:{}}` in the format string is a nested width: `std::format("{:{}}", "", 4)` prints an empty string padded to 4 spaces. A tidy way to indent.

---

## The app

### consoleticker.h and consoleticker.cpp

All console output lives in the app. Create **`src/app/consoleticker.h`**:

```cpp
#pragma once

#include "quote.h"

#include <QString>

#include <string>
#include <vector>

// Console output for the marketwatch app. Only the app prints.
void printLines(const std::vector<std::string> &lines);
void printQuote(const QString &sourceId, const marketwatch::Quote &quote);
```

And **`src/app/consoleticker.cpp`**:

```cpp
#include "consoleticker.h"

#include <print>

void printLines(const std::vector<std::string> &lines)
{
    for (const std::string &line : lines)
        std::println("{}", line);
}

void printQuote(const QString &sourceId, const marketwatch::Quote &quote)
{
    std::println("{}  {:<13} {:<11} {:>10}  vol {:>6}",
                 quote.timestamp.toString("HH:mm:ss").toStdString(),
                 sourceId.toStdString(),
                 quote.symbol.toStdString(),
                 marketwatch::formatPrice(quote.last),
                 quote.volume);
}
```

### main.cpp

Create **`src/app/main.cpp`**:

```cpp
#include "consoleticker.h"
#include "marketsession.h"
#include "objecttree.h"
#include "replaysource.h"
#include "sampletapes.h"

#include <QCoreApplication>

#include <cstdio>
#include <memory>
#include <print>

using namespace marketwatch;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    std::println("MarketWatch {}", MARKETWATCH_VERSION);

    MarketSession session;
    session.addSource(std::make_unique<ReplaySource>("nse-equities", equitiesMorningTape()));
    session.addSource(std::make_unique<ReplaySource>("nse-indices", indicesMorningTape()));

    // A config mistake: the same id twice. The session refuses it.
    if (!session.addSource(std::make_unique<ReplaySource>("nse-indices", indicesMorningTape())))
        std::println(stderr, "warning: duplicate source id \"nse-indices\" ignored");

    std::println("\nObject tree:");
    printLines(describeObjectTree(&session));

    std::println("\nReplay:");
    while (!session.allSourcesAtEnd()) {
        for (QuoteSource *source : session.sources()) {
            if (const auto quote = source->nextQuote())
                printQuote(source->sourceId(), *quote);
        }
    }

    return 0;
}
```

The session lives on the stack in `main()`. It's the root of the tree, so it has no parent, and it's destroyed when `main()` returns. Its destructor then deletes both sources. We never write `delete` for them.

We create a `QCoreApplication` even though we don't use it yet. Many Qt classes expect one to exist, and it's a good habit to create it first thing in `main()`. Lesson 9 is all about it.

---

## Build and run

Open the project in Qt Creator: **File > Open File or Project...**, pick `MarketWatch/CMakeLists.txt`, and select your clang kit on the **Configure Project** page. Then build with **Ctrl+B** (**Cmd+B** on macOS).

[SCREENSHOT 1: Projects view showing MarketWatch with the marketwatch_core, marketwatch and tst_marketsession targets]

Make sure `marketwatch` is the selected run target (the monitor icon in the bottom-left), then run it with **Ctrl+R** (**Cmd+R** on macOS):

```text
warning: duplicate source id "nse-indices" ignored
MarketWatch 0.1.0

Object tree:
marketwatch::MarketSession "session"
  marketwatch::ReplaySource "nse-equities"
  marketwatch::ReplaySource "nse-indices"

Replay:
09:15:01  nse-equities  RELIANCE       1252.40  vol  18400
09:15:01  nse-indices   NIFTY 50      26112.35  vol      0
09:15:01  nse-equities  INFY           1528.10  vol   9200
09:15:02  nse-indices   NIFTY BANK    59240.10  vol      0
09:15:02  nse-equities  TCS            3141.55  vol   4100
09:15:04  nse-indices   NIFTY 50      26138.80  vol      0
09:15:02  nse-equities  HDFCBANK        998.20  vol  22600
...
09:15:08  nse-equities  INFY           1531.20  vol   6400
```

The warning may appear in a different spot for you. It goes to `stderr`, and Qt Creator's output pane shows `stdout` and `stderr` as they arrive, so the order can shift. In a terminal it usually shows up after the version line.

The class names include the namespace, because that's the class's full name as moc sees it.

Look at the timestamps in the replay. They jump back and forth (09:15:04, then 09:15:02). Our `while` loop takes one quote from each source in turn, as fast as it can, ignoring the tape's timing completely. A real feed doesn't work like that: each source delivers at its own pace. Hold that thought. Lessons 8 and 9 fix it.

---

## The ownership rules, in depth

The code works. Now let's nail down the rules, because ownership bugs are the most common Qt crashes there are.

### Rule 1: a parent deletes its children

When a `QObject` is destroyed, its destructor deletes every child, which deletes *their* children, and so on down the tree. Children are deleted in the order they were added. (I checked this by watching each object's `destroyed` signal; we'll meet signals next lesson.)

This is why Qt code often looks like it leaks:

```cpp
auto *source = new ReplaySource("nse-equities", equitiesMorningTape(), &session);
```

A naked `new` with no matching `delete`! It's fine. The last argument makes `session` the parent, and the session deletes it. When you read Qt code, check for a parent argument before you shout "leak".

### Rule 2: deleting a child early is safe

A child removes itself from its parent when it's destroyed. So `delete child;` at any time is fine, and the parent won't delete it again.

### Rule 3: a stack object must not be deleted by its parent

The parent always uses `delete`. If a child lives on the stack, that's a disaster:

```cpp
void brokenSetup()
{
    ReplaySource equities("nse-equities", equitiesMorningTape());
    MarketSession session;
    equities.setParent(&session); // a stack object with a parent
} // session is destroyed first and calls delete on &equities: crash
```

Local variables are destroyed in reverse order of declaration, so `session` goes first, and calls `delete` on an object that was never allocated with `new`. Undefined behaviour; usually a crash.

Swap the two declarations and it works, because `equities` is destroyed first and leaves the tree. But code that only works because of declaration order is a trap for the next person. The rule is simple: **objects with a parent are created with `new`. Root objects can live on the stack.**

### Rule 4: setParent(nullptr) takes an object back

`child->setParent(nullptr)` removes it from the tree. Now nobody owns it except you, so you must delete it (or hand it to a new parent, or wrap it in a `std::unique_ptr`).

### Rule 5: one owner at a time

A `QObject` with a parent is owned by its parent. Don't *also* put it in a `std::unique_ptr` or `std::shared_ptr`. Two owners means two deletes.

The safe ways to combine smart pointers and Qt:

- **Top-level objects** (no parent) can live in a `std::unique_ptr`. That's often nicer than a raw `new` for objects that outlive a function.
- **Hand-over**: `std::unique_ptr` in a function parameter, then `setParent` plus `release()`, as in `addSource`.
- **Pure C++ objects** inside a `QObject` (a parser, a cache, a buffer) can be `std::unique_ptr` members as usual. The tree only manages `QObject` children.

Avoid `std::shared_ptr` for `QObject`s. Shared ownership fights with the tree, and it doesn't play well with deferred deletion (Lesson 9) or with objects that move between threads (Part 9).

### Rule 6: watch objects you don't own with QPointer

Sometimes you hold a pointer to an object you don't own, and it might be deleted behind your back. In the standard library you'd reach for `std::weak_ptr`. That only works if the object is owned by a `std::shared_ptr`, which we just said to avoid.

Qt's answer is **`QPointer<T>`**, a guarded pointer. It behaves like a `T *`, but when the object is destroyed, every `QPointer` to it becomes `nullptr` automatically:

```cpp
QPointer<QuoteSource> watched = session.source("nse-equities");
session.removeSource("nse-equities");
if (watched.isNull()) {
    // it's gone, and we know it
}
```

Compared with `std::weak_ptr`:

- `QPointer` works with *any* `QObject`, whoever owns it: a parent, the stack, a `unique_ptr`.
- `QPointer` is not thread-safe. Another thread can delete the object right after you check `isNull()`. Use it within one thread. `std::weak_ptr::lock()` gives you a temporary strong reference; `QPointer` has no equivalent.
- `QPointer` only works with `QObject`s. `std::weak_ptr` works with any type.

We'll use `QPointer` in our tests in a moment.

### The short version

- Value type? Plain class, no `QObject`, use it by value.
- Identity type that needs Qt features? Derive from `QObject`, add `Q_OBJECT`, take a parent last.
- Every `QObject` either has a parent, or one clear owner (the stack in `main()`, or a `std::unique_ptr`).
- Non-owning pointer to a `QObject` that might die? `QPointer`.
- Never two owners.

---

## Testing the ownership rules

Rules are easier to trust when a test checks them. Create **`tests/tst_marketsession.cpp`**:

```cpp
#include "marketsession.h"
#include "replaysource.h"
#include "sampletapes.h"

#include <QPointer>
#include <QTest>

#include <memory>

using namespace marketwatch;

class TestMarketSession : public QObject
{
    Q_OBJECT

private slots:
    void sessionDeletesItsSources();
    void duplicateIdIsRejected();
    void removeSourceDeletesIt();
    void deletingAChildDirectlyIsSafe();
    void findsSourceById();
    void replayStopsAtEndOfTape();
};

void TestMarketSession::sessionDeletesItsSources()
{
    QPointer<QuoteSource> watcher;
    {
        MarketSession session;
        watcher = session.addSource(
            std::make_unique<ReplaySource>("nse-equities", equitiesMorningTape()));
        QVERIFY(!watcher.isNull());
        QCOMPARE(watcher->parent(), &session);
    } // session destroyed here, and its children with it

    QVERIFY(watcher.isNull());
}

void TestMarketSession::duplicateIdIsRejected()
{
    MarketSession session;
    QVERIFY(session.addSource(std::make_unique<ReplaySource>("nse-indices", indicesMorningTape())));
    QCOMPARE(session.addSource(std::make_unique<ReplaySource>("nse-indices", indicesMorningTape())),
             nullptr);
    QCOMPARE(session.sources().size(), 1);
}

void TestMarketSession::removeSourceDeletesIt()
{
    MarketSession session;
    QPointer<QuoteSource> equities = session.addSource(
        std::make_unique<ReplaySource>("nse-equities", equitiesMorningTape()));
    session.addSource(std::make_unique<ReplaySource>("nse-indices", indicesMorningTape()));

    QVERIFY(session.removeSource("nse-equities"));
    QVERIFY(equities.isNull());
    QCOMPARE(session.sources().size(), 1);
    QVERIFY(!session.removeSource("nse-equities")); // already gone
}

void TestMarketSession::deletingAChildDirectlyIsSafe()
{
    MarketSession session;
    QuoteSource *indices = session.addSource(
        std::make_unique<ReplaySource>("nse-indices", indicesMorningTape()));

    delete indices; // the child tells its parent on the way out
    QVERIFY(session.sources().isEmpty());
} // no double delete when session goes out of scope

void TestMarketSession::findsSourceById()
{
    MarketSession session;
    session.addSource(std::make_unique<ReplaySource>("nse-equities", equitiesMorningTape()));

    QVERIFY(session.source("nse-equities") != nullptr);
    QCOMPARE(session.source("nse-futures"), nullptr);
}

void TestMarketSession::replayStopsAtEndOfTape()
{
    ReplaySource source("nse-indices", indicesMorningTape());
    QCOMPARE(source.remaining(), qsizetype{6});

    int delivered = 0;
    while (source.nextQuote())
        ++delivered;

    QCOMPARE(delivered, 6);
    QVERIFY(source.atEnd());
    QVERIFY(!source.nextQuote().has_value());
}

QTEST_APPLESS_MAIN(TestMarketSession)
#include "tst_marketsession.moc"
```

The interesting tests:

- **`sessionDeletesItsSources`** creates a session in an inner scope, keeps a `QPointer` to one source, and checks the pointer is null once the scope ends. That's Rule 1, verified.
- **`removeSourceDeletesIt`** does the same for `removeSource()`.
- **`deletingAChildDirectlyIsSafe`** deletes a child behind the session's back. If Rule 2 were wrong, the session's destructor would delete it again at the closing brace and the test would crash.

Build, then run the tests from Qt Creator's **Tests** view (**Run All Tests**), or from a terminal with `ctest` exactly as in Lesson 6. Point `--test-dir` at Qt Creator's build folder (something like `build/Qt_6_12_1_Clang-Debug`; **Projects > Build Settings > Build directory** shows yours), or at a `build/terminal-debug` folder if you build from the terminal.

[SCREENSHOT 2: Qt Creator Test Results pane with all six tst_marketsession tests passing]

---

## Qt vs the standard library: ownership

Let's put the two models side by side.

- **`std::unique_ptr`** gives one owner per object, visible in the type. Great for hand-overs and for plain C++ objects. Doesn't know about Qt's tree.
- **`std::shared_ptr` and `std::weak_ptr`** give shared ownership with reference counting, and weak references that can be upgraded safely across threads. Rarely the right fit for `QObject`s.
- **Qt's parent-child tree** gives one owner per object, set at run time with a pointer. Perfect for groups of objects with nested lifetimes: a session and its sources, later a network manager and its replies. Ownership isn't visible in the types, so name things clearly and document who owns what.
- **`QPointer`** gives you a weak reference to any `QObject`, within one thread.

In practice you'll use all of them in the same codebase. MarketWatch already does: `std::unique_ptr` for the hand-over, the tree for ownership, `QPointer` in the tests.

---

## Troubleshooting

**Link error: `undefined reference to 'vtable for marketwatch::QuoteSource'`** (or `undefined symbol: ...staticMetaObject`).
moc didn't run for that class. Check the header is listed in `src/core/CMakeLists.txt`. If you added `Q_OBJECT` to an existing header, re-run CMake (**Build > Run CMake**) so AUTOMOC notices, then rebuild.

**`call to deleted constructor of 'marketwatch::ReplaySource'`** (or "use of deleted function").
You tried to copy or move a `QObject`, perhaps by passing it by value or storing it in a `std::vector<ReplaySource>`. Use pointers or references, or `std::vector<std::unique_ptr<ReplaySource>>` for top-level objects.

**Crash when `main()` returns, or a "double free" message.**
Something is deleted twice. Usual suspects: a stack object with a parent (Rule 3), a `unique_ptr` that still owns an object you gave a parent (forgot `release()`), or a `delete` on an object you don't own.

**`findChild` returns `nullptr` although the object exists.**
Check the object name matches exactly (it's case-sensitive), the class has `Q_OBJECT`, and you're not passing `Qt::FindDirectChildrenOnly` for an object deeper in the tree.

**`QObject::setParent: Cannot set parent, new parent is in a different thread`.**
We won't hit it in Part 2, but you'll see it in Part 9: parent and child must live in the same thread.

---

## What's next

We have a tree of objects that clean up after themselves. But `main()` is doing all the work: it pulls from each source in a loop and decides what to do with every quote. Add a price book, alerts and a logger, and that loop turns into a mess that knows about everything.

In **Lesson 8** we flip it around. Sources *announce* new quotes with **signals**, and whoever cares listens with **slots**. We'll add a price book and price alerts without the sources knowing either exists, and compare it all with `std::function` callbacks.

See you there.

---

## Sources

All accessed December 6, 2026.

- [Object Trees & Ownership](https://doc.qt.io/qt-6.12/objecttrees.html), Qt 6.12 documentation. Parents deleting children, children leaving their parent on deletion, and the stack declaration-order example.
- [QObject Class](https://doc.qt.io/qt-6.12/qobject.html), Qt 6.12 documentation. `setParent`, `children`, `findChild`, `findChildren`, `Qt::FindDirectChildrenOnly`, and why `QObject` has no copy constructor.
- [The Meta-Object System](https://doc.qt.io/qt-6.12/metaobjects.html), Qt 6.12 documentation. What `Q_OBJECT` and moc provide.
- [QPointer Class](https://doc.qt.io/qt-6.12/qpointer.html), Qt 6.12 documentation. Guarded pointers and their thread-safety limits.
- [std::weak_ptr](https://en.cppreference.com/w/cpp/memory/weak_ptr), cppreference.com. For the comparison with `QPointer`.
