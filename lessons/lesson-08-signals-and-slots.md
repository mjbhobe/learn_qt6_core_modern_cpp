# Qt 6 Core and Modern C++, Lesson 8: Signals and Slots

*Part 2: Qt Core Foundations · Lesson 8 of 44*

At the end of Lesson 7, `main()` was running the show. It pulled quotes from each source in a loop and printed them. That's fine while "print it" is the only thing we do with a quote.

Now we want more. Every quote should update a **price book** (the latest price per symbol). Price changes should be shown on screen. Later, quotes will be checked against price alerts, stored, served over HTTP and logged. If the loop in `main()` has to call all of those, it ends up knowing about every part of the system, and every new feature means editing it.

The fix is to flip the direction. A source shouldn't be asked for quotes by someone who then decides what to do with them. It should simply **announce** "here's a new quote", and anyone who cares should **listen**. That's what Qt's signals and slots are for.

Same plan as last time:

- **Part A, the lab**: one small program where a share's price changes and a few listeners react. We'll see how `connect()` works, the order slots run in, how to disconnect, and what happens when a listener dies. Then lambdas, the rules that keep them safe, and how signals compare with `std::function` callbacks.
- **Part B, MarketWatch**: sources switch from pull to push, and a price book joins the session without the sources knowing it exists. We'll test it with `QSignalSpy`.

---

# Part A: The signals lab

## Why signals and slots are a big deal

Every program of any size has the same problem: one part changes, and other parts need to know. A price moves, and the screen, the log and the alert checker all need to react. The obvious fix is to have the price code call each of them directly, but then the price code has to know about every one of them.

This is the classic **Observer Pattern**: an object keeps a list of "observers" and notifies them when something changes. Plenty of languages and libraries offer a version of it. Java has listener interfaces, C# has events, and in plain C++ you can build one from `std::function` (we'll compare later in this lesson).

The trouble is that the pattern is only a recipe, and you cook it yourself every time. Each class that wants observers needs its own list, its own "add" and "remove" functions and its own notify loop. Worse, nothing stops an observer from being destroyed while it's still on the list, and the next notification calls into a dead object. A hand-made version works for a week. Then every new class repeats the same boilerplate, and every shutdown bug leads back to an observer someone forgot to remove.

## How Qt is different

Qt builds the Observer Pattern into the framework itself, as **signals and slots**, and that removes each of those problems:

- **No list to write.** A class just declares the signals it can send. moc (Lesson 7) generates the code that keeps track of the listeners and calls them. There's no "add observer" or "remove observer" function to write, and no notify loop.
- **One line to wire things up.** Any object can listen to any signal with a single `connect()` call, made from outside both objects. The sender never knows who's listening, so adding a new listener never means editing the sender.
- **No dead observers.** When a receiver is destroyed, Qt removes its connections automatically. A signal never calls into an object that no longer exists. That's the shutdown bug from the hand-made version, gone.
- **Mistakes caught at compile time.** If a slot's arguments don't fit the signal's, the build fails instead of the program misbehaving later.

Qt adds two things a hand-made list rarely has. Signals **work across threads**: a signal emitted on one thread can run its slot on another, safely, with no locking code from you (Lesson 9 and Part 9). And they're **visible at run time**: Qt can list an object's signals, connect them by name and record them in tests (Lesson 10).

Finally, signals and slots aren't an optional extra. They've been part of Qt since its early releases in the 1990s, long before C++ had lambdas or `std::function`, and they're how Qt's own classes talk to you. A timer tells you it has fired with a signal. A network reply tells you the data has arrived with a signal. A file watcher, a child process, a finished thread: all signals. Learn this one mechanism and you can use every part of Qt the same way.

Put together, that's what lets a Qt program be built from small, independent objects that are wired together in one place. MarketWatch is about to become exactly that.

## Signals and slots in five minutes

Three pieces work together: a **signal** announces that something happened, a **slot** reacts to it, and **`connect()`** wires one to the other. We'll take them in that order, using the `Stock` class from the lab you're about to write: a share whose price can change.

### Signals: announcing a change

A **signal** is a member function you declare but never implement. You list it under `signals:` in a `Q_OBJECT` class:

```cpp
class Stock : public QObject
{
    Q_OBJECT
    // ...
signals:
    void priceChanged(const QString &symbol, qint64 paise);
};
```

You don't write a body for `priceChanged`. moc writes it for you.

To send the signal, you call it like any other member function, with the word `emit` in front. That's called **emitting** the signal, and a class emits its own signals when its state changes:

```cpp
void Stock::setPrice(qint64 paise)
{
    if (paise == m_price)
        return;                         // no change, nothing to announce
    m_price = paise;                    // 1. change the state
    emit priceChanged(m_symbol, paise); // 2. announce it
}
```

The body moc generated looks up everything connected to `priceChanged` and calls each one with the same arguments. If nothing is connected, emitting costs almost nothing and does nothing.

### Slots: reacting to a change

A **slot** is the function that gets called when a signal is emitted. In Qt 6, any member function can be a slot, and so can a free function or a lambda. A trade log that records every price looks like this:

```cpp
class TradeLog : public QObject
{
    Q_OBJECT
public slots:
    void record(const QString &symbol, qint64 paise);
};
```

The `public slots:` section marks `record` as a slot for Qt's meta-object system. With the modern `connect()` syntax below you don't strictly need it, but it tells the reader "this is meant to be connected to a signal", and Lesson 10 shows what else it buys.

### connect(): wiring them together

**`connect()`** joins a signal to a slot:

```cpp
Stock infy("INFY");
TradeLog log;
QObject::connect(&infy, &Stock::priceChanged,
                 &log, &TradeLog::record);
```

Read it as: "when `infy` emits `priceChanged`, call `log.record` with the same arguments." From now on, every `infy.setPrice(...)` that changes the price ends up in the log. `Stock` doesn't know `TradeLog` exists; only the code that calls `connect()` knows about both. The pieces:

- **sender** and **signal**, as an object pointer and a pointer to a member function,
- **receiver** and **slot**, the same way, or a receiver plus a lambda.

The compiler checks it all. If the slot's parameters don't match the signal's, you get a compile error, not a surprise at run time. Qt matches arguments by position, so the slot's parameters must follow the signal's in the same order. A slot may take *fewer* arguments than the signal, but only by dropping them from the end: for a signal `changed(int, const QString &, long)`, slots taking `(int)` or `(int, const QString &)` are fine, while `(const QString &, long)` is not. Each type must match the signal's, or convert to it implicitly. Sticking with `changed(int, const QString &, long)`:

- **`(long)` compiles.** An `int` converts to `long` with no loss, exactly as it would in a normal function call.
- **`(int, QString)` compiles.** The slot takes the string by value, so it gets its own copy of the signal's `const QString &`.
- **`(int, const QByteArray &)` fails to compile** with "Signal and slot arguments are not compatible". `QString` has no implicit conversion to `QByteArray`, so there's no way to pass the second argument.
- **`(int, const QString &, int)` compiles, and that's the trap.** A `long` converts to `int` implicitly, so Qt accepts it, but a large value gets cut down without a word. To make Qt reject conversions that can lose data, define `QT_NO_NARROWING_CONVERSIONS_IN_CONNECT`. Then that `connect()` fails to compile with "Signal and slot arguments are not compatible (narrowing)".

That check costs nothing and catches real bugs, so we switch it on for every project in the series, starting now. Two small CMake edits:

In QtCoreLab's **`CMakeLists.txt`**, add one line to `add_lab()`:

```cmake
function(add_lab name)
    qt_add_executable(${name} ${name}.h ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Core)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    target_compile_definitions(${name} PRIVATE QT_NO_NARROWING_CONVERSIONS_IN_CONNECT)
endfunction()
```

In MarketWatch's **`cmake/ProjectWarnings.cmake`**, add it to `enable_project_warnings()`, so every target that turns on our warnings gets it too:

```cmake
function(enable_project_warnings target)
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
    )
    # Reject signal/slot connections that silently lose data, such as a
    # long argument passed to an int parameter (Lesson 8).
    target_compile_definitions(${target} PRIVATE QT_NO_NARROWING_CONVERSIONS_IN_CONNECT)
endfunction()
```

Later projects copy `ProjectWarnings.cmake` from MarketWatch, so they inherit the check automatically.


### Sidebar: what are `signals`, `slots` and `emit`?

You've now seen three words that look like C++ keywords but aren't. They're macros from Qt's headers (`<QObject>` pulls them in), and each one serves two readers: the compiler and moc.

- **`signals:`** turns into `public:` for the compiler. As far as C++ is concerned, a signal is an ordinary public member function that is declared but never defined. For moc, it's a label: moc reads your header *before* the compiler does (Lesson 7), finds the `signals:` section, and writes the body of every function listed in it.
- **`slots`** (as in `public slots:`) turns into nothing for the compiler, so `public slots:` is just `public:`. moc uses it to record the functions below it as slots.
- **`emit`** also turns into nothing. `emit priceChanged(...)` and `priceChanged(...)` compile to exactly the same call. We write `emit` because it tells the reader something important is happening: every connected slot is about to run.

Some projects use the alternative spellings `Q_SIGNALS`, `Q_SLOTS` and `Q_EMIT`, to avoid clashing with other libraries that use the plain words. They mean exactly the same thing. We'll use the short forms.

### A few more facts

Six things worth knowing early, each with a short example using the `Stock` and `TradeLog` classes from above.

**1. One signal, many slots.** Connect as many receivers as you like. They're called in the order they were connected.

```cpp
QObject::connect(&infy, &Stock::priceChanged, &log, &TradeLog::record); // first
QObject::connect(&infy, &Stock::priceChanged, &printToScreen);          // second

infy.setPrice(153340); // calls log.record(), then printToScreen()
```

**2. One slot, many signals.** The same slot can listen to several senders. Here one trade log records two shares. `record()` receives the symbol with every call, so it can tell them apart.

```cpp
Stock infy("INFY");
Stock tcs("TCS");
QObject::connect(&infy, &Stock::priceChanged, &log, &TradeLog::record);
QObject::connect(&tcs, &Stock::priceChanged, &log, &TradeLog::record);

infy.setPrice(153340); // log records INFY
tcs.setPrice(314155);  // log records TCS
```

**3. Signals can connect to signals.** Emitting the first emits the second, with the same arguments. That's handy for forwarding: a `Portfolio` can pass on the price changes of the shares it holds, so the rest of the program listens to one portfolio instead of every share.

```cpp
class Portfolio : public QObject
{
    Q_OBJECT
signals:
    void holdingPriceChanged(const QString &symbol, qint64 paise);
};

Portfolio portfolio;
QObject::connect(&infy, &Stock::priceChanged,
                 &portfolio, &Portfolio::holdingPriceChanged); // signal to signal
QObject::connect(&portfolio, &Portfolio::holdingPriceChanged,
                 &log, &TradeLog::record);

infy.setPrice(153340); // infy emits, portfolio emits, log records
```

**4. Within one thread, a connection is a plain function call.** `emit` calls each slot right there, and returns when they're all done. No queue, no magic. (Across threads it's different. Lesson 9 introduces the queued version and Part 9 uses it.)

```cpp
void Stock::setPrice(qint64 paise)
{
    // ...
    m_price = paise;
    emit priceChanged(m_symbol, paise); // log.record() and printToScreen() run here...
    std::println("done");               // ...and only then does this line run
}
```

**5. Signals are public.** In Qt 5 and 6, the `signals:` section is public, so anyone can connect to them, and technically anyone can emit them. By convention, only the class itself (and its subclasses) emits its signals.

```cpp
infy.setPrice(153340); // right: change the state, and Stock emits

// compiles, but don't: every listener now
// believes INFY trades at 0.01, and
// infy.price() still says 1533.40
emit infy.priceChanged("INFY", 1); 
```

**6. Slots can be public, protected or private.** With the function-pointer `connect()` we use, normal C++ access rules apply: code can only write `&PriceWatcher::onPriceChanged` where it's allowed to see that function. A public slot can be connected by anyone. A private slot can only be connected from inside its own class, usually in the constructor:

```cpp
class PriceWatcher : public QObject
{
    Q_OBJECT

public:
    explicit PriceWatcher(Stock *stock, QObject *parent = nullptr)
        : QObject(parent)
    {
        // Fine: we're inside PriceWatcher, so the private slot is visible.
        connect(stock, &Stock::priceChanged, this, &PriceWatcher::onPriceChanged);
    }

private slots:
    void onPriceChanged(const QString &symbol, qint64 paise);
};

// Outside the class, this fails to compile with
// "'onPriceChanged' is a private member of 'PriceWatcher'":
// QObject::connect(&infy, &Stock::priceChanged, &watcher, &PriceWatcher::onPriceChanged);
```

Make a slot public when outside code is meant to wire it up (that's most of ours), and private when it's an internal detail of the class. One caveat: the meta-object system ignores access, so a private slot can still be called *by name* through the old string syntax or `QMetaObject::invokeMethod()` (Lesson 10). Qt Test relies on exactly that: it finds and runs the test functions you list under `private slots:`.

---

## The lab program

Add one line to the bottom of **`QtCoreLab/CMakeLists.txt`**:

```cmake
add_lab(lab08_signals)
```

Each lab is a header and a source file, the same way you'd organize any real Qt code: the classes are *declared* in the `.h` and *implemented* in the `.cpp`. Because the `Q_OBJECT` classes live in a header that CMake knows about, AUTOMOC finds them and runs moc for us. No extra `#include` of a `.moc` file is needed.

Create **`QtCoreLab/lab08_signals.h`**:

```cpp
#pragma once

#include <QObject>
#include <QString>

// The sender: one share and its last traded price. Change the price
// through setPrice(), and the Stock tells everyone who's listening.
class Stock : public QObject {
    Q_OBJECT
  public:
    explicit Stock(const QString &symbol, QObject *parent = nullptr);

    QString symbol() const;
    qint64 price() const;
    void setPrice(qint64 paise);

  signals:
    void priceChanged(const QString &symbol, qint64 paise);
  private:
    QString m_symbol;
    qint64 m_price = 0;
};

// A receiver with an ordinary member function as its slot.
class TradeLog : public QObject {
    Q_OBJECT

  public slots:
    void record(const QString &symbol, qint64 paise);
};

// A free function can be a slot too.
void printToScreen(const QString &symbol, qint64 paise);
```

Then **`QtCoreLab/lab08_signals.cpp`**, with the implementations and `main()`:

```cpp
#include "lab08_signals.h"

#include <format>
#include <print>
#include <string>

namespace {

  // Prices in paise, as in MarketWatch. 153340 -> "1533.40"
  std::string rupees(qint64 paise)
  {
    return std::format("{}.{:02}", paise / 100, paise % 100);
  }

} // namespace

// ---- Stock ----

Stock::Stock(const QString &symbol, QObject *parent)
    : QObject(parent),
      m_symbol(symbol)
{
}

QString Stock::symbol() const { return m_symbol; }

qint64 Stock::price() const { return m_price; }

void Stock::setPrice(qint64 paise)
{
  if (paise == m_price) {
    std::println("  setPrice({}): same price, no signal", rupees(paise));
    return; // nothing changed, so there's nothing to announce
  }

  m_price = paise; // 1. change the state

  std::println("  setPrice({}) emits...", rupees(paise));
  emit priceChanged(m_symbol, paise); // 2. announce the change
  std::println("  ...and emit has returned");
}

// ---- TradeLog ----

void TradeLog::record(const QString &symbol, qint64 paise)
{
  std::println("    [log] {} at {}", symbol.toStdString(), rupees(paise));
}

// ---- A free-function slot ----

void printToScreen(const QString &symbol, qint64 paise)
{
  std::println("    [screen] {} {}", symbol.toStdString(), rupees(paise));
}

// ---- The lab ----

namespace {

  void section(const char *title) { std::println("\n== {} ==", title); }

} // namespace

int main()
{
  Stock infy("INFY");

  section("1. Change the price, and three kinds of slot react");
  TradeLog log;
  QObject::connect(&infy, &Stock::priceChanged, &log, &TradeLog::record);
  QObject::connect(&infy, &Stock::priceChanged, &printToScreen);
  QObject::connect(&infy, &Stock::priceChanged, &log,
      [](const QString &symbol) { // fewer parameters is fine
        std::println(
            "    [lambda] something happened to {}", symbol.toStdString());
      });
  infy.setPrice(152810);
  infy.setPrice(152810); // the same price again

  section("2. Disconnecting with the connection handle");
  const QMetaObject::Connection extra =
      QObject::connect(&infy, &Stock::priceChanged, &log,
          [] { std::println("    [extra] temporary listener"); });
  infy.setPrice(153095);
  QObject::disconnect(extra);
  std::println("  (extra listener disconnected)");
  infy.setPrice(153340);

  section("3. A destroyed receiver is disconnected automatically");
  {
    TradeLog shortLived;
    QObject::connect(&infy, &Stock::priceChanged, &shortLived,
        [](const QString &) { std::println("    [short-lived] still here"); });
    infy.setPrice(153120);
  } // shortLived is destroyed, and its connections with it
  infy.setPrice(152960);

  section("4. A connection that fires once");
  QObject::connect(
      &infy, &Stock::priceChanged, &log,
      [] { std::println("    [once] runs for the first change only"); },
      Qt::SingleShotConnection);
  infy.setPrice(153400);
  infy.setPrice(153250);

  std::println("\nDone.");
  return 0;
}

```

Two classes and a free function, all tiny. `TradeLog` has one slot, and `printToScreen()` is a plain function. Prices are in paise, as they'll be in MarketWatch.

The one to study is `Stock`. It shows the pattern you'll see in almost every Qt class, and in most of Qt's own documentation:

1. **The state is private.** A `Stock` holds its last price in `m_price`. Nobody outside can change it directly.
2. **A setter changes it.** `setPrice()` is the only way in.
3. **The setter emits a signal, but only on a real change.** If the new price equals the old one, it returns quietly. Otherwise it stores the new price first, then emits `priceChanged`.
4. **Whoever cares reacts.** The `Stock` doesn't know who's listening, or whether anyone is.

Change the state, emit the signal, listeners react. Hold on to that order: store first, emit second. It matters, and it comes back in Part B. The two `println` calls around the `emit` let us watch exactly when the listeners run.

Save both files. Qt Creator re-runs CMake and a `lab08_signals` target appears. Select it as the run target and run it:

```text

== 1. Change the price, and three kinds of slot react ==
  setPrice(1528.10) emits...
    [log] INFY at 1528.10
    [screen] INFY 1528.10
    [lambda] something happened to INFY
  ...and emit has returned
  setPrice(1528.10): same price, no signal

== 2. Disconnecting with the connection handle ==
  setPrice(1530.95) emits...
    [log] INFY at 1530.95
    [screen] INFY 1530.95
    [lambda] something happened to INFY
    [extra] temporary listener
  ...and emit has returned
  (extra listener disconnected)
  setPrice(1533.40) emits...
    [log] INFY at 1533.40
    [screen] INFY 1533.40
    [lambda] something happened to INFY
  ...and emit has returned

== 3. A destroyed receiver is disconnected automatically ==
  setPrice(1531.20) emits...
    [log] INFY at 1531.20
    [screen] INFY 1531.20
    [lambda] something happened to INFY
    [short-lived] still here
  ...and emit has returned
  setPrice(1529.60) emits...
    [log] INFY at 1529.60
    [screen] INFY 1529.60
    [lambda] something happened to INFY
  ...and emit has returned

== 4. A connection that fires once ==
  setPrice(1534.00) emits...
    [log] INFY at 1534.00
    [screen] INFY 1534.00
    [lambda] something happened to INFY
    [once] runs for the first change only
  ...and emit has returned
  setPrice(1532.50) emits...
    [log] INFY at 1532.50
    [screen] INFY 1532.50
    [lambda] something happened to INFY
  ...and emit has returned

Done.
```

[SCREENSHOT 1: Qt Creator with lab08_signals.cpp open and the output of section 1 visible]

## What the lab shows

**Section 1: one change, three kinds of slot.** `setPrice()` changes the price and emits, and the same signal reaches a member function (`TradeLog::record`), a free function (`printToScreen`) and a lambda. They run in the order they were connected. The lambda takes only the symbol: a slot may ignore trailing arguments. Then we set the same price again, and nothing happens: no change, no signal. That guard keeps listeners from doing pointless work, and in bigger programs it stops two objects that update each other from bouncing the same value back and forth forever.

Now look at where `...and emit has returned` appears: after *all* the slots. That's the most important thing in this lab. **Within one thread, `emit` is a plain, nested function call.** Every connected slot runs, to completion, before `emit` returns. There's no queue and no background thread.

**Section 2: disconnecting by hand.** `connect()` returns a `QMetaObject::Connection`. Keep it, and `QObject::disconnect(connection)` removes exactly that connection. The next price no longer reaches the extra listener.

**Section 3: automatic disconnection.** `shortLived` is a receiver on the stack inside a block. While it exists, it hears the price change. When it's destroyed at the closing brace, Qt removes every connection it was part of, so the next price change never tries to call a dead object. You'd have to build this yourself with callbacks.

**Section 4: one-shot connections.** `Qt::SingleShotConnection` (new in Qt 6.0) disconnects itself after the first call. Perfect for "do this the first time X happens".

There's one more flag worth knowing: **`Qt::UniqueConnection`** refuses to create a duplicate of an existing connection between the same sender, signal, receiver and slot. Useful when setup code might run twice and you'd otherwise get every slot called twice. It only works with member-function slots, not lambdas, because two lambdas are never "the same".

## Lambdas: the rules

Lambdas make connections short and readable. They also make it easy to shoot yourself in the foot. Three rules.

**1. Always pass a context object.** There's a shorter overload without one:

```cpp
// Don't: no context object
QObject::connect(source, &QuoteSource::quoteReceived,
    [&book](const Quote &quote) { book.applyQuote(quote); });
```

This connection lives as long as `source` does. If `book` is destroyed first, the next quote calls into a dead object. With `book` as the context object, Qt would have dropped the connection when the book died. Clang-Tidy and Qt Creator's Clazy checks will warn you about the context-less form; listen to them.

**2. The context object should own what you capture.** If the lambda captures `this`, pass `this` as the context. If it captures a pointer to some other object, pass that object. `PollScheduler` in the next lesson is full of `[this, ...]` lambdas with `this` as the context.

**3. Capture small things by value.** In MarketWatch's `main()` in Part B, we'll capture a source id, a `QString`, by value. Copies of Qt's strings are cheap (Lesson 11 explains implicit sharing), and a copy can't dangle.

---

## Overloaded signals, and the old syntax

Two things you'll run into in other people's code.

**Overloaded signals.** If a class has two signals with the same name and different parameters, `&Class::signalName` is ambiguous and `connect()` won't compile. Pick one with `qOverload`:

```cpp
connect(sender, qOverload<int>(&Sender::valueChanged), receiver, &Receiver::onValue);
```

Qt 6 removed most overloaded signals from its own classes, so you'll mainly see this with older classes or third-party code. Don't overload your own signals; give them different names.

**String-based connections.** Older Qt code connects like this:

```cpp
connect(source, SIGNAL(quoteReceived(marketwatch::Quote)), book, SLOT(applyQuote(marketwatch::Quote)));
```

`SIGNAL()` and `SLOT()` turn the signatures into strings that are matched *at run time*. A typo compiles fine and then fails with a warning in the console, and you only find out when nothing happens. Lambdas aren't possible either. Recognize it, and convert it when you touch that code. We won't use it.

---

## Qt vs the standard library: std::function callbacks

The standard library has no signals. The closest thing is a callback: a `std::function` member that the producer calls.

```cpp
class CallbackReplaySource
{
public:
    std::function<void(const Quote &)> onQuote;

    void poll()
    {
        // ...
        if (onQuote)
            onQuote(quote);
    }
};
```

That's simple, fast, and needs no moc. For a single listener in plain C++ code, it's a perfectly good design. But compare what we've been relying on today:

- **One listener only.** A second `onQuote = ...` replaces the first. For many listeners you build a `std::vector<std::function<...>>`, and now you need a way to remove one, which means handing out ids or tokens.
- **No lifetime tracking.** If the lambda captured a pointer to the price book and the book is destroyed, the next call is undefined behaviour. Signals with a context object drop the connection automatically.
- **No thread awareness.** The callback runs on whatever thread calls `poll()`. Qt's queued connections can deliver the call on the receiver's thread instead (Part 9).
- **No introspection.** Nothing at run time knows which callbacks exist. Qt can list signals, connect by name and spy on them in tests.

Libraries like Boost.Signals2 add multi-listener signals and connection tracking to plain C++, if you need them outside Qt. In Qt code, use signals for anything that crosses object boundaries. Use `std::function` for genuine one-off callbacks: a comparator, a filter predicate, a "how to format this cell" hook. MarketWatch's core uses signals between its `QObject`s and `std::function` nowhere, and that's the right balance for it.

---

# Part B: MarketWatch talks

Now let's put signals to work. By the end of this part, the sources will announce their quotes, and a new `PriceBook` will keep the latest price per symbol and announce every move. The sources won't know the book exists.

Here's everything we touch today. Two new classes' worth of files, and the rest are small edits:

- **Changed:** `quotesource.h/.cpp` (pull becomes push), `marketsession.h/.cpp` (owns the book), `main.cpp` (listens), and the CMake files.
- **New:** `pricebook.h/.cpp`, plus a `tests` folder with one test file.

## From pull to push

Let's rework `QuoteSource`. Instead of `nextQuote()` returning a quote, `poll()` asks the source for its next quote, and the result comes out of a signal.

Why does `poll()` returns `void`? Our tape could return its quote straight away. A network source can't: it sends an HTTP request, and the answer arrives some time later, maybe half a second, maybe never. If the interface is "call `poll()`, results arrive by signal", both kinds of source fit it. We're designing for Part 8 today.

Replace **`src/core/quotesource.h`** with:

```cpp
#pragma once

#include "quote.h"

#include <QObject>
#include <QString>

#include <cstddef>
#include <vector>

namespace marketwatch {

  // A feed of quotes. For now it plays back a recorded "tape", one quote
  // per poll, so we can build the whole engine offline.
  class QuoteSource : public QObject {
      Q_OBJECT
    public:
      QuoteSource(const QString &sourceId, std::vector<Quote> tape,
          QObject *parent = nullptr);

      // The id doubles as the QObject's objectName, so findChild() can use it.
      QString sourceId() const;

      // Asks for the next quote. The answer arrives through quoteReceived()
      // instead of a return value, so whoever cares can listen.
      void poll();
      bool atEnd() const;

    signals:
      void quoteReceived(const marketwatch::Quote &quote);
      void exhausted();
    private:
      std::vector<Quote> m_tape;
      std::size_t m_next = 0;
  };

} // namespace marketwatch

```

The two signals:

- **`quoteReceived(quote)`** fires for every quote the source produces.
- **`exhausted()`** fires once, when the source has nothing more to give. A tape runs out at its end; a live source never does.

### Spell out the namespace in signal signatures

Notice `const marketwatch::Quote &` in the signal, even though we're already inside `namespace marketwatch`. Inside C++, the short name would work. But moc also records each signal's signature *as text*, and some parts of Qt match those strings: queued connections (Lesson 9), `QSignalSpy` (later today), and the meta-object functions in Lesson 10. Writing the full name in signal and slot signatures keeps those string matches reliable. Make it a habit for any type that lives in a namespace.

### poll() emits instead of returning

In **`src/core/quotesource.cpp`**, replace `nextQuote()` with `poll()`:

```cpp
void QuoteSource::poll()
{
    if (atEnd())
        return;

    const Quote quote = m_tape[m_next++];
    emit quoteReceived(quote);

    if (atEnd())
        emit exhausted();
}
```

We advance `m_next` *before* emitting. Remember that `emit` calls every connected slot right now, before it returns. If a slot calls back into this source (say, it checks `atEnd()`), it should see the source in its new state, not halfway through an update. **Update your state first, then emit**, exactly like the lab's `Stock::setPrice()`. That rule will come up again in a minute.

`exhausted()` fires exactly once: after the last quote. Polling again after that does nothing.

---

## The price book

The price book keeps the latest quote for each symbol, from any source. It needs to tell others when a price changes, so it's a `QObject`, add this new class to `src/core/pricebook.h`.

Create **`src/core/pricebook.h`**:

```cpp
#pragma once

#include "quote.h"

#include <QHash>
#include <QObject>
#include <QStringList>

#include <optional>

namespace marketwatch {

  // The latest quote for every symbol we've seen, from any source.
  class PriceBook : public QObject {
      Q_OBJECT
    public:
      explicit PriceBook(QObject *parent = nullptr);

      std::optional<Quote> latest(const QString &symbol) const;
      QStringList symbols() const; // sorted

    public slots:
      void applyQuote(const marketwatch::Quote &quote);

    signals:
      // Emitted for every applied quote. For a symbol's first quote,
      // previous equals current.
      void priceChanged(const QString &symbol, marketwatch::Price previous,
          marketwatch::Price current);
    private:
      QHash<QString, Quote> m_latest;
  };

} // namespace marketwatch

```

And **`src/core/pricebook.cpp`**:

```cpp
#include "pricebook.h"

namespace marketwatch {

  PriceBook::PriceBook(QObject *parent)
      : QObject(parent)
  {
    setObjectName("price-book");
  }

  std::optional<Quote> PriceBook::latest(const QString &symbol) const
  {
    const auto it = m_latest.constFind(symbol);
    if (it == m_latest.constEnd())
      return std::nullopt;
    return *it;
  }

  QStringList PriceBook::symbols() const
  {
    QStringList result = m_latest.keys();
    result.sort();
    return result;
  }

  void PriceBook::applyQuote(const Quote &quote)
  {
    if (quote.symbol.isEmpty())
      return; // a malformed update; nothing sensible to file it under

    const auto it = m_latest.constFind(quote.symbol);
    const Price previous = (it == m_latest.constEnd()) ? quote.last : it->last;

    // Update our state first, then announce it. A slot connected to
    // priceChanged may call latest() and must see the new quote.
    m_latest.insert(quote.symbol, quote);
    emit priceChanged(quote.symbol, previous, quote.last);
  }

} // namespace marketwatch

```

`QHash<QString, Quote>` is Qt's hash map, the cousin of `std::unordered_map`. So far we've kept our own data in STL containers (such as `std::vector<T>`), and only used Qt's (like the `QList` from `findChildren()`) where a Qt function hands one back. Qe are using a Qt container `QHash<..>` here as the key is a `QString` (a Qt class). Qt gives `QString` a hash function that `QHash` uses out of the box, and `PriceBook` grows into a heavy user of Qt's maps in Lesson 18, where we compare `QHash` with `std::unordered_map` properly. Until then, treat it as "a hash map from symbol to quote". `constFind()` is like `find()` but never makes a private copy of the data behind the scenes; again, Lesson 18.

Look at `applyQuote()`. It's a public slot, so it's a normal function too: tests can call it directly. It's the lab's `setPrice()` pattern again: it updates `m_latest` first and **then** emits `priceChanged`. A slot listening to `priceChanged` might call `latest(symbol)`, and it must get the new quote, not the old one.

`priceChanged` carries the previous and current price, so listeners can see how far the price moved. For a symbol's very first quote there's no previous price, so we send the current price twice. That's documented in the header.

Add the new files to **`src/core/CMakeLists.txt`**:

```cmake
qt_add_library(marketwatch_core STATIC
    quote.h
    quotesource.h quotesource.cpp
    pricebook.h pricebook.cpp
    marketsession.h marketsession.cpp
)

target_include_directories(marketwatch_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(marketwatch_core PUBLIC Qt6::Core)

enable_project_warnings(marketwatch_core)
```

---

## Wiring it up in the session

The session already owns the sources. Now it also owns the book, and connects every source to it.

Replace **`src/core/marketsession.h`**:

```cpp
#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

namespace marketwatch {

  class PriceBook;
  class QuoteSource;

  // The root of a running session. Owns the sources and the price book
  // through Qt's parent-child tree, and connects them.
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

      PriceBook *priceBook() const;
    private:
      PriceBook *m_book = nullptr; // child, owned by the tree
  };

} // namespace marketwatch

```

And **`src/core/marketsession.cpp`**:

```cpp
#include "marketsession.h"

#include "pricebook.h"
#include "quotesource.h"

#include <algorithm>

namespace marketwatch {

  MarketSession::MarketSession(QObject *parent)
      : QObject(parent),
        m_book(new PriceBook(this))
  {
    setObjectName("session");
  }

  QuoteSource *MarketSession::addSource(std::unique_ptr<QuoteSource> source)
  {
    if (!source || this->source(source->sourceId()) != nullptr)
      return nullptr; // unique_ptr deletes the rejected source

    source->setParent(this);               // the session owns it from here...
    QuoteSource *added = source.release(); // ...so the unique_ptr lets go

    // Every quote from every source goes into the price book.
    connect(added, &QuoteSource::quoteReceived, m_book, &PriceBook::applyQuote);
    return added;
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

  PriceBook *MarketSession::priceBook() const { return m_book; }

} // namespace marketwatch

```

Two changes from Lesson 7:

- **The constructor creates the book** as a child: `m_book(new PriceBook(this))`. Passing `this` as a parent in the initializer list is fine; by the time the members are initialized, the `QObject` part of the session is fully built. Lesson 7's tree does the cleanup.
- **`addSource()` connects** each new source's `quoteReceived` to the book's `applyQuote`. One line, and every quote from every source reaches the book.

The sources don't know the book exists, and the book doesn't know where quotes come from. Only the session, which builds the system, knows how the parts fit. That's the decoupling we were after.

---

## The app

Replace **`src/app/main.cpp`**:

```cpp
#include "marketsession.h"
#include "pricebook.h"
#include "quotesource.h"

#include <QCoreApplication>
#include <QTimeZone>

#include <cstdio>
#include <cstdlib>
#include <format>
#include <memory>
#include <print>
#include <string>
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
        tick("RELIANCE", price(1250, 85), 12100, 3),
        tick("INFY", price(1530, 95), 7800, 4),
        tick("TCS", price(3141, 55), 3900, 4), // unchanged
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

  // "1252.40", "-1.55"
  std::string formatPrice(Price value)
  {
    const Price magnitude = std::llabs(value);
    return std::format(
        "{}{}.{:02}", value < 0 ? "-" : "", magnitude / 100, magnitude % 100);
  }

  void printQuote(const QString &sourceId, const Quote &quote)
  {
    std::println("{}  {:<13} {:<11} {:>9}  vol {:>6}",
        quote.timestamp.toString("HH:mm:ss").toStdString(),
        sourceId.toStdString(), quote.symbol.toStdString(),
        formatPrice(quote.last), quote.volume);
  }

  void printMove(const QString &symbol, Price previous, Price current)
  {
    if (previous == current)
      return; // a first quote, or no change: nothing moved
    std::println("          {} moved {}{}", symbol.toStdString(),
        current > previous ? "+" : "", formatPrice(current - previous));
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

  // The app's own listeners. The session has already connected every
  // source to the price book; we add printing on top.
  for (QuoteSource *source: session.sources()) {
    const QString id = source->sourceId();
    QObject::connect(source, &QuoteSource::quoteReceived, source,
        [id](const Quote &quote) { printQuote(id, quote); });
  }
  QObject::connect(session.priceBook(), &PriceBook::priceChanged, &printMove);

  std::println("\nObject tree:");
  session.dumpObjectTree(); // Qt's built-in tree printer

  std::println("\nReplay:");
  while (!session.allSourcesAtEnd()) {
    for (QuoteSource *source: session.sources())
      source->poll();
  }

  std::println("\nLatest prices:");
  for (const QString &symbol: session.priceBook()->symbols())
    std::println("  {:<11} {:>9}", symbol.toStdString(),
        formatPrice(session.priceBook()->latest(symbol)->last));

  return 0;
}

```

What changed since Lesson 7:

- **The equities tape is a little longer**, so RELIANCE and INFY get a second quote and their prices move. TCS gets a second quote at the same price, to show that "no move" is reported as no move.
- **`formatPrice()`** replaces the inline `/ 100` and `% 100`, and handles negative numbers, because a price *change* can be negative.
- **`printMove()`** is a new listener for the book's `priceChanged`.
- **The replay loop just calls `poll()`.** It no longer knows what happens to the quotes.
- At the end, we read the **latest prices** back from the book.

There are two kinds of `connect` here.

**A lambda with a context object:**

```cpp
QObject::connect(source, &QuoteSource::quoteReceived, source,
    [id](const Quote &quote) { printQuote(id, quote); });
```

The third argument, `source`, is the **context object**. It plays the receiver's role for a lambda. When the context object is destroyed, Qt removes the connection, so the lambda can never run after it. Here the source is both sender and context, which is fine.

**A free function:**

```cpp
QObject::connect(session.priceBook(), 
    &PriceBook::priceChanged, &printMove);
```

No receiver object at all. A free function has no lifetime to track, so that's safe.

### Build and run

Build and run. In a terminal, the output looks like this:

```text
MarketWatch 0.1.0

Object tree:
marketwatch::MarketSession::session
    marketwatch::PriceBook::price-book
    marketwatch::QuoteSource::nse-equities
    marketwatch::QuoteSource::nse-indices

Replay:
09:15:01  nse-equities  RELIANCE      1252.40  vol  18400
09:15:01  nse-indices   NIFTY 50     26112.35  vol      0
09:15:01  nse-equities  INFY          1528.10  vol   9200
09:15:02  nse-indices   NIFTY BANK   59240.10  vol      0
09:15:02  nse-equities  TCS           3141.55  vol   4100
          NIFTY 50 moved +26.45
09:15:04  nse-indices   NIFTY 50     26138.80  vol      0
          RELIANCE moved -1.55
09:15:03  nse-equities  RELIANCE      1250.85  vol  12100
          INFY moved +2.85
09:15:04  nse-equities  INFY          1530.95  vol   7800
09:15:04  nse-equities  TCS           3141.55  vol   3900

Latest prices:
  INFY          1530.95
  NIFTY 50     26138.80
  NIFTY BANK   59240.10
  RELIANCE      1250.85
  TCS           3141.55
```

The object tree now has the price book next to the sources. RELIANCE, INFY and NIFTY 50 move; TCS's second quote has the same price, so `printMove()` stays quiet.

![Qt Creator Application Output pane showing the replay with the "moved" lines](images/qt-creator-mw08-output.png)

---

## Testing with Qt Test and QSignalSpy

MarketWatch gets its tests folder today, set up exactly like LoanCalc's in Lesson 6.

### Set up the tests folder

Create the folder: `mkdir MarketWatch/tests` (or `New-Item -ItemType Directory MarketWatch\tests` in PowerShell).

Replace **`MarketWatch/CMakeLists.txt`**. Compared with Lesson 7, it adds the `Test` component, the `MARKETWATCH_BUILD_TESTS` option and the `tests` folder:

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

# new entry --------
option(MARKETWATCH_BUILD_TESTS "Build the MarketWatch unit tests" ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Test)
qt_standard_project_setup()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ProjectWarnings)

add_subdirectory(src/core)
add_subdirectory(src/app)

# new entries --------
if(MARKETWATCH_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
```

Create **`tests/CMakeLists.txt`**, Lesson 6's helper function with the names changed:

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

### tst_marketsession.cpp

How do you test that something emits a signal? Connect a **`QSignalSpy`** to it. A spy records every emission, with its arguments, and lets the test inspect them afterwards. It's part of Qt Test.

Create **`tests/tst_marketsession.cpp`**:

```cpp
#include "marketsession.h"
#include "pricebook.h"
#include "quotesource.h"

#include <QPointer>
#include <QSignalSpy>
#include <QTest>

#include <memory>
#include <vector>

using namespace marketwatch;

namespace {

  Quote quoteFor(const char *symbol, Price last)
  {
    return Quote{QString::fromLatin1(symbol), last, 100, {}};
  }

  // A short tape: two index updates. Prices are illustrative.
  std::vector<Quote> indicesTape()
  {
    return {
      quoteFor("NIFTY 50", price(26112, 35)),
      quoteFor("NIFTY BANK", price(59240, 10)),
    };
  }

} // namespace

class TestMarketSession : public QObject {
    Q_OBJECT

  private slots:
    // Ownership (Lesson 7)
    void sessionDeletesItsSources();
    void duplicateIdIsRejected();
    void removeSourceDeletesIt();
    void deletingAChildDirectlyIsSafe();
    void findsSourceById();

    // Signals (Lesson 8)
    void pollEmitsEachQuoteThenExhausted();
    void quotesReachThePriceBook();
    void priceBookReportsTheMove();
};

void TestMarketSession::sessionDeletesItsSources()
{
  QPointer<QuoteSource> watcher;
  {
    MarketSession session;
    watcher = session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesTape()));
    QVERIFY(!watcher.isNull());
    QCOMPARE(watcher->parent(), &session);
  } // session destroyed here, and its children with it

  QVERIFY(watcher.isNull());
}

void TestMarketSession::duplicateIdIsRejected()
{
  MarketSession session;
  QVERIFY(session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesTape())));
  QCOMPARE(session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesTape())), nullptr);
  QCOMPARE(session.sources().size(), 1);
}

void TestMarketSession::removeSourceDeletesIt()
{
  MarketSession session;
  QPointer<QuoteSource> indices =
    session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesTape()));

  QVERIFY(session.removeSource("nse-indices"));
  QVERIFY(indices.isNull());
  QVERIFY(session.sources().isEmpty());
  QVERIFY(!session.removeSource("nse-indices")); // already gone
}

void TestMarketSession::deletingAChildDirectlyIsSafe()
{
  MarketSession session;
  QuoteSource *indices =
    session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesTape()));

  delete indices; // the child tells its parent on the way out
  QVERIFY(session.sources().isEmpty());
} // no double delete when session goes out of scope

void TestMarketSession::findsSourceById()
{
  MarketSession session;
  session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesTape()));

  QVERIFY(session.source("nse-indices") != nullptr);
  QCOMPARE(session.source("nse-futures"), nullptr);
}

void TestMarketSession::pollEmitsEachQuoteThenExhausted()
{
  QuoteSource source("nse-indices", indicesTape());
  QSignalSpy quotes(&source, &QuoteSource::quoteReceived);
  QSignalSpy exhausted(&source, &QuoteSource::exhausted);

  for (int i = 0; i < 5; ++i) // more polls than the tape has quotes
    source.poll();

  QCOMPARE(quotes.count(), 2);
  QCOMPARE(exhausted.count(), 1); // once, not once per extra poll

  // Each recorded emission is a list of the signal's arguments.
  const auto first = quotes.first().at(0).value<Quote>();
  QCOMPARE(first.symbol, QString("NIFTY 50"));
}

void TestMarketSession::quotesReachThePriceBook()
{
  MarketSession session;
  QuoteSource *indices =
    session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesTape()));

  indices->poll();
  indices->poll();

  QCOMPARE(session.priceBook()->symbols(), QStringList({"NIFTY 50", "NIFTY BANK"}));
  QCOMPARE(session.priceBook()->latest("NIFTY BANK")->last, price(59240, 10));
}

void TestMarketSession::priceBookReportsTheMove()
{
  PriceBook book;
  QSignalSpy changes(&book, &PriceBook::priceChanged);

  book.applyQuote(quoteFor("INFY", price(1528, 10)));
  book.applyQuote(quoteFor("INFY", price(1530, 95)));

  QCOMPARE(changes.count(), 2);
  // First quote: previous equals current.
  QCOMPARE(changes.at(0).at(1).value<Price>(), price(1528, 10));
  // Second quote: previous is the old price, current the new one.
  QCOMPARE(changes.at(1).at(1).value<Price>(), price(1528, 10));
  QCOMPARE(changes.at(1).at(2).value<Price>(), price(1530, 95));
}

QTEST_APPLESS_MAIN(TestMarketSession)
#include "tst_marketsession.moc"

```

The tests build their own tiny tape of two quotes, so they don't depend on the data in `main.cpp`.

The first five tests turn Lesson 7's ownership rules into checks on the real classes, using `QPointer` (Rule 6) to see whether an object still exists:

- **`sessionDeletesItsSources`**: Rule 1. The `QPointer` goes null when the session's scope ends.
- **`removeSourceDeletesIt`** and **`deletingAChildDirectlyIsSafe`**: Rule 2. If the session tried to delete the source again at the closing brace, the test would crash.
- **`duplicateIdIsRejected`**: the early return in `addSource()`.
- **`findsSourceById`**: `findChild()` by object name.

The last three are about signals:

- **`pollEmitsEachQuoteThenExhausted`** spies on both of the source's signals. A spy is a list of emissions, and each emission is a `QList<QVariant>`, one entry per signal argument. `QVariant` is Qt's "holds any type" class; `value<Quote>()` gets our `Quote` back out. Lesson 10 covers `QVariant` properly.
- **`quotesReachThePriceBook`** tests the session's wiring: poll a source, and the book has the prices. No spy needed, because the result is visible in the book's state.
- **`priceBookReportsTheMove`** checks the arguments of `priceChanged`: the first quote reports the same price twice, the second reports old and new.

None of these tests need an event loop, because every connection here is a direct call. `QTEST_APPLESS_MAIN` is still enough. That changes next lesson.

Re-run CMake (**Build > Run CMake**), build, then run the tests from Qt Creator's **Tools > Tests > Run All Tests** menu. All eight tests should pass.

![Test Results pane with tst_marketsession expanded, all eight tests passing](images/qt-creator-marketwatch-08-tests.png)

---

## Troubleshooting

**`no matching function for call to 'connect'`** with a long template error.
The slot's parameters don't fit the signal's. Compare them one by one: types must match or convert implicitly, and the slot may have fewer parameters than the signal, never more. If the signal is overloaded, use `qOverload`.

**A slot never runs.**
Put a breakpoint on the `emit`. If it's hit, check the `connect()` runs before the `emit`, the sender is the object you think it is (not a copy or a different instance), and the context object hasn't been destroyed.

**A slot runs twice for each emit.**
You connected twice. Look for setup code that runs more than once, or use `Qt::UniqueConnection`.

**A crash inside a lambda slot, often at shutdown.**
The lambda captured a pointer to an object that's gone. Pass the captured object as the context object so Qt drops the connection when it dies.

**`QSignalSpy: Unable to handle parameter '...' of type '...'`.**
Qt couldn't find the argument type in its type registry. Spell out the namespace in the signal signature, as we did with `marketwatch::Quote`. For unusual types, add `Q_DECLARE_METATYPE(Type)` after the type's definition (Lesson 10 explains the type registry).

---

## What's next

The price-sources talk and the price-book listens. But look at the timestamps: the replay still runs as fast as the `while` loop can spin, every source in lock step. Real sources deliver at their own pace, some of them fail now and then, and a network source answers *later*, which a `while` loop can't wait for.

In **Lesson 9** we replace the loop with Qt's **event loop**. We'll meet `QCoreApplication` properly, poll each source on its own **`QTimer`**, back off when a source fails, learn when `deleteLater()` is the only safe way to delete, and write tests that run an event loop.

See you there.

---

## Sources

All accessed December 6, 2026.

- [Signals & Slots](https://doc.qt.io/qt-6.12/signalsandslots.html), Qt 6.12 documentation. Signal and slot rules, call order, `emit`, and automatic disconnection.
- [Differences between String-Based and Functor-Based Connections](https://doc.qt.io/qt-6.12/signalsandslots-syntaxes.html), Qt 6.12 documentation. `SIGNAL()`/`SLOT()` versus pointer-to-member syntax, `qOverload`.
- [QObject::connect](https://doc.qt.io/qt-6.12/qobject.html#connect), Qt 6.12 documentation. Context objects, `QMetaObject::Connection`, and `Qt::ConnectionType` flags including `Qt::UniqueConnection` and `Qt::SingleShotConnection`.
- [QSignalSpy Class](https://doc.qt.io/qt-6.12/qsignalspy.html), Qt 6.12 documentation. Recording emissions and their arguments.
- [std::function](https://en.cppreference.com/w/cpp/utility/functional/function), cppreference.com. For the callback comparison.
