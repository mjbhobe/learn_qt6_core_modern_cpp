# Qt 6 Core and Modern C++, Lesson 8: Signals and Slots

*Part 2: Qt Core Foundations · Lesson 8 of 44*

At the end of Lesson 7, `main()` was running the show. It pulled quotes from each source in a loop and printed them. That's fine while "print it" is the only thing we do with a quote.

Now we want more. Every quote should update a **price book** (the latest price per symbol). Price changes should be checked against **price alerts** ("tell me when INFY crosses above 1532"). Later, quotes will be stored, served over HTTP and logged. If the loop in `main()` has to call all of those, it ends up knowing about every part of the system, and every new feature means editing it.

The fix is to flip the direction. A source shouldn't be asked for quotes by someone who then decides what to do with them. It should simply **announce** "here's a new quote", and anyone who cares should **listen**. That's what Qt's signals and slots are for.

Same plan as last time:

- **Part A, the lab**: one small program where a price ticker announces prices and a few listeners react. We'll see how `connect()` works, the order slots run in, how to disconnect, and what happens when a listener dies. Then lambdas, the rules that keep them safe, and how signals compare with `std::function` callbacks.
- **Part B, MarketWatch**: sources switch from pull to push, and a price book and price alerts join the session without the sources knowing they exist. We'll test it all with `QSignalSpy`.

---

# Part A: The signals lab

## Signals and slots in five minutes

A **signal** is a member function you declare but never implement. You list it under `signals:` in a `Q_OBJECT` class:

```cpp
signals:
    void quoteReceived(const marketwatch::Quote &quote);
```

moc writes the body for you. When you call it, usually with the `emit` keyword in front, the generated body looks up everything connected to that signal and calls each one with the same arguments.

A **slot** is the function that gets called. In Qt 6, any member function can be a slot, and so can a free function or a lambda. There's also a `slots:` section (as in `public slots:`), which marks functions as slots for the meta-object system. With modern `connect()` syntax you don't need it, but it documents intent, and Lesson 10 shows what else it buys.

**`connect()`** joins the two:

```cpp
QObject::connect(
    source,                         // sender
    &QuoteSource::quoteReceived,    // sent signal           
    book,                           // receiver
    &PriceBook::applyQuote          // receiver's method
);
```

Read it as: "when `source` emits `quoteReceived`, call `book->applyQuote` with the same arguments." The pieces:

- **sender** and **signal**, as an object pointer and a pointer to a member function,
- **receiver** and **slot**, the same way, or a receiver plus a lambda.

- The slot need not have the same function name as the signal - in our example above, signal's name is `quoteReceived(...)` whereas the slot is called `applyQuote(...)`. 
- If the slot's parameters don't match the signal's, you get a compile error, as one should expect. Qt matches arguments **by position**, so the **slot's parameters must follow the signal's in the same order**. 
- A slot may take _fewer_ arguments than the signal, but only by dropping them from the end: for a signal `changed(int, const QString &, long)`, slots taking `(int)` or `(int, const QString &)` are fine, but `(const QString &, long)` is not. 
- Each slot parameter type must match the signal's, or convert to it implicitly. Sticking with `changed(int, const QString &, long)`:

    * A lot taking `(long)` compiles. An `int` converts to `long` with no loss, exactly as it would in a normal function call.
    * Similarly, an `(int, QString)` also compiles. The slot takes the string by value, so it gets its own copy of the signal's `const QString &`.
    * However a `(int, const QByteArray &)` slot fails to compile with `"Signal and slot arguments are not compatible"` compile error. `QString` has no implicit conversion to `QByteArray`, so there's no way to pass the second argument.
    * Interestingly a slot with `(int, const QString &, int)` compiles, and that's the trap. A `long` converts to `int` implicitly, so Qt accepts it, but a large value gets cut down without a word. To make Qt reject conversions that can lose data, add `QT_NO_NARROWING_CONVERSIONS_IN_CONNECT` to your target's compile definitions in CMake.

A few more facts worth knowing about signals & slots:

- **`emit` raises the signal** We use `emit <signal_function>` to raise a signal. For example,  `emit quoteReceived(q);`. Here `q` takes an actual value that the slot will receive.
- **One signal, many slots.** You can connect as many receivers (slots) to a sender (signal) as you like. They're called in the order they were connected.
- **One slot, many signals.** Similarly, you can connect many signals to one slot.
- **Signals can connect to signals.** Emitting the first emits the second. Handy for forwarding.
- **Within one thread, a connection is a plain function call.** `emit` calls each slot right there, and returns when they're all done. No queue, no magic. (Across threads it's a different ballgame. Lesson 9 introduces the queued version and Part 9 uses it.)
- **Signals are public.** In Qt 5 and 6, the `signals:` section is public, so anyone can connect to them, and technically anyone can emit them. By convention, only the class itself (and its subclasses) emits its signals.
* **Slots can be public, protected or private**, and with the function-pointer `connect()` we used above, normal C++ access rules apply. Code can only write `&TradeLog::record` where it's allowed to see `record`. So a `public` slot can be connected by anyone, while a `private` slot can only be connected from inside its own class, usually in the constructor. Make a slot `public` when outside code is meant to wire it up (that's most of ours), and `private` when it's an internal detail. 


---

## The lab program

Add one line to the bottom of **`QtCoreLab/CMakeLists.txt`**:

```cmake
add_lab(lab08_signals)
```

Then create **`QtCoreLab/lab08_signals.h`**:

```cpp
#pragma once

#include <QObject>

#include <print>

namespace {

  // Prices in paise, as in MarketWatch. 153340 -> "1533.40"
  std::string rupees(qint64 paise)
  {
    return std::format("{}.{:02}", paise / 100, paise % 100);
  }

} // namespace

// The sender: announces every new price.
class PriceTicker : public QObject {
    Q_OBJECT
  public:
    void publish(const QString &symbol, qint64 paise)
    {
      std::println("  publish({}) emits...", symbol.toStdString());
      emit priceChanged(symbol, paise);
      std::println("  ...and emit has returned");
    }

  signals:
    void priceChanged(const QString &symbol, qint64 paise);
};


// A receiver with an ordinary member function as its slot.

class TradeLog : public QObject {
    Q_OBJECT

  public slots:
    void record(const QString &symbol, qint64 paise)
    {
      std::println("    [log] {} at {}", symbol.toStdString(), rupees(paise));
    }
};

```

Then create **`QtCoreLab/lab08_signals.cpp`**:

```cpp
// Lesson 8 lab: signals and slots, step by step.
#include <QObject>
#include <QString>

#include <format>
#include <print>
#include <string>

#include "lab08_signals.h"


// A free function can be a slot too.
void printToScreen(const QString &symbol, qint64 paise)
{
  std::println("    [screen] {} {}", symbol.toStdString(), rupees(paise));
}

namespace {

  void section(const char *title) { std::println("\n== {} ==", title); }

} // namespace

int main()
{
  PriceTicker ticker;

  section("1. Three kinds of slot, called in connection order");
  TradeLog log;
  QObject::connect(
      &ticker, &PriceTicker::priceChanged, &log, &TradeLog::record);
  QObject::connect(&ticker, &PriceTicker::priceChanged, &printToScreen);
  QObject::connect(&ticker, &PriceTicker::priceChanged, &log,
      [](const QString &symbol) { // fewer parameters is fine
        std::println(
            "    [lambda] something happened to {}", symbol.toStdString());
      });
  ticker.publish("INFY", 153340);

  section("2. Disconnecting with the connection handle");
  const QMetaObject::Connection extra =
      QObject::connect(&ticker, &PriceTicker::priceChanged, &log,
          [] { std::println("    [extra] temporary listener"); });
  ticker.publish("TCS", 314155);
  QObject::disconnect(extra);
  std::println("  (extra listener disconnected)");
  ticker.publish("TCS", 313800);

  section("3. A destroyed receiver is disconnected automatically");
  {
    TradeLog shortLived;
    QObject::connect(&ticker, &PriceTicker::priceChanged, &shortLived,
        [](const QString &) { std::println("    [short-lived] still here"); });
    ticker.publish("RELIANCE", 125240);
  } // shortLived is destroyed, and its connections with it
  ticker.publish("RELIANCE", 124760);

  section("4. A connection that fires once");
  QObject::connect(
      &ticker, &PriceTicker::priceChanged, &log,
      [] { std::println("    [once] first price of the day!"); },
      Qt::SingleShotConnection);
  ticker.publish("HDFCBANK", 99820);
  ticker.publish("HDFCBANK", 99975);

  std::println("\nDone.");
  return 0;
}

```

Three classes, all tiny. `PriceTicker` has one signal, `priceChanged`, and a `publish()` function that emits it, with a line printed before and after the `emit`. `TradeLog` has one slot. `printToScreen()` is a plain function. Prices are in paise, as they'll be in MarketWatch.

Save the file. Qt Creator re-runs CMake and a `lab08_signals` target appears. Select it as the run target and run it:

```text
== 1. Three kinds of slot, called in connection order ==
  publish(INFY) emits...
    [log] INFY at 1533.40
    [screen] INFY 1533.40
    [lambda] something happened to INFY
  ...and emit has returned

== 2. Disconnecting with the connection handle ==
  publish(TCS) emits...
    [log] TCS at 3141.55
    [screen] TCS 3141.55
    [lambda] something happened to TCS
    [extra] temporary listener
  ...and emit has returned
  (extra listener disconnected)
  publish(TCS) emits...
    [log] TCS at 3138.00
    [screen] TCS 3138.00
    [lambda] something happened to TCS
  ...and emit has returned

== 3. A destroyed receiver is disconnected automatically ==
  publish(RELIANCE) emits...
    [log] RELIANCE at 1252.40
    [screen] RELIANCE 1252.40
    [lambda] something happened to RELIANCE
    [short-lived] still here
  ...and emit has returned
  publish(RELIANCE) emits...
    [log] RELIANCE at 1247.60
    [screen] RELIANCE 1247.60
    [lambda] something happened to RELIANCE
  ...and emit has returned

== 4. A connection that fires once ==
  publish(HDFCBANK) emits...
    [log] HDFCBANK at 998.20
    [screen] HDFCBANK 998.20
    [lambda] something happened to HDFCBANK
    [once] first price of the day!
  ...and emit has returned
  publish(HDFCBANK) emits...
    [log] HDFCBANK at 999.75
    [screen] HDFCBANK 999.75
    [lambda] something happened to HDFCBANK
  ...and emit has returned

Done.
```

[SCREENSHOT 1: Qt Creator with lab08_signals.cpp open and the output of section 1 visible]

## What the lab shows

**Section 1: three kinds of slot, one call each.** The same signal reaches a member function (`TradeLog::record`), a free function (`printToScreen`) and a lambda. They run in the order they were connected. The lambda takes only the symbol: a slot may ignore trailing arguments.

Now look at where `...and emit has returned` appears: after *all* the slots. That's the most important thing in this lab. **Within one thread, `emit` is a plain, nested function call.** Every connected slot runs, to completion, before `emit` returns. There's no queue and no background thread.

**Section 2: disconnecting by hand.** `connect()` returns a `QMetaObject::Connection`. Keep it, and `QObject::disconnect(connection)` removes exactly that connection. The second TCS price no longer reaches the extra listener.

**Section 3: automatic disconnection.** `shortLived` is a receiver on the stack inside a block. While it exists, it hears RELIANCE. When it's destroyed at the closing brace, Qt removes every connection it was part of, so the second RELIANCE price never tries to call a dead object. You'd have to build this yourself with callbacks.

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

Now let's put signals to work. By the end of this part, the sources will announce quotes, a `PriceBook` will keep the latest price per symbol, and `PriceAlert`s will fire when a price crosses a threshold. The sources won't know the book exists, and the book won't know about the alerts.

## From pull to push

Let's rework `QuoteSource`. Instead of `nextQuote()` returning a quote, `poll()` asks the source for its next quote, and the result comes out of a signal.

Why `poll()` returns `void` deserves a word. Our tape could return its quote straight away. A network source can't: it sends an HTTP request, and the answer arrives some time later, maybe half a second, maybe never. If the interface is "call `poll()`, results arrive by signal", both kinds of source fit it. We're designing for Part 8 today.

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
class QuoteSource : public QObject
{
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

We advance `m_next` *before* emitting. Remember that `emit` calls every connected slot right now, before it returns. If a slot calls back into this source (say, it checks `atEnd()`), it should see the source in its new state, not halfway through an update. **Update your state first, then emit.** That rule will come up again in a minute.

`exhausted()` fires exactly once: after the last quote. Polling again after that does nothing.

`<optional>` is no longer needed in the header, so you can drop that include.

---

## Two pieces move into their own files

Before we add new classes, two small moves. Neither has anything to do with signals, so we'll be quick.

**Prices get their own header.** The price alerts we're about to write deal in prices but not quotes, and they need to print a price. So `Price` and `price()` move out of `quote.h` into **`src/core/price.h`**, joined by a proper `formatPrice()` that also handles negative values (price *changes* can be negative):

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

In **`src/core/quote.h`**, delete the `Price` alias and the `price()` function, and include the new header instead:

```cpp
#include "price.h"
```

**The tapes move out of main.cpp.** The tests we write today need the same sample data as the app, so the tapes move into the core library, a bit longer than last time. Create **`src/core/sampletapes.h`**:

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

The `tick()` helper and the IST time zone come straight from Lesson 7's `main.cpp`, now in an anonymous namespace so they stay private to this file.

---

## The price book

The price book keeps the latest quote for each symbol, from any source. It needs to tell others when a price changes, so it's a `QObject`.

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
class PriceBook : public QObject
{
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

`QHash<QString, Quote>` is Qt's hash map, the cousin of `std::unordered_map`. We'll compare the two properly in Lesson 18. `constFind()` is like `find()` but never detaches a shared copy; again, Lesson 18.

Look at `applyQuote()`. It's a public slot, so it's a normal function too: tests can call it directly. It updates `m_latest` first and **then** emits `priceChanged`. A slot listening to `priceChanged` might call `latest(symbol)`, and it must get the new quote, not the old one. Same rule as before: state first, emit second.

`priceChanged` carries the previous and current price. For a symbol's very first quote there's no previous price, so we send the current price twice. That's documented in the header, and the alert logic below relies on it.

---

## Price alerts

An alert watches one symbol and fires when the price **crosses** a threshold. "Above 1532.00" fires when the price moves from below 1532.00 to 1532.00 or higher. Once fired, it goes quiet until someone re-arms it, so a price wobbling around the line doesn't spam you.

Is an alert a value or an identity type? It has state (armed or not), it emits a signal, and we'll want to delete individual alerts while the session runs. Identity, so it's a `QObject`.

Create **`src/core/pricealert.h`**:

```cpp
#pragma once

#include "price.h"

#include <QObject>
#include <QString>

namespace marketwatch {

// "Tell me when INFY crosses above 1532.00." Fires once, then stays
// quiet until someone re-arms it.
class PriceAlert : public QObject
{
    Q_OBJECT

public:
    enum class Direction { Above, Below };

    PriceAlert(const QString &symbol, Direction direction, Price threshold,
               QObject *parent = nullptr);

    QString symbol() const;
    Direction direction() const;
    Price threshold() const;
    bool isArmed() const;

    void rearm();

public slots:
    void evaluate(const QString &symbol, marketwatch::Price previous,
                  marketwatch::Price current);

signals:
    void triggered(const QString &symbol, marketwatch::Price threshold,
                   marketwatch::Price price);

private:
    bool crossed(Price previous, Price current) const;

    QString m_symbol;
    Direction m_direction;
    Price m_threshold;
    bool m_armed = true;
};

} // namespace marketwatch
```

And **`src/core/pricealert.cpp`**:

```cpp
#include "pricealert.h"

namespace marketwatch {

PriceAlert::PriceAlert(const QString &symbol, Direction direction, Price threshold,
                       QObject *parent)
    : QObject(parent)
    , m_symbol(symbol)
    , m_direction(direction)
    , m_threshold(threshold)
{
    // A readable name for object-tree dumps: "INFY above 1532.00"
    const QString word = (direction == Direction::Above) ? "above" : "below";
    setObjectName(symbol + ' ' + word + ' ' + QString::fromStdString(formatPrice(threshold)));
}

QString PriceAlert::symbol() const { return m_symbol; }
PriceAlert::Direction PriceAlert::direction() const { return m_direction; }
Price PriceAlert::threshold() const { return m_threshold; }
bool PriceAlert::isArmed() const { return m_armed; }

void PriceAlert::rearm()
{
    m_armed = true;
}

void PriceAlert::evaluate(const QString &symbol, Price previous, Price current)
{
    if (!m_armed || symbol != m_symbol || !crossed(previous, current))
        return;

    m_armed = false;
    emit triggered(m_symbol, m_threshold, current);
}

bool PriceAlert::crossed(Price previous, Price current) const
{
    // A cross means the price moved from one side of the threshold to the
    // other. Sitting above it from the first quote is not a cross.
    if (m_direction == Direction::Above)
        return previous < m_threshold && current >= m_threshold;
    return previous > m_threshold && current <= m_threshold;
}

} // namespace marketwatch
```

`evaluate()` is a slot with exactly the parameters of `PriceBook::priceChanged`, so it can be connected straight to it. It ignores symbols it doesn't care about, which means every alert sees every price change. With a handful of alerts that's nothing. With ten thousand, you'd index alerts by symbol instead; a nice exercise once we've covered `QHash` and `QMultiHash` in Lesson 18.

### The alert engine

Something has to own the alerts and wire each one up. Create **`src/core/alertengine.h`**:

```cpp
#pragma once

#include "pricealert.h"

#include <QList>
#include <QObject>
#include <QPointer>

namespace marketwatch {

class PriceBook;

// Owns the alerts and wires each one to the price book.
class AlertEngine : public QObject
{
    Q_OBJECT

public:
    // The book is not owned. It must outlive this engine, or at least
    // not be used after it's gone; QPointer lets us check.
    explicit AlertEngine(PriceBook *book, QObject *parent = nullptr);

    PriceAlert *addAlert(const QString &symbol, PriceAlert::Direction direction,
                         Price threshold);
    QList<PriceAlert *> alerts() const;

signals:
    void alertTriggered(const QString &symbol, marketwatch::Price threshold,
                        marketwatch::Price price);

private:
    QPointer<PriceBook> m_book;
};

} // namespace marketwatch
```

And **`src/core/alertengine.cpp`**:

```cpp
#include "alertengine.h"

#include "pricebook.h"

namespace marketwatch {

AlertEngine::AlertEngine(PriceBook *book, QObject *parent)
    : QObject(parent)
    , m_book(book)
{
    setObjectName("alerts");
}

PriceAlert *AlertEngine::addAlert(const QString &symbol, PriceAlert::Direction direction,
                                  Price threshold)
{
    if (m_book.isNull() || symbol.isEmpty())
        return nullptr;

    auto *alert = new PriceAlert(symbol, direction, threshold, this);

    // Every price change goes to the alert, which decides if it cares.
    connect(m_book, &PriceBook::priceChanged, alert, &PriceAlert::evaluate);

    // Signal to signal: re-emit the alert's trigger as our own, so callers
    // connect once to the engine instead of to every alert.
    connect(alert, &PriceAlert::triggered, this, &AlertEngine::alertTriggered);

    return alert;
}

QList<PriceAlert *> AlertEngine::alerts() const
{
    return findChildren<PriceAlert *>(Qt::FindDirectChildrenOnly);
}

} // namespace marketwatch
```

Three things to see here.

**Each alert is a child of the engine.** Created with `new PriceAlert(..., this)`. Lesson 7's tree does the cleanup.

**Signal to signal.** The second `connect` joins `PriceAlert::triggered` to `AlertEngine::alertTriggered`. There's no slot in between: when an alert emits, the engine emits too, with the same arguments. Code outside connects once, to the engine, and never has to know about individual alerts.

**The book is held in a `QPointer`.** The engine doesn't own the price book. Lesson 7's Rule 6 says to watch non-owned objects with `QPointer`, so `addAlert()` can refuse to work if the book is gone instead of crashing.

### Automatic disconnection, again

Remember section 3 of the lab: when a `QObject` is destroyed, every connection it's part of is removed. So `delete alert;` is all it takes to remove an alert. Its connection to the book disappears with it, and the book will never call `evaluate()` on a dead object. We'll prove it with a test below.

---

## Wiring it up in the session

The session already owns the sources. Now it also owns the book and the alert engine, and connects every source to the book.

Replace **`src/core/marketsession.h`**:

```cpp
#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

namespace marketwatch {

class AlertEngine;
class PriceBook;
class QuoteSource;

// The root of a running session. Owns the sources, the price book and
// the alert engine through Qt's parent-child tree, and wires them up.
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

    PriceBook *priceBook() const;
    AlertEngine *alertEngine() const;

private:
    PriceBook *m_book = nullptr;     // child, owned by the tree
    AlertEngine *m_alerts = nullptr; // child, owned by the tree
};

} // namespace marketwatch
```

In **`src/core/marketsession.cpp`**, add two includes at the top:

```cpp
#include "alertengine.h"
#include "pricebook.h"
#include "quotesource.h"
```

Change the constructor to create the two children:

```cpp
MarketSession::MarketSession(QObject *parent)
    : QObject(parent)
    , m_book(new PriceBook(this))
    , m_alerts(new AlertEngine(m_book, this))
{
    setObjectName("session");
}
```

Passing `this` as a parent in the initializer list is fine: by the time the members are initialized, the `QObject` base part of the session is fully built. The members are initialized in declaration order, which is why `m_book` is declared before `m_alerts` in the header: the engine needs the book.

Then connect each new source to the book at the end of `addSource()`:

```cpp
QuoteSource *MarketSession::addSource(std::unique_ptr<QuoteSource> source)
{
    if (!source || this->source(source->sourceId()) != nullptr)
        return nullptr; // unique_ptr deletes the rejected source

    source->setParent(this); // the session owns it from here...
    QuoteSource *added = source.release(); // ...so the unique_ptr lets go

    connect(added, &QuoteSource::quoteReceived, m_book, &PriceBook::applyQuote);
    return added;
}
```

And add the two getters at the end of the file:

```cpp
PriceBook *MarketSession::priceBook() const
{
    return m_book;
}

AlertEngine *MarketSession::alertEngine() const
{
    return m_alerts;
}
```

Finally, **`src/core/CMakeLists.txt`** needs the new files. Here's the whole list:

```cmake
qt_add_library(marketwatch_core STATIC
    price.h price.cpp
    quote.h
    quotesource.h quotesource.cpp
    sampletapes.h sampletapes.cpp
    pricebook.h pricebook.cpp
    pricealert.h pricealert.cpp
    alertengine.h alertengine.cpp
    marketsession.h marketsession.cpp
)

target_include_directories(marketwatch_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(marketwatch_core PUBLIC Qt6::Core)

enable_project_warnings(marketwatch_core)
```

The sources still don't know the book exists. The book doesn't know the alerts exist. Only the session, which builds the system, knows how the parts fit. That's the decoupling we were after.

---

## The app

Replace **`src/app/main.cpp`**:

```cpp
#include "alertengine.h"
#include "marketsession.h"
#include "quotesource.h"
#include "sampletapes.h"

#include <QCoreApplication>

#include <memory>
#include <print>

using namespace marketwatch;

namespace {

void printQuote(const QString &sourceId, const Quote &quote)
{
    std::println("{}  {:<13} {:<11} {:>10}  vol {:>6}",
                 quote.timestamp.toString("HH:mm:ss").toStdString(),
                 sourceId.toStdString(),
                 quote.symbol.toStdString(),
                 formatPrice(quote.last),
                 quote.volume);
}

void printAlert(const QString &symbol, Price threshold, Price price)
{
    std::println("          >>> ALERT {} crossed {} (now {})",
                 symbol.toStdString(), formatPrice(threshold), formatPrice(price));
}

void addSampleAlerts(AlertEngine &alerts)
{
    alerts.addAlert("INFY", PriceAlert::Direction::Above, price(1532, 0));
    alerts.addAlert("RELIANCE", PriceAlert::Direction::Below, price(1248, 0));
    alerts.addAlert("NIFTY 50", PriceAlert::Direction::Above, price(26150, 0));
    alerts.addAlert("TCS", PriceAlert::Direction::Above, price(3200, 0)); // won't fire today
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    std::println("MarketWatch {}", MARKETWATCH_VERSION);

    MarketSession session;
    session.addSource(std::make_unique<QuoteSource>("nse-equities", equitiesMorningTape()));
    session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesMorningTape()));
    addSampleAlerts(*session.alertEngine());

    // The app's own listeners: print every quote, and every alert.
    for (QuoteSource *source : session.sources()) {
        const QString id = source->sourceId();
        QObject::connect(source, &QuoteSource::quoteReceived, source,
                         [id](const Quote &quote) { printQuote(id, quote); });
    }
    QObject::connect(session.alertEngine(), &AlertEngine::alertTriggered, &printAlert);

    std::println("\nObject tree:");
    session.dumpObjectTree(); // Qt's built-in tree printer

    std::println("\nReplay:");
    while (!session.allSourcesAtEnd()) {
        for (QuoteSource *source : session.sources())
            source->poll();
    }

    return 0;
}
```

The printing helpers are still in `main.cpp`'s anonymous namespace. `printQuote()` now uses `formatPrice()`, and `printAlert()` is new. The tapes come from `sampletapes.h`.

Two kinds of `connect` here.

**A lambda with a context object:**

```cpp
QObject::connect(source, &QuoteSource::quoteReceived, source,
                 [id](const Quote &quote) { printQuote(id, quote); });
```

The third argument, `source`, is the **context object**. It plays the receiver's role for a lambda. When the context object is destroyed, Qt removes the connection, so the lambda can never run after it. Here the source is both sender and context, which is fine.

**A free function:**

```cpp
QObject::connect(session.alertEngine(), &AlertEngine::alertTriggered, &printAlert);
```

No receiver object at all. A free function has no lifetime to track, so that's safe.

The replay loop now just calls `poll()`. It no longer knows what happens to the quotes.

### Build and run

Build and run. The output (trimmed):

```text
Object tree:
marketwatch::MarketSession::session
    marketwatch::PriceBook::price-book
    marketwatch::AlertEngine::alerts
        marketwatch::PriceAlert::INFY above 1532.00
        marketwatch::PriceAlert::RELIANCE below 1248.00
        marketwatch::PriceAlert::NIFTY 50 above 26150.00
        marketwatch::PriceAlert::TCS above 3200.00
    marketwatch::QuoteSource::nse-equities
    marketwatch::QuoteSource::nse-indices

Replay:
09:15:01  nse-equities  RELIANCE       1252.40  vol  18400
...
09:15:03  nse-equities  RELIANCE       1250.85  vol  12100
          >>> ALERT NIFTY 50 crossed 26150.00 (now 26156.20)
09:15:07  nse-indices   NIFTY 50      26156.20  vol      0
09:15:04  nse-equities  INFY           1530.95  vol   7800
09:15:08  nse-indices   NIFTY BANK    59215.60  vol      0
09:15:04  nse-equities  TCS            3138.00  vol   3900
          >>> ALERT RELIANCE crossed 1248.00 (now 1247.60)
09:15:05  nse-equities  RELIANCE       1247.60  vol  15300
          >>> ALERT INFY crossed 1532.00 (now 1533.40)
09:15:06  nse-equities  INFY           1533.40  vol   8800
...
```

The object tree shows the whole system now. Three alerts fire, and TCS stays quiet because it never gets near 3200.

[SCREENSHOT 2: Qt Creator Application Output pane showing the object tree and the three ALERT lines]

### Wait, why is the alert printed before its quote?

Look closely: the ALERT line for NIFTY 50 comes *before* the quote that caused it. Is something out of order?

No. It's the lab's section 1 again, one level deeper. Trace one `emit quoteReceived(quote)`:

1. Slots run in **connection order**. The session connected the source to the book in `addSource()`. Our printing lambda was connected later, in `main()`.
2. So the book's `applyQuote()` runs first. It emits `priceChanged`, which (synchronously!) runs every alert's `evaluate()`. The NIFTY alert fires and emits `triggered`, which the engine forwards, which runs `printAlert()`.
3. All of that finishes. Only then does `emit quoteReceived` move on to the second slot, our printing lambda.

In the lab, `...and emit has returned` came after every slot. Here the same rule applies to a chain of signals: **`emit` is a nested function call**, and everything connected runs to completion, depth first, before `emit` returns.

If the order matters to you, connect the printer first. Here it doesn't, and seeing it this way is a good lesson. Set a breakpoint in `printAlert()` and look at the call stack (Lesson 5): you'll see `QuoteSource::poll`, the moc-generated signal functions, `PriceBook::applyQuote`, `PriceAlert::evaluate` and `AlertEngine::alertTriggered`, all on the stack at once.

[SCREENSHOT 3: Debugger stopped in printAlert, Call Stack view showing poll, applyQuote, evaluate and the moc-generated signal frames]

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
marketwatch_add_test(tst_alerts)
```

### tst_marketsession.cpp: ownership and wiring

How do you test that something emits a signal? Connect a **`QSignalSpy`** to it. A spy records every emission, with its arguments, and lets the test inspect them afterwards. It's part of Qt Test.

Create **`tests/tst_marketsession.cpp`**:

```cpp
#include "marketsession.h"
#include "pricebook.h"
#include "quotesource.h"
#include "sampletapes.h"

#include <QPointer>
#include <QSignalSpy>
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
    void quotesReachThePriceBook();
};

void TestMarketSession::sessionDeletesItsSources()
{
    QPointer<QuoteSource> watcher;
    {
        MarketSession session;
        watcher = session.addSource(
            std::make_unique<QuoteSource>("nse-equities", equitiesMorningTape()));
        QVERIFY(!watcher.isNull());
        QCOMPARE(watcher->parent(), &session);
    } // session destroyed here, and its children with it

    QVERIFY(watcher.isNull());
}

void TestMarketSession::duplicateIdIsRejected()
{
    MarketSession session;
    QVERIFY(session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesMorningTape())));
    QCOMPARE(session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesMorningTape())),
             nullptr);
    QCOMPARE(session.sources().size(), 1);
}

void TestMarketSession::removeSourceDeletesIt()
{
    MarketSession session;
    QPointer<QuoteSource> equities = session.addSource(
        std::make_unique<QuoteSource>("nse-equities", equitiesMorningTape()));
    session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesMorningTape()));

    QVERIFY(session.removeSource("nse-equities"));
    QVERIFY(equities.isNull());
    QCOMPARE(session.sources().size(), 1);
    QVERIFY(!session.removeSource("nse-equities")); // already gone
}

void TestMarketSession::deletingAChildDirectlyIsSafe()
{
    MarketSession session;
    QuoteSource *indices = session.addSource(
        std::make_unique<QuoteSource>("nse-indices", indicesMorningTape()));

    delete indices; // the child tells its parent on the way out
    QVERIFY(session.sources().isEmpty());
} // no double delete when session goes out of scope

void TestMarketSession::findsSourceById()
{
    MarketSession session;
    session.addSource(std::make_unique<QuoteSource>("nse-equities", equitiesMorningTape()));

    QVERIFY(session.source("nse-equities") != nullptr);
    QCOMPARE(session.source("nse-futures"), nullptr);
}

void TestMarketSession::replayStopsAtEndOfTape()
{
    QuoteSource source("nse-indices", indicesMorningTape());
    QSignalSpy quotes(&source, &QuoteSource::quoteReceived);
    QSignalSpy exhausted(&source, &QuoteSource::exhausted);

    for (int i = 0; i < 10; ++i) // more polls than the tape has quotes
        source.poll();

    QCOMPARE(quotes.count(), 6);
    QCOMPARE(exhausted.count(), 1); // once, not once per extra poll
    QVERIFY(source.atEnd());

    // Each recorded emission is a QList<QVariant> of the signal's arguments.
    const auto first = quotes.first().at(0).value<Quote>();
    QCOMPARE(first.symbol, QString("NIFTY 50"));
}

void TestMarketSession::quotesReachThePriceBook()
{
    MarketSession session;
    QuoteSource *indices = session.addSource(
        std::make_unique<QuoteSource>("nse-indices", indicesMorningTape()));

    indices->poll();
    indices->poll();

    QCOMPARE(session.priceBook()->symbols(), QStringList({"NIFTY 50", "NIFTY BANK"}));
    QCOMPARE(session.priceBook()->latest("NIFTY BANK")->last, price(59240, 10));
}

QTEST_APPLESS_MAIN(TestMarketSession)
#include "tst_marketsession.moc"
```

The first five tests turn Lesson 7's ownership rules into checks on the real classes, using `QPointer` (Rule 6) to see whether an object still exists:

- **`sessionDeletesItsSources`**: Rule 1. The `QPointer` goes null when the session's scope ends.
- **`removeSourceDeletesIt`** and **`deletingAChildDirectlyIsSafe`**: Rule 2. If the session tried to delete the source again at the closing brace, the test would crash.
- **`duplicateIdIsRejected`**: the early return in `addSource()`.
- **`findsSourceById`**: `findChild()` by object name.

The last two are about signals:

- **`replayStopsAtEndOfTape`** spies on both signals. A spy is a list of emissions, and each emission is a `QList<QVariant>`, one entry per signal argument. `QVariant` is Qt's "holds any type" class; `value<Quote>()` gets our `Quote` back out. Lesson 10 covers `QVariant` properly.
- **`quotesReachThePriceBook`** tests the session's wiring: poll a source, and the book has the prices. No spies needed, because the result is visible in the book's state.

### tst_alerts.cpp

Create **`tests/tst_alerts.cpp`**:

```cpp
#include "alertengine.h"
#include "pricealert.h"
#include "pricebook.h"

#include <QSignalSpy>
#include <QTest>

using namespace marketwatch;

namespace {

Quote quoteFor(const char *symbol, Price last)
{
    return Quote{QString::fromLatin1(symbol), last, 100, {}};
}

} // namespace

class TestAlerts : public QObject
{
    Q_OBJECT

private slots:
    void crossing_data();
    void crossing();
    void firesOnceUntilRearmed();
    void ignoresOtherSymbols();
    void deletedAlertIsDisconnected();
};

void TestAlerts::crossing_data()
{
    QTest::addColumn<PriceAlert::Direction>("direction");
    QTest::addColumn<Price>("previous");
    QTest::addColumn<Price>("current");
    QTest::addColumn<bool>("fires");

    const auto above = PriceAlert::Direction::Above;
    const auto below = PriceAlert::Direction::Below;

    // Threshold is 1532.00 in every row.
    QTest::newRow("above: crosses up") << above << price(1530, 95) << price(1533, 40) << true;
    QTest::newRow("above: lands exactly") << above << price(1531, 50) << price(1532, 0) << true;
    QTest::newRow("above: stays below") << above << price(1528, 10) << price(1530, 95) << false;
    QTest::newRow("above: already above") << above << price(1533, 40) << price(1534, 0) << false;
    QTest::newRow("above: first quote") << above << price(1533, 40) << price(1533, 40) << false;
    QTest::newRow("below: crosses down") << below << price(1533, 40) << price(1531, 20) << true;
    QTest::newRow("below: moves up") << below << price(1531, 20) << price(1533, 40) << false;
}

void TestAlerts::crossing()
{
    QFETCH(PriceAlert::Direction, direction);
    QFETCH(Price, previous);
    QFETCH(Price, current);
    QFETCH(bool, fires);

    PriceAlert alert("INFY", direction, price(1532, 0));
    QSignalSpy spy(&alert, &PriceAlert::triggered);

    alert.evaluate("INFY", previous, current);

    QCOMPARE(spy.count(), fires ? 1 : 0);
}

void TestAlerts::firesOnceUntilRearmed()
{
    PriceAlert alert("INFY", PriceAlert::Direction::Above, price(1532, 0));
    QSignalSpy spy(&alert, &PriceAlert::triggered);

    alert.evaluate("INFY", price(1530, 0), price(1533, 0));
    alert.evaluate("INFY", price(1531, 0), price(1534, 0)); // disarmed: ignored
    QCOMPARE(spy.count(), 1);
    QVERIFY(!alert.isArmed());

    alert.rearm();
    alert.evaluate("INFY", price(1531, 0), price(1534, 0));
    QCOMPARE(spy.count(), 2);
}

void TestAlerts::ignoresOtherSymbols()
{
    PriceAlert alert("INFY", PriceAlert::Direction::Above, price(1532, 0));
    QSignalSpy spy(&alert, &PriceAlert::triggered);

    alert.evaluate("TCS", price(1530, 0), price(3141, 55));
    QCOMPARE(spy.count(), 0);
}

void TestAlerts::deletedAlertIsDisconnected()
{
    PriceBook book;
    AlertEngine engine(&book);
    QSignalSpy spy(&engine, &AlertEngine::alertTriggered);

    PriceAlert *alert = engine.addAlert("INFY", PriceAlert::Direction::Above, price(1532, 0));
    delete alert; // Qt removes its connections; no dangling receiver

    book.applyQuote(quoteFor("INFY", price(1530, 95)));
    book.applyQuote(quoteFor("INFY", price(1533, 40)));

    QCOMPARE(spy.count(), 0);
    QVERIFY(engine.alerts().isEmpty());
}

QTEST_APPLESS_MAIN(TestAlerts)
#include "tst_alerts.moc"
```

What these tests cover:

- **`crossing`** is data-driven (Lesson 6), checking the crossing rule from every angle, including the edge cases: landing exactly on the threshold fires, and a first quote that's already above it doesn't.
- **`firesOnceUntilRearmed`** checks the "fire once" behaviour.
- **`deletedAlertIsDisconnected`** proves automatic disconnection. We delete an alert, then feed the book a price move that would have triggered it. The engine's spy sees nothing, and nothing crashes.

Notice the data column of type `PriceAlert::Direction`. Qt Test stores row values in `QVariant`s, and Qt 6 handles that for our enum without any extra registration code.

None of these tests need an event loop, because every connection here is a direct call. `QTEST_APPLESS_MAIN` is still enough. That changes next lesson.

Re-run CMake (**Build > Run CMake**), build, then run the tests from Qt Creator's **Tests** view (**Run All Tests**), or with `ctest` exactly as in Lesson 6. Point `--test-dir` at Qt Creator's build folder (something like `build/Qt_6_12_1_Clang-Debug`; **Projects > Build Settings > Build directory** shows yours). Both test executables should pass.

[SCREENSHOT 4: Test Results pane with tst_marketsession and tst_alerts expanded, all passing, including the data rows of crossing]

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

The sources talk, the book listens, alerts fire. But look at the timestamps: the replay still runs as fast as the `while` loop can spin, every source in lock step. Real sources deliver at their own pace, some of them fail now and then, and a network source answers *later*, which a `while` loop can't wait for.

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
