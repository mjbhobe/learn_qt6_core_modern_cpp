# Qt 6 Core and Modern C++, Lesson 7: QObject, Ownership and Object Trees

*Part 2: Qt Core Foundations · Lesson 7 of 44*

Part 1 was all about tools. We can build, debug and test a CMake project on every OS, and LoanCalc proved it. Now we get into Qt itself.

Almost everything interesting in Qt Core sits on one class: `QObject`. Signals and slots, timers, the event loop, properties, networking, threads. All of it assumes you're working with `QObject`s. So that's where Part 2 starts.

Every lesson in Part 2 has two halves:

- **Part A: the lab.** Where we introduce a new Qt concept/class and its implementation. 
- **Part B: the project.** We apply the concept to **MarketWatch**, a real program that grows through all four lessons.

In this lesson, the lab shows how `QObject` ownership works, one rule at a time. Then we start MarketWatch and use those rules to organize its objects.

---

## Two kinds of classes

Before writing any code, here's the most useful idea in this lesson. Qt's C++ classes come in two flavours.

1. **Value types**: are defined by their contents. Two `QDate`s holding 4 December 2026 are interchangeable. You copy them, compare them, put them in containers, return them from functions. `std::string`, `QString`, `QDate` and LoanCalc's `Installment` are all value types. Think of a value type as a **souped up** data type. For example, we can think of a `std::string` or a `QString` as a `char *` data type with additional functionality.

2. **Identity types** are _different_. Two of them can hold exactly the same values and still be two _distinct_ things. For example, think of two savings accounts that both hold ₹25,350. Are they the same account? The balances match, but they are _still not_ the same account. A quick test tells the two kinds apart. Ask yourself: "If I made a copy, would the copy be just as good as the original?" For a `QDate`, yes, for a bank account _certainly not!_.

`QObject` is Qt's base class for identity types. And Qt enforces it: **`QObject` can't be copied or moved**. Its copy and move operations are deleted (Qt uses a macro called `Q_DISABLE_COPY_MOVE` for this). You handle `QObject`s through pointers and references, never by value.

Don't make everything a `QObject`. Each one carries a small overhead (a private data block on the heap, a name, a list of children, connection bookkeeping), and you lose copying. Use it when you need what it offers.

---

## What QObject gives you

Here's the list. We'll cover each item in the next four lessons.

- **Object trees**: every `QObject` can have a parent and children. A parent deletes its children when it's destroyed. That's this lesson.
- **Object names**: `objectName()` and `setObjectName()`, plus `findChild()` and `findChildren()` to look objects up in a tree. Also this lesson.
- **Signals and slots**: type-safe notifications between objects that don't know about each other. This is Qt's USP and we cover it in lesson 8.
- **Events and timers**: the event loop delivers timer ticks, network data and deferred work to objects. Lesson 9.
- **Run-time type information**: class names, properties, enums and callable methods, readable at run time. Lesson 10.
- **Thread affinity**: every `QObject` belongs to one thread, which decides where its slots run. Part 9.

---

## The Q_OBJECT macro and moc

Every `QObject` subclass starts like this:

```cpp
class Node : public QObject
{
    Q_OBJECT

public:
    explicit Node(const QString &name, QObject *parent = nullptr);
};
```

`Q_OBJECT` declares a handful of extra members: a static `QMetaObject` describing the class, and a few functions that return it. Somebody has to *define* those members, and that somebody is **moc**, the Meta-Object Compiler.

**moc** is a code generator that ships with Qt. It reads your source files, finds classes with `Q_OBJECT`, and writes C++ code full of tables and glue. In Lesson 6 we introduced `qt_standard_project_setup()` function, which turns on CMake's **AUTOMOC**, which runs `moc` for you automatically when CMake runs.

Few habits will keep `moc` happy:

- **QObject derived classes get their own header & implementation files** As a good programming practice, all `QObject` derived classes (actually all C++ classes!) should be declared in a separate header & their implementation done in its own `.cpp` file. For example, the `Node` class shown above will be declared in `node.h` and implemented in `node.cpp`. **NOTE:** I use the convention where the implementation files get the same name as the class file, but all-lowercase or camelCase.
- **Always add `Q_OBJECT`** to a `QObject` subclass, even if you don't think you need it yet. Without it, `findChild<T>()`, signals and the class name quietly break or refuse to compile.
**Let AUTOMOC see your classes.** list all headers of `QObject` derived classes, such as `Node` above, under `qt_add_library` or `qt_add_executable` in your `CMakeLists.txt` file. When `CMake` runs, it will then _automatically_ run `moc` all these headers.
- **The one exception**: in small _toy programs_, you could declare a `QObject` derived class & implementation in the same `.cpp` file. I do this in all _labs in this Part 2_. Then, _and only then_, you add `#include "<file_name>.moc"` (named after the `.cpp` file) as _the last line_ in your `.cpp` file. For example, if you declare a `QObject` derived `Node` class _and_ implement it in `node.cpp` file, then the last line in `node.cpp` should be `#include node.moc` Without it, the build will stop with `contains a "Q_OBJECT" macro, but does not include "node.moc"!`. 

We'll open up moc's output in Lesson 10. For now, treat it as a black box that makes the `Q_OBJECT` features work.

**The constructor convention.** Notice the constructor is marked as `explicit`, with `QObject *parent = nullptr` as the **last** parameter. That's the convention throughout Qt for all classes derived directly or indirectly from `QObject`. The parent is always last, so it reads the same everywhere. It defaults to `nullptr`, so a top-level object needs no extra argument. And `explicit` stops a stray pointer from being turned into a new object by accident.

---

# Part A: The ownership lab

## Set up QtCoreLab

All four labs in Part 2 live in one small project, **QtCoreLab**, with one executable per lesson. Create the folder:

**Linux and macOS:**

```bash
mkdir -p ${SRC_ROOT}/lesson-07/QtCoreLab
```

**Windows (PowerShell):**

```powershell
New-Item -ItemType Directory -Force ${SRC_ROOT}\lesson-07\QtCoreLab | Out-Null
```

Create **`QtCoreLab/CMakeLists.txt`**:

```cmake
cmake_minimum_required(VERSION 3.22)

project(QtCoreLab
    DESCRIPTION "Small programs that show one Qt Core concept each"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
qt_standard_project_setup()

# add_lab(<name>): builds <name>.cpp into an executable called <name>
function(add_lab name)
    qt_add_executable(${name} ${name}.h ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Core)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
endfunction()

add_lab(lab07_objects)
```

Everything here is from Part 1. `add_lab()` is the same kind of helper function as Lesson 6's `loancalc_add_test()`: each new lab is one more `add_lab(...)` line at the bottom.

## lab07_objects.cpp

The lab uses a tiny `QObject` subclass called `Node`. It prints a `+` line when it's created and a `-` line when it's destroyed, so you can *see* who deletes what, and when. The names (session, feeds, alerts) preview the objects MarketWatch will have in Part B.

Create **`QtCoreLab/lab07_objects.cpp`**:

```cpp
// Lesson 7 lab: QObject ownership, one rule at a time.
#include <QObject>
#include <QPointer>
#include <QString>

#include <memory>
#include <print>

// A QObject that announces when it's created and destroyed,
// so we can watch the ownership rules at work.
class Node : public QObject
{
    Q_OBJECT

public:
    explicit Node(const QString &name, QObject *parent = nullptr)
        : QObject(parent)
    {
        setObjectName(name);
        std::println("  + {}", name.toStdString());
    }

    ~Node() override
    {
        std::println("  - {}", objectName().toStdString());
    }
};

namespace {

void section(const char *title)
{
    std::println("\n== {} ==", title);
}

std::string nameOf(const QObject *object)
{
    return object ? object->objectName().toStdString() : std::string("(null)");
}

} // namespace

int main()
{
    section("1. A parent deletes its children");
    {
        Node session("session");                    // the root, on the stack
        auto *nse = new Node("nse-feed", &session); // children, with new
        new Node("bse-feed", &session);
        new Node("infy-alert", nse);                // a grandchild
        std::println("  session has {} children", session.children().size());
    } // only session is destroyed here; it takes the whole tree with it

    section("2. Deleting a child early is safe");
    {
        Node session("session");
        auto *nse = new Node("nse-feed", &session);
        new Node("bse-feed", &session);
        delete nse; // leaves the tree on its way out
        std::println("  session has {} child left", session.children().size());
    }

    section("3. Finding children by name and type");
    {
        Node session("session");
        auto *nse = new Node("nse-feed", &session);
        new Node("infy-alert", nse);
        auto *plain = new QObject(&session); // a child that isn't a Node
        plain->setObjectName("plain");

        const Node *alert = session.findChild<Node *>("infy-alert");
        std::println("  findChild(\"infy-alert\"): found, parent is {}", nameOf(alert->parent()));

        const Node *direct = session.findChild<Node *>("infy-alert", Qt::FindDirectChildrenOnly);
        std::println("  same, direct children only: {}", nameOf(direct));

        std::println("  findChildren<Node *>(): {} Nodes (the plain QObject doesn't count)",
                     session.findChildren<Node *>().size());
    }

    section("4. setParent(nullptr) takes an object back");
    {
        std::unique_ptr<Node> survivor;
        {
            Node session("session");
            auto *nse = new Node("nse-feed", &session);
            nse->setParent(nullptr); // no parent now: we own it
            survivor.reset(nse);     // so hand it to a unique_ptr
        }
        std::println("  session is gone, {} survived", nameOf(survivor.get()));
    } // the unique_ptr deletes it

    section("5. Handing a unique_ptr over to a parent");
    {
        Node session("session");
        auto feed = std::make_unique<Node>("nse-feed");
        feed->setParent(&session);     // the parent owns it now...
        Node *handle = feed.release(); // ...so the unique_ptr must let go
        std::println("  {}'s parent is {}", nameOf(handle), nameOf(handle->parent()));
    }

    section("6. QPointer notices when an object dies");
    {
        Node session("session");
        QPointer<Node> watcher = new Node("nse-feed", &session);
        std::println("  before delete, watcher is null: {}", watcher.isNull());
        delete watcher.data();
        std::println("  after delete,  watcher is null: {}", watcher.isNull());
    }

    std::println("\nDone.");
    return 0;
}

#include "lab07_objects.moc"
```

Open `QtCoreLab/CMakeLists.txt` in Qt Creator (**File > Open File or Project...**), pick your clang kit, then build and run with **Ctrl+R** (**Cmd+R** on macOS).

[SCREENSHOT 1: Qt Creator with lab07_objects.cpp open and the Application Output pane showing the first two sections]

Here's the full output. We'll go through it section by section; each one is a rule.

```text
== 1. A parent deletes its children ==
  + session
  + nse-feed
  + bse-feed
  + infy-alert
  session has 2 children
  - session
  - nse-feed
  - infy-alert
  - bse-feed

== 2. Deleting a child early is safe ==
  + session
  + nse-feed
  + bse-feed
  - nse-feed
  session has 1 child left
  - session
  - bse-feed

== 3. Finding children by name and type ==
  + session
  + nse-feed
  + infy-alert
  findChild("infy-alert"): found, parent is nse-feed
  same, direct children only: (null)
  findChildren<Node *>(): 2 Nodes (the plain QObject doesn't count)
  - session
  - nse-feed
  - infy-alert

== 4. setParent(nullptr) takes an object back ==
  + session
  + nse-feed
  - session
  session is gone, nse-feed survived
  - nse-feed

== 5. Handing a unique_ptr over to a parent ==
  + session
  + nse-feed
  nse-feed's parent is session
  - session
  - nse-feed

== 6. QPointer notices when an object dies ==
  + session
  + nse-feed
  before delete, watcher is null: false
  - nse-feed
  after delete,  watcher is null: true
  - session

Done.
```

## Rule 1: a parent deletes its children

Passing a parent to the constructor puts the new object into the parent's **tree**. The parent keeps a list of its children, and each child knows its parent. When the parent is destroyed, it deletes every child, which deletes *their* children, and so on.

In section 1, `session` lives on the stack and everything else is created with `new`. There's no `delete` anywhere, yet all four objects are destroyed at the closing brace. `session has 2 children` because `infy-alert` is a child of `nse-feed`, not of `session`. It's a grandchild.

Look at the order of the `-` lines:

- `session` comes first. Our own `~Node()` body runs first, then `QObject`'s destructor runs and deletes the children.
- Children go in the order they were added: `nse-feed` before `bse-feed`.
- It's depth-first: `nse-feed` takes `infy-alert` with it before `bse-feed` is touched.

This is why Qt code often looks like it leaks:

```cpp
auto *feed = new Node("nse-feed", &session);
```

A naked `new` with no matching `delete`! It's fine: the parent deletes it. When you read Qt code, check for a parent argument before you shout "leak".

## Rule 2: deleting a child early is safe

In section 2 we `delete nse` while the session still exists. The child removes itself from its parent's list on the way out, so the session is left with one child, and at the closing brace it only deletes `bse-feed`. No double delete.

## Finding objects: findChild and findChildren

Every `QObject` has an **object name**: a string, empty by default, that Qt itself never relies on. It's there for you, for debugging and for finding objects.

- **`findChild<T>(name)`** returns the first descendant of type `T` with that name, or `nullptr`.
- **`findChildren<T>()`** returns a `QList` of all descendants of type `T`.
- Both search **recursively** by default: children, grandchildren, and so on. Pass `Qt::FindDirectChildrenOnly` to look at direct children only, which is why the second search in section 3 finds nothing.

The type filter is real: `findChildren<Node *>()` skips the plain `QObject` child. That check uses the meta-object information that `Q_OBJECT` provides, one of the "quietly breaks" cases mentioned earlier.

`QList` is Qt's main sequential container, roughly Qt's `std::vector`. Lesson 17 covers it in depth.

## Rule 3: a stack object must not have a parent that deletes it

The parent always uses `delete` on its children. So a child must be created with `new`. This version compiles, and crashes:

```cpp
void brokenSetup()
{
    Node feed("nse-feed");
    Node session("session");
    feed.setParent(&session); // a stack object with a parent
} // session is destroyed first and calls delete on &feed: crash
```

Local variables are destroyed in reverse order of declaration, so `session` goes first and calls `delete` on an object that was never allocated with `new`. That's undefined behaviour, usually a crash. (It's not in the lab for exactly that reason.)

Swap the two declarations and it happens to work, because `feed` is destroyed first and leaves the tree. But code that only works because of declaration order is a trap for the next person. The rule is simple: **objects with a parent are created with `new`. Root objects can live on the stack.**

## Rule 4: setParent(nullptr) takes an object back

Section 4 removes `nse-feed` from the tree with `setParent(nullptr)`. Now the tree doesn't own it, so *we* must. We hand it to a `std::unique_ptr`, and it survives the session.

## Rule 5: one owner at a time

Section 5 goes the other way: an object starts in a `std::unique_ptr` and moves into the tree. The order matters:

1. `feed->setParent(&session)`: the tree owns it now. For one line there are two owners.
2. `feed.release()`: the `unique_ptr` gives up ownership *without* deleting. Back to one owner.

Forget step 2 and the object is deleted twice: once by the `unique_ptr`, once by the parent. That crash usually shows up at exit, far from the bug.

The general rule: a `QObject` with a parent is owned by its parent. Don't *also* keep it in a `std::unique_ptr` or `std::shared_ptr`.

## Rule 6: watch objects you don't own with QPointer

Sometimes you hold a pointer to an object you don't own, and it might be deleted behind your back. The standard library's answer is `std::weak_ptr`, but that only works for objects owned by a `std::shared_ptr`.

Qt's answer is **`QPointer<T>`**, a guarded pointer. It behaves like a `T *`, but when the object is destroyed, every `QPointer` to it becomes `nullptr` automatically. Section 6 shows it flip from `false` to `true`.

Compared with `std::weak_ptr`:

- `QPointer` works with *any* `QObject`, whoever owns it: a parent, the stack, a `unique_ptr`.
- `QPointer` is not thread-safe. Another thread could delete the object right after you check `isNull()`. Use it within one thread. `std::weak_ptr::lock()` gives you a temporary strong reference; `QPointer` has no equivalent.
- `QPointer` only works with `QObject`s. `std::weak_ptr` works with any type.

## One more: you can't copy a QObject

Add this line to the end of any section and try to build:

```cpp
Node copy = session;
```

Clang stops with "call to implicitly-deleted copy constructor of 'Node'". `QObject`'s copy constructor is deleted (that's `Q_DISABLE_COPY_MOVE` at work), so `Node` can't have one either. Remove the line again.

## The rules on one page

- Value type? A plain class, no `QObject`, used by value.
- Identity type that needs Qt features? Derive from `QObject`, add `Q_OBJECT`, take the parent as the last constructor argument.
- Children are created with `new`. The root can live on the stack.
- Every `QObject` has exactly one owner: its parent, or one clear owner such as the stack in `main()` or a `std::unique_ptr`.
- Deleting a child directly is fine. Deleting an object that's still busy is not; Lesson 9 shows the fix, `deleteLater()`.
- A non-owning pointer to a `QObject` that might die? `QPointer`.

### Qt vs the standard library

- **`std::unique_ptr`** gives one owner per object, visible in the type. Great for hand-overs and for plain C++ objects. Doesn't know about Qt's tree.
- **`std::shared_ptr` and `std::weak_ptr`** give shared ownership with reference counting. Rarely the right fit for `QObject`s, because shared ownership fights with the tree, and doesn't mix well with deferred deletion (Lesson 9) or objects that move between threads (Part 9).
- **Qt's parent-child tree** gives one owner per object, set at run time with a pointer. Perfect for groups of objects with nested lifetimes. Ownership isn't visible in the types, so name things clearly and document who owns what.
- **`QPointer`** gives you a weak reference to any `QObject`, within one thread.

You'll use all of them in the same codebase. MarketWatch does, starting now.

---

# Part B: Starting MarketWatch

## What we're building in Part 2

Remember the second running project from Lesson 1, the feed and market-data aggregator? Its heart is an engine that pulls prices from several sources, keeps the latest price per instrument, raises alerts, and copes when a source goes down. That engine is pure Qt Core, so we can build it now, before we know anything about networking.

So what does a market-data aggregator actually do? Think of a broker's trading app, a wealth-management dashboard, or a bank's treasury desk. Each needs prices from many places at once: share prices from a stock exchange, gold and crude oil prices from a commodity exchange, the rupee-dollar rate from a currency feed, and mutual fund NAVs published once a day. Each place speaks its own format, updates at its own pace, and goes quiet at its own times. The aggregator is the piece in the middle. It connects to every source, turns each one's data into one common shape (symbol, price, volume, time), keeps the latest value for every instrument, and hands that single clean view to the screens, reports and alerts downstream. When one source stalls, the rest keep flowing, and the aggregator notices and retries.

![A market-data aggregator between its sources and the price book](images/aggregator-overview.png)

The sources are real and varied. In India, live equity and derivative prices come from the exchanges, the NSE and the BSE, usually through vendors the exchanges authorize to redistribute their feeds, and commodity prices come from the MCX. Many retail-facing apps instead take prices from a broker's API, such as Zerodha's Kite Connect or Upstox's API. Slower sources matter too: AMFI publishes mutual fund NAVs once a day, and FBIL publishes the rupee's reference exchange rates. Banks and large funds often add global terminals and feeds such as Bloomberg or LSEG (formerly Refinitiv). Each of these is a "source" in our engine's terms.

That's **MarketWatch**. Over Part 2 it grows like this:

- **Lesson 7**: quote sources owned by a session, in a `QObject` tree.
- **Lesson 8**: sources announce new prices with signals; a price book and price alerts react.
- **Lesson 9**: timers poll each source at its own pace, and back off when a source fails.
- **Lesson 10**: the meta-object system describes the running session and configures it by name.

Where do the prices come from? For now, from a recorded "tape" of quotes that a source plays back one at a time. Trading systems use the same trick to test against yesterday's market, and it lets us build the whole engine offline. In Part 8 we add a source that fetches live prices over HTTP.

A **tape** is simply the list of trades and price updates for a market, in the order they happened. The name goes back to the late 1800s, when a "stock ticker" machine printed each trade onto a narrow strip of paper tape as it came in over the telegraph wire: a symbol, a price, a quantity, over and over. The paper is long gone, but traders still say "the tape" for that running record, and "reading the tape" for watching it. A recorded tape is a saved copy of that record, say the first few minutes of a trading morning, that a program can play back later as if it were happening live. Ours is a short list of quotes we type into the code.

Today's version is deliberately tiny: five C++ files, and only two of them are `QObject` classes. They map straight onto the lab:

- **`QuoteSource`**: a `QObject` that hands out quotes. Like `Node`, it has a name and a parent.
- **`MarketSession`**: the root of the tree. It owns every source, like `session` in the lab.

![MarketWatch - Classes](images/marketwatch-lesson07-classes.png)

Everything else (sample data, a console printer, tests) arrives in later lessons, when we actually need it.

## Set up the project

MarketWatch uses the same layout as LoanCalc in Lesson 6: a static core library and a thin app. We'll add the tests folder in Lesson 8.

```text
MarketWatch/
├── CMakeLists.txt
├── cmake/
│   └── ProjectWarnings.cmake      copied from LoanCalc
└── src/
    ├── core/
    │   ├── CMakeLists.txt
    │   ├── quote.h                 a price update (plain struct)
    │   ├── quotesource.h/.cpp      QObject #1
    │   └── marketsession.h/.cpp    QObject #2
    └── app/
        ├── CMakeLists.txt
        └── main.cpp
```

Create the folders and copy the warnings module from LoanCalc.

**Linux and macOS:**

```bash
cd ${SRC_ROOT}/lesson-07
mkdir -p MarketWatch/cmake MarketWatch/src/core MarketWatch/src/app
cp ../lesson-06/LoanCalc/cmake/ProjectWarnings.cmake MarketWatch/cmake/
```

**Windows (PowerShell):**

```powershell
cd ${SRC_ROOT}\lesson-07
New-Item -ItemType Directory -Force MarketWatch\cmake, MarketWatch\src\core, MarketWatch\src\app | Out-Null
Copy-Item LoanCalc\cmake\ProjectWarnings.cmake MarketWatch\cmake\
```

The three `CMakeLists.txt` files are Lesson 6's, with the names changed and the tests left out for now. Nothing new to learn in them, so here they are in one go.

**`MarketWatch/CMakeLists.txt`**:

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

find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
qt_standard_project_setup()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ProjectWarnings)

add_subdirectory(src/core)
add_subdirectory(src/app)
```

**`src/core/CMakeLists.txt`**:

```cmake
qt_add_library(marketwatch_core STATIC
    quote.h
    quotesource.h quotesource.cpp
    marketsession.h marketsession.cpp
)

target_include_directories(marketwatch_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(marketwatch_core PUBLIC Qt6::Core)

enable_project_warnings(marketwatch_core)
```

**`src/app/CMakeLists.txt`**:

```cmake
qt_add_executable(marketwatch
    main.cpp
)

target_link_libraries(marketwatch PRIVATE marketwatch_core)
target_compile_definitions(marketwatch PRIVATE MARKETWATCH_VERSION="${PROJECT_VERSION}")

enable_project_warnings(marketwatch)
```

## A quote: a value type

A `Quote` is one price update for one symbol. It's a value type, so it's a plain `struct`, not a `QObject`. Prices are whole numbers of the smallest unit (paise for shares, hundredths of a point for indices), for the same reason LoanCalc kept money in whole paise.

Create **`src/core/quote.h`**:

```cpp
#pragma once

#include <QDateTime>
#include <QString>

#include <cstdint>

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

  // One price update for one instrument. A plain value type: copy it,
  // compare it, store it in containers. Not a QObject, on purpose.
  struct Quote {
      QString symbol;          // "INFY", "NIFTY 50"
      Price last = 0;          // last traded price
      std::int64_t volume = 0; // shares traded in this update (0 for indices)
      QDateTime timestamp;     // exchange time of the update
  };

} // namespace marketwatch
```

`QDateTime` is Qt's date-and-time class. It gets a full lesson (Lesson 20). Today we only create a few and print the time part.

## QuoteSource: our first real QObject

Create **`src/core/quotesource.h`**:

```cpp
#pragma once

#include "quote.h"

#include <QObject>
#include <QString>

#include <cstddef>
#include <optional>
#include <vector>

namespace marketwatch {

  // A feed of quotes. For now it plays back a recorded "tape", one quote
  // per call, so we can build the whole engine offline.
  class QuoteSource : public QObject {
      Q_OBJECT
    public:
      QuoteSource(const QString &sourceId, std::vector<Quote> tape,
          QObject *parent = nullptr);

      // The id doubles as the QObject's objectName, so findChild() can use it.
      QString sourceId() const;

      // Next quote, or std::nullopt once the tape has run out.
      std::optional<Quote> nextQuote();
      bool atEnd() const;
    private:
      std::vector<Quote> m_tape;
      std::size_t m_next = 0;
  };

} // namespace marketwatch
```

And **`src/core/quotesource.cpp`**:

```cpp
#include "quotesource.h"

#include <utility>

namespace marketwatch {

  QuoteSource::QuoteSource(
      const QString &sourceId, std::vector<Quote> tape, QObject *parent)
      : QObject(parent), m_tape(std::move(tape))
  {
    setObjectName(sourceId);
  }

  QString QuoteSource::sourceId() const { return objectName(); }

  std::optional<Quote> QuoteSource::nextQuote()
  {
    if (atEnd())
      return std::nullopt;
    return m_tape[m_next++];
  }

  bool QuoteSource::atEnd() const { return m_next >= m_tape.size(); }

} // namespace marketwatch
```

Compare it with the lab's `Node`. Same shape: `Q_OBJECT`, parent last, parent passed straight to `QObject(parent)`, a name set with `setObjectName()`. The source id *is* the object name, so `findChild()` can look sources up by id.

The tape is a `std::vector<Quote>`, taken by value and moved in. `nextQuote()` is a **pull** interface: the caller asks, the source answers, and `std::nullopt` means "nothing left". It's simple, and it's what Lesson 8 replaces with signals.

## MarketSession: the tree in practice

Here's where the lab's rules pay off. Create **`src/core/marketsession.h`**:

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
  class MarketSession : public QObject {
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
    return std::ranges::all_of(
        all, [](const QuoteSource *s) { return s->atEnd(); });
  }

} // namespace marketwatch
```

Match each function to a rule from Part A:

- **`addSource()`** is Rule 5, the `unique_ptr` hand-over: `setParent(this)`, then `release()`. Its parameter type documents "I take ownership", so callers can't keep a second owner by accident. If the id is taken, we return early, and the `unique_ptr` deletes the rejected source for us. No special cleanup code.
- **It returns a raw `QuoteSource *`.** In Qt code, a raw pointer means "here's an object; you don't own it". Use it, don't delete it.
- **`source()` and `sources()`** are `findChild()` and `findChildren()`, restricted to direct children.
- **`removeSource()`** is Rule 2: deleting a child directly is safe.
- **`allSourcesAtEnd()`** runs `std::ranges::all_of` over a `QList`. Qt containers work with standard algorithms and ranges; Lesson 19 goes further.

The session's destructor isn't even written. When the session dies, Rule 1 takes the sources with it.

## main.cpp

Create **`src/app/main.cpp`**:

```cpp
#include "marketsession.h"
#include "quotesource.h"

#include <QCoreApplication>
#include <QTimeZone>

#include <cstdio>
#include <memory>
#include <print>
#include <vector>

using namespace marketwatch;

namespace {

  // One quote at 09:15:<second> IST on an illustrative trading day.
  // Indian Standard Time is a fixed UTC+05:30, with no daylight saving.
  Quote tick(const char *symbol, Price last, std::int64_t volume, int second)
  {
    static const QTimeZone ist(5 * 3600 + 30 * 60);
    return Quote{QString::fromLatin1(symbol), last, volume,
        QDateTime(QDate(2026, 12, 4), QTime(9, 15, second), ist)};
  }

  // Two short tapes. The prices are invented for illustration.
  std::vector<Quote> equitiesTape()
  {
    return {
        tick("RELIANCE", price(1252, 40), 18400, 1),
        tick("INFY", price(1528, 10), 9200, 1),
        tick("TCS", price(3141, 55), 4100, 2),
        tick("HDFCBANK", price(998, 20), 22600, 2),
    };
  }

  std::vector<Quote> indicesTape()
  {
    return {
        tick("NIFTY 50", price(26112, 35), 0, 1),
        tick("NIFTY BANK", price(59240, 10), 0, 2),
        tick("NIFTY 50", price(26138, 80), 0, 4),
    };
  }

  void printQuote(const QString &sourceId, const Quote &quote)
  {
    std::println("{}  {:<13} {:<11} {:>7}.{:02}  vol {:>6}",
        quote.timestamp.toString("HH:mm:ss").toStdString(),
        sourceId.toStdString(), quote.symbol.toStdString(), quote.last / 100,
        quote.last % 100, quote.volume);
  }

} // namespace

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);

  std::println("MarketWatch {}", MARKETWATCH_VERSION);

  MarketSession session;
  session.addSource(
      std::make_unique<QuoteSource>("nse-equities", equitiesTape()));
  session.addSource(
      std::make_unique<QuoteSource>("nse-indices", indicesTape()));

  // A config mistake: the same id twice. The session refuses it.
  if (!session.addSource(
          std::make_unique<QuoteSource>("nse-indices", indicesTape())))
    std::println(
        stderr, "warning: duplicate source id \"nse-indices\" ignored");

  std::println("\nObject tree:");
  session.dumpObjectTree(); // Qt's built-in tree printer

  std::println("\nReplay:");
  while (!session.allSourcesAtEnd()) {
    for (QuoteSource *source: session.sources()) {
      if (const auto quote = source->nextQuote())
        printQuote(source->sourceId(), *quote);
    }
  }

  return 0;
}
```

The top half is just data: two short tapes from an NSE (National Stock Exchange of India) morning session, four quotes of shares and three of indices. The prices are invented for illustration, so please don't trade on them. `QTimeZone(5 * 3600 + 30 * 60)` is a fixed offset of UTC+05:30, Indian Standard Time. India has no daylight saving, so a fixed offset is exact.

`printQuote()` prints a price as rupees and paise by splitting it with `/ 100` and `% 100`. That's fine for the positive prices we have today; Lesson 8 replaces it with a proper formatter.

The interesting part is `main()`:

- The session lives on the stack. It's the root, so Rule 3 is satisfied, and when `main()` returns, the sources go with it.
- Each source is created with `std::make_unique` and handed to the session. Nobody calls `delete` anywhere.
- The third `addSource()` repeats an id, so the session refuses it and the rejected source is cleaned up by its `unique_ptr`.
- `dumpObjectTree()` is a debugging helper every `QObject` has. It prints the object and all its descendants. It writes through Qt's logging system (Lesson 15), which goes to `stderr`, so in Qt Creator its lines can land slightly out of order relative to `std::println`'s.

We also create a `QCoreApplication` without using it yet. Many Qt classes expect one to exist, so it's a good habit to create it first thing. Lesson 9 is all about it.

## Build and run

Open `MarketWatch/CMakeLists.txt` in Qt Creator, select your clang kit, Debug & Release targets, and build. Pick `marketwatch` as the run target (the monitor icon in the bottom-left) and run it. In a terminal, the output looks like this:

```text
MarketWatch 0.1.0
warning: duplicate source id "nse-indices" ignored

Object tree:
marketwatch::MarketSession::session
    marketwatch::QuoteSource::nse-equities
    marketwatch::QuoteSource::nse-indices

Replay:
09:15:01  nse-equities  RELIANCE       1252.40  vol  18400
09:15:01  nse-indices   NIFTY 50      26112.35  vol      0
09:15:01  nse-equities  INFY           1528.10  vol   9200
09:15:02  nse-indices   NIFTY BANK    59240.10  vol      0
09:15:02  nse-equities  TCS            3141.55  vol   4100
09:15:04  nse-indices   NIFTY 50      26138.80  vol      0
09:15:02  nse-equities  HDFCBANK        998.20  vol  22600
```

![Application Running in Terminal](images/marketwatch-run-in-terminal.png)

The tree has exactly what we expect: two sources under the session, and no trace of the duplicate.

Look at the timestamps in the replay. They jump back and forth (09:15:04, then 09:15:02). Our `while` loop takes one quote from each source in turn, as fast as it can, ignoring the tape's timing. Real feeds don't work like that. Lessons 8 and 9 fix it.

### Try it

Two quick experiments that prove the rules on the real classes:

- Add `session.removeSource("nse-equities");` before `dumpObjectTree()`. The tree shrinks to one source, and only index quotes are replayed (Rule 2).
- Give `QuoteSource` a destructor that prints its id, as `Node` did in the lab. Run again and watch both sources say goodbye after the last quote, when `main()` returns (Rule 1).

In Lesson 8 we turn checks like these into proper unit tests.

---

## Troubleshooting

**Link error: `undefined reference to 'vtable for marketwatch::QuoteSource'`** (or `undefined symbol: ...staticMetaObject`).
moc didn't run for that class. Check the header is listed in `src/core/CMakeLists.txt`. In the lab, check the `#include "lab07_objects.moc"` line at the bottom. If you added `Q_OBJECT` to an existing file, re-run CMake (**Build > Run CMake**) so AUTOMOC notices, then rebuild.

**`call to implicitly-deleted copy constructor of ...`** (or "use of deleted function").
You tried to copy or move a `QObject`, perhaps by passing it by value or storing it in a `std::vector<QuoteSource>`. Use pointers or references, or `std::vector<std::unique_ptr<QuoteSource>>` for top-level objects.

**Crash when `main()` returns, or a "double free" message.**
Something is deleted twice. Usual suspects: a stack object with a parent (Rule 3), a `unique_ptr` that still owns an object you gave a parent (Rule 5, forgot `release()`), or a `delete` on an object you don't own.

**`findChild` returns `nullptr` although the object exists.**
Check the object name matches exactly (it's case-sensitive), the class has `Q_OBJECT`, and you're not passing `Qt::FindDirectChildrenOnly` for an object deeper in the tree.

**`dumpObjectTree()` prints nothing.**
Its output goes to `stderr` through Qt's logging. Check you're looking at the whole output, and that no `QT_LOGGING_RULES` environment variable switches debug messages off. Lesson 15 explains the rules.

---

## What's next

We have a tree of objects that clean up after themselves. But `main()` is doing all the work: it pulls from each source in a loop and decides what to do with every quote. Add a price book, alerts and a logger, and that loop turns into a mess that knows about everything.

In **Lesson 8** we flip it around. Sources *announce* new quotes with **signals**, and whoever cares listens with **slots**. The lab shows signals and slots on their own; then MarketWatch gets a price book and price alerts that the sources know nothing about.

See you there.

