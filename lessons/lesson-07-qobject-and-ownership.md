# Qt 6 Core and Modern C++, Lesson 7: QObject, Ownership and Object Trees

*Part 2: Qt Core Foundations · Lesson 7 of 44*

Part 1 was all about tools. We can build, debug and test a CMake project on every OS, and LoanCalc proved it. Now we get into Qt itself.

Almost everything interesting in Qt Core sits on one class: `QObject`. Signals and slots, timers, the event loop, properties, networking, threads. All of it assumes you're working with `QObject`s. So that's where Part 2 starts.

Every lesson in Part 2 has two halves:

- **Part A: the lab.** One short program, in one file, where you watch the new concept happen. No domain code to wade through.
- **Part B: the project.** We apply the concept to **MarketWatch**, a real program that grows through all four lessons.

In this lesson, the lab shows how `QObject` ownership works, one rule at a time. Then we start MarketWatch and use those rules to organize its objects.

---

## Two kinds of classes

Before writing any code, here's the most useful idea in this lesson. Qt's C++ classes come in two flavours.

**Value types** are defined by their contents. Two `QDate`s holding 4 December 2026 are interchangeable. You copy them, compare them, put them in containers, return them from functions. `std::string`, `QString`, `QDate` and LoanCalc's `Installment` are all value types.

**Identity types** work the other way round. What matters is *which object* you're holding, not the values inside it. Picture two connections to the NSE price feed, opened with identical settings. Their data matches, yet they aren't interchangeable. Each one is its own open connection with its own lifetime, and other parts of the program hold on to *that particular* connection to get prices from it. Close one, and the other carries on.

A quick test tells the two kinds apart. Ask yourself: `"If I made a copy, would the copy be just as good as the original?"` For a `QDate`, yes. For an open network connection, **no**. A copy would have to either open a second connection or share the first one, and neither is what "copy" normally means. When copying doesn't make sense, you're looking at an identity type.

`QObject` is Qt's base class for identity types. And Qt enforces it: **`QObject` can't be copied or moved**. Its copy and move operations are deleted (Qt uses a macro called `Q_DISABLE_COPY_MOVE` for this). You handle `QObject`s through pointers and references, never by value.

Don't make everything a `QObject`. Each one carries a small overhead (a private data block on the heap, a name, a list of children, connection bookkeeping), and you lose copying. Use it when you need what it offers.

---

## What QObject gives you

Here's the list. We'll cover each item in the next four lessons.

- **Object trees**: every `QObject` can have a parent and children. A parent deletes its children when it's destroyed. That's this lesson.
- **Object names**: `objectName()` and `setObjectName()`, plus `findChild()` and `findChildren()` to look objects up in a tree. Also this lesson.
- **Signals and slots**: type-safe notifications between objects that don't know about each other. Lesson 8.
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

`Q_OBJECT` declares a handful of extra members: a static `QMetaObject` describing the class, and a few functions that return it. Somebody has to *define* those members, and that somebody is **moc**, the Meta-Object Compiler - not you, whew 😃!

`moc` is a code generator that ships with Qt. It reads your source files, finds classes with `Q_OBJECT`, and writes C++ code full of tables and glue. In Lesson 6 we saW `qt_standard_project_setup()`, which turns on CMake's **AUTOMOC**, which runs `moc` for you automatically when the build runs.

Habits to keep `moc` happy:

- Derive your **Identity Type** class from QObject (directly or indirectly - i.e. from a class that derives from `QObject` directly or indirectly).
- Always declare a `QObject` derived class in a dedicated header file (`.h`) and the implementation, if any, in a corresponding `.cpp` file. For example `feed.h` declares a `QObject` derived `Feed` class and `feed.cpp` will implement all non-inline functions. 
- **Always add `Q_OBJECT`** to a `QObject` subclass, even if you don't think you need it yet. Without it, `findChild<T>()`, signals and the class name quietly break or refuse to compile.
- **List your headers** in `qt_add_library` or `qt_add_executable`, so AUTOMOC scans them. 

We'll open up moc's output in Lesson 10. For now, treat it as a black box that makes the `Q_OBJECT` features work.

**The constructor convention.** Notice the constructor: `explicit`, with `QObject *parent = nullptr` as the **last** parameter. That's the convention throughout Qt. The parent is always last, so it reads the same everywhere. It defaults to `nullptr`, so a top-level object needs no extra argument. And `explicit` stops a stray pointer from being turned into a new object by accident.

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

> [!Note]
> As noted in previous lessons `${SRC_ROOT} is the root folder under which all projects live. Projects in each lesson (e.g. `lesson-07`) live in `${SRC_ROOT}/lesson-07 sub-folder. 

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
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Core)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
endfunction()

add_lab(lab07_objects)
```

Everything here is from Part 1. `add_lab()` is the same kind of helper function as Lesson 6's `loancalc_add_test()`: each new lab is one more `add_lab(...)` line at the bottom.

## lab07_objects.cpp

The lab uses a tiny `QObject` subclass called `Node`. It prints a `+` line when it's created and a `-` line when it's destroyed, so you can *see* who deletes what, and when. The names (session, feeds, alerts) preview the objects MarketWatch will have in Part B.

Create **`QtCoreLab/lab07_objects.h`**:

```cpp
#pragma once

#include <QObject>

#include <print>

// A QObject that announces when it's created and destroyed,
// so we can watch the ownership rules at work.
class Node : public QObject {
    Q_OBJECT
  public:
    explicit Node(const QString &name, QObject *parent = nullptr)
        : QObject(parent)
    {
      setObjectName(name);
      // why name.toStdString()? Because std::println works only with
      // std::string or const char*, not with QString
      std::println("  + {}", name.toStdString());
    }

    ~Node() override { std::println("  - {}", objectName().toStdString()); }
};
```

Create **`QtCoreLab/lab07_objects.cpp`**:

```cpp
// Lesson 7 lab: QObject ownership, one rule at a time.
#include <QObject>
#include <QPointer>
#include <QString>

#include <memory>
#include <print>

#include "lab07_objects.h"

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
        Node session("session");                    // the "parent" class object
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
        std::println("  session has {} children", session.children().size());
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

```

Open `QtCoreLab/CMakeLists.txt` in Qt Creator (**File > Open File or Project...**), pick your clang kit & targets (Debug & Release), then build and run with **Ctrl+R** (**Cmd+R** on macOS).

![QObject Example: Qt Creator with lab07_objects.cpp open and the Application Output pane showing the first two sections](images/qobject-lab1.png)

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
  session has 2 children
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

Passing a parent to the constructor puts the new object into the parent's **tree**. The parent keeps a list of its children, and each child knows its parent. **When the parent is destroyed, it deletes every child, which deletes _their_ children, and so on**, so the entire parent -> child -> grand-child -> great-grand-child... tree is deleted without you calling `delete` anywhere!

Let's focus on this code block in `Section 1`

```cpp
    section("1. A parent deletes its children");
    {
        Node session("session");                    // the "parent" class object
        auto *nse = new Node("nse-feed", &session); // children, with new
        new Node("bse-feed", &session);
        new Node("infy-alert", nse);                // a grandchild
        std::println("  session has {} children", session.children().size());
    } // only session is destroyed here; it takes the whole tree with it
```

The `session` object lives on the stack and everything else is created with `new` (on the heap). But notice one thing: all the objects created on the heap take a pointer to the `session` object as the second `parent` parameter. And that's where the magic happens - `session` keeps a list of all its chidren, and each child keeps a list of their own children (similar pattern with the `infy-alert` Node) and so on. Now when `session` goes out of scope, all it's children are automatically `deleted` - you don't have to make any explicit `delete` calls.

Look at the order of the `-` lines:

- `session` comes first. Our own `~Node()` body runs first, then `QObject`'s destructor runs and deletes the children.
- Children go in the order they were added: `nse-feed` before `bse-feed`.
- It's depth-first: `nse-feed` takes `infy-alert` with it before `bse-feed` is touched.

This is why Qt code often looks like it leaks:

```cpp
auto *feed = new Node("nse-feed", &session);
```

A naked `new` with no matching `delete`! It's fine: the parent deletes it. When you read Qt code, check for a parent argument before you shout "leak".

As a good coding practice, the `parent` object is usually created on the stack - and sometimes is a "dummy" object you don't really need, but it's there to delete all children automatically. You could have created `session` on the heap with a

```cpp
Node *session = new("session"); // NO parent object here!
```

But then you'd have to explicitly cell `delete` once to delete the parent (not for each child!). Keeping the parent on the stack is generally safer and cleaner, so long as you know that it will remain in scope (alive) as long as you need all the children.

## Rule 2: deleting a child early is safe

Now let's focus on this code block in Section 2:

```cpp
    section("2. Deleting a child early is safe");
    {
        Node session("session");
        auto *nse = new Node("nse-feed", &session);
        new Node("bse-feed", &session);
        std::println("  session has {} children", session.children().size());
        delete nse; // leaves the tree on its way out
        std::println("  session has {} child left", session.children().size());
    }
```

Here we `delete nse` while the `session` (parent) still exists. The child removes itself from its parent's list on the way out, so the session is left with one child, and at the closing brace it only deletes `bse-feed`. No double delete.

## Finding objects: findChild and findChildren

Let's focus on this `Section 3` code block in this section:

```cpp
    section("3. Finding children by name and type");
    {
        Node session("session");  // parent
        auto *nse = new Node("nse-feed", &session); // child of parent
        new Node("infy-alert", nse); // grand-child of parent
        // NOTE: plain object is not a Node, it's a QObject
        // but it is a child of session
        auto *plain = new QObject(&session); 
        plain->setObjectName("plain");

        // look for a [great-...][grand-]child by name (any dept, looks by name)
        const Node *alert = session.findChild<Node *>("infy-alert");
        std::println("  findChild(\"infy-alert\"): found, parent is {}", nameOf(alert->parent()));

        const Node *direct = session.findChild<Node *>("infy-alert", Qt::FindDirectChildrenOnly);
        std::println("  same, direct children only: {}", nameOf(direct));

        std::println("  findChildren<Node *>(): {} Nodes (the plain QObject doesn't count)",
                     session.findChildren<Node *>().size());
    }
```

Every `QObject` has an **object name**: a string, empty by default, that Qt itself never relies on. It's there for you, for debugging and for finding objects. We use `setObjectName(...)` call in the `Node`'s constructor to set the object's name, like this:

```cpp
    // code in QtCoreLab/lab07_objects.h
    explicit Node(const QString &name, QObject *parent = nullptr)
        : QObject(parent)
    {
      setObjectName(name);
      std::println("  + {}", name.toStdString());
    }
```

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

> [!Note]
> **Good Coding Practice:** Create the parent on stack (as far as possible), but create ALL childrean on heap (with `new` call)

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

- Value type? Make it a plain class or struct, not a `QObject`derived class. Ok to copy!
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

That's **MarketWatch**. Over Part 2 it grows like this:

- **Lesson 7**: quote sources owned by a session, in a `QObject` tree.
- **Lesson 8**: sources announce new prices with signals; a price book and price alerts react.
- **Lesson 9**: timers poll each source at its own pace, and back off when a source fails.
- **Lesson 10**: the meta-object system describes the running session and configures it by name.

Where do the prices come from? For now, from a **replay source**: a recorded "tape" of quotes that it plays back one at a time. Trading systems use the same trick to test against yesterday's market, and it lets us build the whole engine offline. In Part 8 we add a source that fetches live prices over HTTP, behind the same interface. In Part 6, MarketWatch's core library moves into the aggregator project.

Our tape holds a few seconds of an NSE (National Stock Exchange of India) morning session: four shares and two indices. The prices are invented for illustration. Please don't trade on them.

Today's version is deliberately small. Three classes matter, and they map straight onto the lab:

- **`QuoteSource`**: a `QObject` that produces quotes. Like `Node`, it has a name and a parent.
- **`ReplaySource`**: a `QuoteSource` that plays back a tape.
- **`MarketSession`**: the root of the tree. It owns every source, like `session` in the lab.

## Set up the project

MarketWatch uses the same layout as the end of Lesson 6: a static core library, a thin app and a tests folder.

```text
MarketWatch/
├── CMakeLists.txt
├── cmake/
│   └── ProjectWarnings.cmake
├── src/
│   ├── core/       marketwatch_core: prices, quotes, sources, the session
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

The four `CMakeLists.txt` files are Lesson 6's, with the names changed. Nothing new to learn in them, so here they are in one go.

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

**`src/core/CMakeLists.txt`**:

```cmake
qt_add_library(marketwatch_core STATIC
    price.h price.cpp
    quote.h
    quotesource.h quotesource.cpp
    replaysource.h replaysource.cpp
    sampletapes.h sampletapes.cpp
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
    consoleticker.h consoleticker.cpp
)

target_link_libraries(marketwatch PRIVATE marketwatch_core)
target_compile_definitions(marketwatch PRIVATE MARKETWATCH_VERSION="${PROJECT_VERSION}")

enable_project_warnings(marketwatch)
```

**`tests/CMakeLists.txt`**:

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

## Prices and quotes: value types

Prices are stored as whole numbers of the smallest unit (paise for shares, hundredths of a point for indices), for the same reason LoanCalc kept money in whole paise.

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

And **`src/core/price.cpp`**:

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

A `Quote` is one price update for one symbol. It's a value type, so it's a plain `struct`, not a `QObject`. Create **`src/core/quote.h`**:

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

`QDateTime` is Qt's date-and-time class. It gets a full lesson (Lesson 20). Today we only create a few and print the time part.

## QuoteSource: our first real QObject

Create **`src/core/quotesource.h`**:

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

Compare it with the lab's `Node`. Same shape: `Q_OBJECT`, parent last, parent passed straight to `QObject(parent)`, a name set with `setObjectName()`. The source id *is* the object name, so `findChild()` can look sources up by id.

The destructor is marked `override`: `QObject`'s destructor is already virtual, which is what lets a parent delete a `ReplaySource` through a plain `QObject *`.

`nextQuote()` is a **pull** interface: the caller asks, the source answers, `std::nullopt` means "nothing left". It's simple, and it's what Lesson 8 replaces with signals.

## ReplaySource and its tapes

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

`ReplaySource` has its own `Q_OBJECT`. Every class in a `QObject` hierarchy needs one, or Qt thinks a `ReplaySource` is just a `QuoteSource`.

`qsizetype` is Qt's size type: a *signed* integer the size of a pointer, used for every size and index in Qt's containers. The standard library uses the unsigned `std::size_t`. Lesson 17 explains why Qt chose signed; for now, notice the `static_cast` where the two meet.

The tapes are just data. Create **`src/core/sampletapes.h`**:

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

And **`src/core/sampletapes.cpp`**. It's long but boring, so feel free to copy and paste this one:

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

`QTimeZone(5 * 3600 + 30 * 60)` is a fixed offset of UTC+05:30, Indian Standard Time. India has no daylight saving, so a fixed offset is exact.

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

Match each function to a rule from Part A:

- **`addSource()`** is Rule 5, the `unique_ptr` hand-over: `setParent(this)`, then `release()`. Its parameter type documents "I take ownership", so callers can't keep a second owner by accident. If the id is taken, we return early, and the `unique_ptr` deletes the rejected source for us. No special cleanup code.
- **It returns a raw `QuoteSource *`.** In Qt code, a raw pointer means "here's an object; you don't own it". Use it, don't delete it.
- **`source()` and `sources()`** are `findChild()` and `findChildren()`, restricted to direct children.
- **`removeSource()`** is Rule 2: deleting a child directly is safe.
- **`allSourcesAtEnd()`** runs `std::ranges::all_of` over a `QList`. Qt containers work with standard algorithms and ranges; Lesson 19 goes further.

The session's destructor isn't even written. When the session dies, Rule 1 takes the sources with it.

## The app

Console output lives in the app, never in the core library. Create **`src/app/consoleticker.h`**:

```cpp
#pragma once

#include "quote.h"

#include <QString>

// Console output for the marketwatch app. Only the app prints.
void printQuote(const QString &sourceId, const marketwatch::Quote &quote);
```

And **`src/app/consoleticker.cpp`**:

```cpp
#include "consoleticker.h"

#include <print>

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

Create **`src/app/main.cpp`**:

```cpp
#include "consoleticker.h"
#include "marketsession.h"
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
    session.dumpObjectTree(); // Qt's built-in tree printer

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

The session lives on the stack in `main()`. It's the root, so Rule 3 is satisfied, and when `main()` returns, the sources go with it.

`dumpObjectTree()` is a debugging helper every `QObject` has. It prints the object and all its descendants. It writes through Qt's logging system (Lesson 15), which goes to `stderr`, so in Qt Creator its lines can land slightly out of order relative to `std::println`'s.

We also create a `QCoreApplication` without using it yet. Many Qt classes expect one to exist, so it's a good habit to create it first thing. Lesson 9 is all about it.

## Build and run

Open `MarketWatch/CMakeLists.txt` in Qt Creator, select your clang kit, and build. Pick `marketwatch` as the run target (the monitor icon in the bottom-left) and run it. In a terminal, the output looks like this:

```text
MarketWatch 0.1.0
warning: duplicate source id "nse-indices" ignored

Object tree:
marketwatch::MarketSession::session
    marketwatch::ReplaySource::nse-equities
    marketwatch::ReplaySource::nse-indices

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

[SCREENSHOT 2: Projects view showing MarketWatch with the marketwatch_core, marketwatch and tst_marketsession targets]

The tree has exactly what we expect: the duplicate was rejected, and its `unique_ptr` cleaned it up.

Look at the timestamps in the replay. They jump back and forth (09:15:04, then 09:15:02). Our `while` loop takes one quote from each source in turn, as fast as it can, ignoring the tape's timing. Real feeds don't work like that. Lessons 8 and 9 fix it.

## Testing the ownership rules

The lab *showed* us the rules. Tests make sure MarketWatch keeps following them. Create **`tests/tst_marketsession.cpp`**:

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

Each test pins one rule to the real classes, using `QPointer` (Rule 6) to see whether an object still exists:

- **`sessionDeletesItsSources`**: Rule 1. The `QPointer` goes null when the session's scope ends.
- **`removeSourceDeletesIt`** and **`deletingAChildDirectlyIsSafe`**: Rule 2. If the session tried to delete the source again at the closing brace, the test would crash.
- **`duplicateIdIsRejected`**: the early return in `addSource()`.

Build, then run the tests from Qt Creator's **Tests** view (**Run All Tests**), or with `ctest` exactly as in Lesson 6. Point `--test-dir` at Qt Creator's build folder (something like `build/Qt_6_12_1_Clang-Debug`; **Projects > Build Settings > Build directory** shows yours), or at a `build/terminal-debug` folder if you build from the terminal.

[SCREENSHOT 3: Qt Creator Test Results pane with all six tst_marketsession tests passing]

---

## Troubleshooting

**Link error: `undefined reference to 'vtable for marketwatch::QuoteSource'`** (or `undefined symbol: ...staticMetaObject`).
moc didn't run for that class. Check the header is listed in `src/core/CMakeLists.txt`. In the lab, check the `#include "lab07_objects.moc"` line at the bottom. If you added `Q_OBJECT` to an existing file, re-run CMake (**Build > Run CMake**) so AUTOMOC notices, then rebuild.

**`call to implicitly-deleted copy constructor of ...`** (or "use of deleted function").
You tried to copy or move a `QObject`, perhaps by passing it by value or storing it in a `std::vector<ReplaySource>`. Use pointers or references, or `std::vector<std::unique_ptr<ReplaySource>>` for top-level objects.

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

---

## Sources

All accessed December 14, 2026.

- [Object Trees & Ownership](https://doc.qt.io/qt-6.12/objecttrees.html), Qt 6.12 documentation. Parents deleting children, children leaving their parent on deletion, and the stack declaration-order example.
- [QObject Class](https://doc.qt.io/qt-6.12/qobject.html), Qt 6.12 documentation. `setParent`, `children`, `findChild`, `findChildren`, `Qt::FindDirectChildrenOnly`, `dumpObjectTree`, and why `QObject` has no copy constructor.
- [The Meta-Object System](https://doc.qt.io/qt-6.12/metaobjects.html), Qt 6.12 documentation. What `Q_OBJECT` and moc provide.
- [QPointer Class](https://doc.qt.io/qt-6.12/qpointer.html), Qt 6.12 documentation. Guarded pointers and their thread-safety limits.
- [std::weak_ptr](https://en.cppreference.com/w/cpp/memory/weak_ptr), cppreference.com. For the comparison with `QPointer`.
