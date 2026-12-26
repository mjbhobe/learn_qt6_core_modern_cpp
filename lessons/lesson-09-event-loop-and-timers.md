# Qt 6 Core and Modern C++, Lesson 9: The Event Loop, QCoreApplication and QTimer

*Part 2: Qt Core Foundations · Lesson 9 of 44*

MarketWatch's sources now announce quotes, and the rest of the system reacts. But `main()` still drives everything with a loop like this:

```cpp
while (!session.allSourcesAtEnd()) {
    for (QuoteSource *source : session.sources())
        source->poll();
}
```

That loop has three problems, and they all get worse in real life:

- **No pacing.** It polls as fast as the CPU allows. A real price API would rate-limit us (or ban us) within seconds.
- **No per-source timing.** Every source is polled in lock step. Equities might update every few hundred milliseconds, an index feed once a second, an FX reference rate once a minute.
- **No waiting.** A network source answers *later*. A loop that calls `poll()` and moves straight on has no way to wait for the answer while also polling the other sources and handling everything else.

Every long-running program that talks to the outside world solves this the same way: with an **event loop**. Qt has one built in, and it's what makes timers, networking, queued signals and deferred deletion work.

Same plan as before:

- **Part A, the lab**: we see what an event loop is, meet `QCoreApplication` and `QTimer`, and run a small program in which a timer drives the loop.
- **Part B, MarketWatch**: a `PollScheduler` polls each source on its own timer, backs off when a source fails, and shuts the program down cleanly when the tapes run out. Then we write tests that run an event loop.

---

# Part A: The event loop lab

## What's an event loop?

Here's the whole idea in pseudocode:

```text
while (not asked to quit) {
    wait until something happens      // sleeps; uses no CPU
    for each thing that happened {    // a timer expired, data arrived,
        deliver it to its object      // someone posted an event...
    }
}
```

The key word is **wait**. The loop sleeps inside the operating system until there's work: a timer due, bytes on a socket, a message from another thread. Then it wakes up, hands each piece of work to the right object, and goes back to sleep. One thread can juggle hundreds of timers and connections this way, without busy-waiting and without threads of its own.

In Qt, the things the loop delivers are **events**: objects derived from `QEvent`, like `QTimerEvent`. You rarely handle events directly in Qt Core code. Instead, classes like `QTimer` and `QTcpSocket` receive the events and turn them into **signals** (`timeout()`, `readyRead()`). You connect to the signals, as in Lesson 8.

The rule that follows from this: **your slots must return quickly**. While a slot runs, the loop is stuck in it. No timers fire, no data is read, nothing else happens. A slot that sleeps or crunches numbers for two seconds freezes the whole program for two seconds. Long work goes to threads; that's Part 9.

---

## QCoreApplication

`QCoreApplication` owns the event loop for a non-GUI program. (GUI programs use its subclasses, `QGuiApplication` and `QApplication`; that's the next series.)

The rules:

- **Exactly one per process.** Create it at the top of `main()`, before any other Qt object.
- **It lives on the stack in `main()`**, and it must outlive every `QObject` that uses the event loop.
- **`app.exec()` runs the loop.** It doesn't return until something calls `QCoreApplication::quit()` or `QCoreApplication::exit(code)`. Its return value is that exit code, which we return from `main()`.
- **`quit()` and `exit()` only work while the loop is running.** Calling them before `exec()` does nothing, which is a classic "why doesn't my program exit?" bug. We'll see the fix below.

It also carries application-wide information: `applicationName()`, `applicationVersion()`, `arguments()` (the command line as a `QStringList`, which Lesson 5 used) and `applicationDirPath()`. Some Qt classes read the name and version: `QSettings` (Lesson 27) and `QCommandLineParser` (Lesson 14) both do. So we set them now.

There's also an `aboutToQuit()` signal, emitted just before `exec()` returns. It's a good place for last-moment cleanup, like flushing a log file.

---

## Timers: how we feed the loop

An event loop with nothing to deliver just sleeps. To see it work, we need events, and the simplest source of events is a timer. When a timer is due, the operating system wakes the loop, the loop delivers a timer event, and `QTimer` turns it into its `timeout()` signal. So every timer in this lesson is really a way to put work into the loop.

**A repeating timer** delivers an event every interval, until you call `stop()`:

```cpp
QTimer heartbeat;
QObject::connect(&heartbeat, &QTimer::timeout, &heartbeat, [] { /* every second */ });
heartbeat.start(1s); // 1s needs: using namespace std::chrono_literals;
```

**A single shot** delivers one event, once:

```cpp
QTimer::singleShot(30s, &app, [] { /* once, after 30 seconds */ });
```

The second argument is a context object, exactly like Lesson 8's lambda connections: if it's destroyed before the time is up, the call never happens.

**A zero interval** means "as soon as the loop gets to it". `QTimer::singleShot(0, ...)` is the standard way to say "do this once the loop is running".

All of this depends on the loop. Starting a timer before `exec()` is fine (it fires once the loop runs), but in a program that never calls `exec()`, no timer ever fires.

---

## The lab program

The lab puts the last three sections together: one `QCoreApplication`, one repeating `QTimer`, and one slot. A second, single-shot timer ends the program.

Add one line to the bottom of **`QtCoreLab/CMakeLists.txt`**:

```cmake
add_lab(lab09_eventloop)
```

Create **`QtCoreLab/lab09_eventloop.h`**. `Ticker` is a plain `QObject` with one slot, like the classes in Lesson 8:

```cpp
// Lesson 9 lab: a QTimer feeding QCoreApplication's event loop.
#pragma once

#include <QObject>

// Counts the ticks it receives. Its slot is called by the event loop,
// through QTimer's timeout() signal.
class Ticker : public QObject
{
    Q_OBJECT

public:
    explicit Ticker(QObject *parent = nullptr);

public slots:
    void onTimeout();

private:
    int m_ticks = 0;
};
```

Then **`QtCoreLab/lab09_eventloop.cpp`**:

```cpp
#include "lab09_eventloop.h"

#include <QCoreApplication>
#include <QTimer>

#include <chrono>
#include <print>

using namespace std::chrono_literals;

// ---- Ticker ----

Ticker::Ticker(QObject *parent)
    : QObject(parent)
{
}

void Ticker::onTimeout()
{
    ++m_ticks;
    std::println("tick {}", m_ticks);
}

// ---- The lab ----

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv); // owns the event loop

    // A repeating timer: every 500 ms, the loop makes it emit timeout().
    Ticker ticker;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &ticker, &Ticker::onTimeout);
    timer.start(500ms);

    // A one-off timer that ends the loop after 2.2 seconds.
    QTimer stopper;
    stopper.setSingleShot(true);
    QObject::connect(&stopper, &QTimer::timeout, &app, &QCoreApplication::quit);
    stopper.start(2200ms);

    std::println("timers started, entering exec()");
    const int exitCode = app.exec(); // the event loop runs here, until quit()
    std::println("exec() returned {}", exitCode);
    return exitCode;
}
```

Run it. The ticks appear half a second apart:

```text
timers started, entering exec()
tick 1
tick 2
tick 3
tick 4
exec() returned 0
```

[SCREENSHOT 1: Qt Creator Application Output pane showing the four ticks]

## What the lab shows

**Starting a timer doesn't run anything.** `timer.start(500ms)` only asks the operating system to wake us every 500 ms. Before `exec()`, no tick prints: nobody is running the loop to deliver them.

**`exec()` is where everything happens.** Inside `exec()`, the loop sleeps until a timer is due, wakes up, makes that `QTimer` emit `timeout()`, and goes back to sleep. Each `timeout()` calls `Ticker::onTimeout()` through the connection. Our code never calls `onTimeout()` itself; the loop does.

**Two timers, one loop.** `timer` and `stopper` are both served by the same loop, each at its own pace. At 2.2 seconds, `stopper` fires once and calls `QCoreApplication::quit()`.

**`quit()` ends the loop, and `exec()` returns.** The program carries on after `exec()`, prints the exit code (0), and returns it from `main()`.

## Don't block the loop

Now that we have a loop, here are the ways to break it.

**Never sleep in a slot.** `std::this_thread::sleep_for(1s)` inside a slot freezes every timer and every connection for a second. If you want something to happen later, use a timer.

**Never wait in a busy loop.** `while (!reply->isFinished()) {}` spins at 100% CPU and the reply never finishes, because finishing *requires* the loop to run. Connect to the `finished()` signal instead.

**Be suspicious of `processEvents()`.** `QCoreApplication::processEvents()` runs the loop for a moment from inside your code. It's occasionally useful, but it's also re-entrancy waiting to happen: slots can run in the middle of your function, including ones that delete the object you're working on. If you find yourself needing it, the design usually wants a signal or a timer instead.

**Long computations go to threads.** Parsing a 200 MB file or crunching statistics should happen off the event loop's thread. Part 9 shows how.

---

## Direct and queued connections

In Lesson 8, every `emit` called its slots immediately. That's a **direct connection**. There's a second kind.

A **queued connection** doesn't call the slot. It packs the arguments into an event and posts it to the receiver's event loop. The slot runs later, when the loop gets to that event:

```cpp
QObject::connect(source, &QuoteSource::quoteReceived,
                 book, &PriceBook::applyQuote, Qt::QueuedConnection);
```

`connect()` defaults to `Qt::AutoConnection`, which picks for you: direct if the sender and receiver live in the same thread, queued if they don't. In a single-threaded program like ours, that means direct. Queued connections are how Qt passes data between threads safely, and Part 9 depends on them.

Queued connections copy the arguments, so the argument types must be known to Qt's type registry. That's another reason to write `marketwatch::Quote` in full in signal signatures: moc registers the types it sees there, and the names must match. Lesson 10 explains the type registry.

---

## Qt vs the standard library: event loops

Here the comparison is short, because the standard library doesn't have an event loop.

- **Timers**: there's no `std::timer`. You can sleep a thread (`std::this_thread::sleep_for`) or wait on a `std::condition_variable` with a timeout, but each waiting thing then needs its own thread, or a hand-written scheduler.
- **Sockets**: not in the standard at all. Standalone libraries like Asio provide their own event loop (`io_context`) with timers and sockets, and a networking proposal based on it has been discussed for years without being adopted.
- **C++26's `std::execution`** (senders and receivers) adds a framework for composing asynchronous work, including a simple `run_loop`. It doesn't come with timers or sockets, and compilers are only starting to ship it.

So in Qt programs, the Qt event loop *is* the event loop, and everything else (including code using standard library types) runs inside its slots. That's a pragmatic split: use STL types and algorithms freely in your slots, and let Qt do the waiting.

---

# Part B: MarketWatch gets a heartbeat

Back to MarketWatch. We'll give sources a way to fail, build a scheduler that polls each source on its own `QTimer`, and replace the `while` loop in `main()` with `app.exec()`. Here's the list of changes. One new class, and edits to the files we already have:

- **Changed:** `quotesource.h/.cpp` (can fail on demand), `marketsession.h/.cpp` (owns the scheduler), `main.cpp` (runs the event loop), the core `CMakeLists.txt`, and `tst_marketsession.cpp`.
- **New:** `pollscheduler.h/.cpp`, and `tst_pollscheduler.cpp`.

## Sources that fail

Real price sources go down. An API returns HTTP 503 ("service unavailable") during maintenance, a connection times out, a rate limit kicks in. Our scheduler has to cope, so first we need a way to report failure, and a way to make our tape fail on demand so we can watch the scheduler react.

Replace **`src/core/quotesource.h`**:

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

    // For testing failure handling: polls number firstFailingPoll to
    // firstFailingPoll + failingPollCount - 1 report an error instead of
    // a quote. Poll numbers count from 1.
    void simulateOutage(int firstFailingPoll, int failingPollCount);

signals:
    void quoteReceived(const marketwatch::Quote &quote);
    void errorOccurred(const QString &message);
    void exhausted();

private:
    std::vector<Quote> m_tape;
    std::size_t m_next = 0;
    int m_pollCount = 0;
    int m_outageFirst = 0; // 0: no outage planned
    int m_outageCount = 0;
};

} // namespace marketwatch
```

And **`src/core/quotesource.cpp`**:

```cpp
#include "quotesource.h"

#include <utility>

namespace marketwatch {

QuoteSource::QuoteSource(const QString &sourceId, std::vector<Quote> tape,
                         QObject *parent)
    : QObject(parent)
    , m_tape(std::move(tape))
{
    setObjectName(sourceId);
}

QString QuoteSource::sourceId() const
{
    return objectName();
}

void QuoteSource::poll()
{
    if (atEnd())
        return;

    ++m_pollCount;
    const bool inOutage = m_outageFirst > 0 && m_pollCount >= m_outageFirst
                          && m_pollCount < m_outageFirst + m_outageCount;
    if (inOutage) {
        emit errorOccurred(QString("simulated outage: HTTP 503 on poll %1").arg(m_pollCount));
        return; // the tape doesn't move; the same quote comes on a later poll
    }

    const Quote quote = m_tape[m_next++];
    emit quoteReceived(quote);

    if (atEnd())
        emit exhausted();
}

bool QuoteSource::atEnd() const
{
    return m_next >= m_tape.size();
}

void QuoteSource::simulateOutage(int firstFailingPoll, int failingPollCount)
{
    m_outageFirst = firstFailingPoll > 0 ? firstFailingPoll : 0;
    m_outageCount = failingPollCount > 0 ? failingPollCount : 0;
}

} // namespace marketwatch
```

Two additions:

- **A new signal, `errorOccurred(message)`**, for a poll that failed.
- **`simulateOutage(first, count)`** makes a planned range of polls fail. During an outage, `poll()` emits `errorOccurred` and returns without moving along the tape. The next successful poll delivers the quote that was "missed", just as a real API would hand you the current price once it's back.

`simulateOutage()` is a testing aid, and it lives in the one source class we have. Part 8 adds a second kind of source, a real HTTP feed, and that's when `QuoteSource` becomes a base class. (Lesson 21's simulated market doesn't need one: it simply generates a tape for this class to play.) Until then, one class is all we need.

That error message uses `QString::arg()`: `%1` in the string is replaced by the argument. It's Qt's traditional way to build strings, and it's clunky next to `std::format`. Lesson 12 compares the two; until then, this is the only `.arg()` you'll see.

---

## The poll scheduler

Now the main piece. `PollScheduler` polls each source on its own `QTimer`. When a source fails, it waits longer before trying again: twice the normal interval, then four times, and so on, up to a cap. That's **exponential backoff**, and it's how well-behaved clients treat a struggling server. One good quote resets the interval to normal.

Create **`src/core/pollscheduler.h`**:

```cpp
#pragma once

#include <QObject>
#include <QString>

#include <chrono>
#include <vector>

class QTimer;

namespace marketwatch {

class QuoteSource;

// Polls each source on its own timer. When a source reports an error,
// waits longer before the next try (doubling, up to a cap); one good
// quote brings the interval back to normal.
class PollScheduler : public QObject
{
    Q_OBJECT

public:
    explicit PollScheduler(QObject *parent = nullptr);

    // Not owned. The scheduler forgets a source when it is destroyed.
    void addSource(QuoteSource *source, std::chrono::milliseconds interval);

    bool isRunning() const;

    void setMaxBackoff(std::chrono::milliseconds cap);
    std::chrono::milliseconds maxBackoff() const;

    // The wait before the source's next poll; zero for an unknown id.
    std::chrono::milliseconds currentInterval(const QString &sourceId) const;
    int activeSourceCount() const;

public slots:
    void start();
    void stop();

signals:
    void sourceFailing(const QString &sourceId, const QString &error, int consecutiveFailures);
    void sourceRecovered(const QString &sourceId);
    void finished(); // no source left to poll

private:
    struct Entry
    {
        QuoteSource *source = nullptr; // valid until its destroyed() signal
        QTimer *timer = nullptr;       // our child
        std::chrono::milliseconds baseInterval{0};
        int failures = 0;
    };

    Entry *find(const QObject *source);
    const Entry *find(const QString &sourceId) const;

    void onQuote(QuoteSource *source);
    void onError(QuoteSource *source, const QString &message);
    void retire(const QObject *source);

    std::vector<Entry> m_entries;
    std::chrono::milliseconds m_maxBackoff{30'000};
    bool m_running = false;
};

} // namespace marketwatch
```

And **`src/core/pollscheduler.cpp`**:

```cpp
#include "pollscheduler.h"

#include "quotesource.h"

#include <QTimer>

#include <algorithm>

namespace marketwatch {

using std::chrono::milliseconds;

PollScheduler::PollScheduler(QObject *parent)
    : QObject(parent)
{
    setObjectName("scheduler");
}

void PollScheduler::addSource(QuoteSource *source, milliseconds interval)
{
    if (source == nullptr || interval <= milliseconds{0} || find(source) != nullptr)
        return;

    auto *timer = new QTimer(this);
    timer->setObjectName(source->sourceId() + "-timer");
    timer->setInterval(interval);
    connect(timer, &QTimer::timeout, source, &QuoteSource::poll);

    // 'this' as the context object: if the scheduler dies first, Qt drops
    // these connections and the lambdas never run with a dangling 'this'.
    connect(source, &QuoteSource::quoteReceived, this,
            [this, source](const Quote &) { onQuote(source); });
    connect(source, &QuoteSource::errorOccurred, this,
            [this, source](const QString &message) { onError(source, message); });
    connect(source, &QuoteSource::exhausted, this,
            [this, source] { retire(source); });
    connect(source, &QObject::destroyed, this,
            [this](QObject *gone) { retire(gone); });

    m_entries.push_back(Entry{source, timer, interval, 0});

    if (m_running)
        timer->start();
}

void PollScheduler::start()
{
    m_running = true;
    for (const Entry &entry : m_entries)
        entry.timer->start(entry.baseInterval);
}

void PollScheduler::stop()
{
    m_running = false;
    for (const Entry &entry : m_entries)
        entry.timer->stop();
}

bool PollScheduler::isRunning() const
{
    return m_running;
}

void PollScheduler::setMaxBackoff(milliseconds cap)
{
    if (cap > milliseconds{0})
        m_maxBackoff = cap;
}

milliseconds PollScheduler::maxBackoff() const
{
    return m_maxBackoff;
}

milliseconds PollScheduler::currentInterval(const QString &sourceId) const
{
    const Entry *entry = find(sourceId);
    return entry ? entry->timer->intervalAsDuration() : milliseconds{0};
}

int PollScheduler::activeSourceCount() const
{
    return static_cast<int>(m_entries.size());
}

PollScheduler::Entry *PollScheduler::find(const QObject *source)
{
    const auto it = std::ranges::find(m_entries, source, &Entry::source);
    return it == m_entries.end() ? nullptr : &*it;
}

const PollScheduler::Entry *PollScheduler::find(const QString &sourceId) const
{
    const auto it = std::ranges::find_if(m_entries, [&sourceId](const Entry &entry) {
        return entry.source->sourceId() == sourceId;
    });
    return it == m_entries.end() ? nullptr : &*it;
}

void PollScheduler::onQuote(QuoteSource *source)
{
    Entry *entry = find(source);
    if (entry == nullptr || entry->failures == 0)
        return;

    entry->failures = 0;
    entry->timer->setInterval(entry->baseInterval);
    emit sourceRecovered(source->sourceId());
}

void PollScheduler::onError(QuoteSource *source, const QString &message)
{
    Entry *entry = find(source);
    if (entry == nullptr)
        return;

    ++entry->failures;

    // base * 2^failures, capped. Clamp the shift so it can't overflow.
    const int shift = std::min(entry->failures, 16);
    const milliseconds backoff = std::min(entry->baseInterval * (1 << shift), m_maxBackoff);
    entry->timer->setInterval(backoff);

    emit sourceFailing(source->sourceId(), message, entry->failures);
}

void PollScheduler::retire(const QObject *source)
{
    const auto it = std::ranges::find(m_entries, source, &Entry::source);
    if (it == m_entries.end())
        return;

    // We may be inside this very timer's timeout() right now
    // (timeout -> poll -> exhausted -> here). Deleting it on the spot
    // would pull the rug out from under Qt, so ask for a deferred delete.
    it->timer->stop();
    it->timer->deleteLater();
    m_entries.erase(it);

    if (m_entries.empty())
        emit finished();
}

} // namespace marketwatch
```

That's the longest class so far. Let's walk through it.

### One timer per source

`addSource()` creates a `QTimer` as a child of the scheduler and connects its `timeout()` straight to the source's `poll()`. Each source ticks at its own interval, and the scheduler doesn't sit in the middle of every tick.

The timer gets an object name (`nse-indices-timer`). That costs nothing and pays off whenever we dump the object tree.

### Not owned, but watched

The scheduler doesn't own the sources; the session does. So `Entry` holds a raw `QuoteSource *`, with a comment saying when it's valid. We connect to the source's `destroyed()` signal, which every `QObject` emits from its destructor, and drop the entry when it fires. After that, nothing in the scheduler can touch the dead source.

Why not a `QPointer`, as Lesson 7 recommended? By the time `destroyed()` is emitted, a `QPointer` to the object has already been cleared to `nullptr`, so we couldn't use it to find *which* entry to remove. A raw pointer, used only for comparison and removed on `destroyed()`, is the standard pattern here.

### Lambdas with this as the context

Four of the connections use lambdas that capture `this`, and all four pass `this` as the context object. Lesson 8's rule 2 in action: if the scheduler is destroyed before a source, Qt removes these connections, and no lambda runs with a dangling `this`.

### The backoff maths

```cpp
const int shift = std::min(entry->failures, 16);
const milliseconds backoff = std::min(entry->baseInterval * (1 << shift), m_maxBackoff);
```

`1 << shift` is 2 to the power of `shift`. After one failure we wait twice the base interval, after two failures four times, and so on, never more than `m_maxBackoff`. Clamping `shift` at 16 keeps the multiplication far from overflow, even if a source fails for days.

`setInterval()` on a running timer restarts it with the new interval, so the next poll happens one full backoff period from now.

Production systems usually add a little randomness ("jitter") to backoff, so that a thousand clients don't all retry at the same instant. We'll add it in Lesson 21 when we meet `QRandomGenerator`.

### deleteLater, and why retire() needs it

When a source is exhausted, `retire()` removes its entry and gets rid of its timer. Look at how:

```cpp
it->timer->stop();
it->timer->deleteLater();
```

Why not `delete it->timer;`? Follow the call chain that leads here:

1. The event loop delivers a timer event, and the `QTimer` emits `timeout()`.
2. That calls `QuoteSource::poll()`, which delivers the last quote and emits `exhausted()`.
3. That calls our lambda, which calls `retire()`.

We're still *inside* the timer's `timeout()` emission. If we deleted the timer here, then once `retire()` returned, the code further up the stack would carry on inside an object that no longer exists. Sometimes that crashes, sometimes it silently corrupts memory, and it's always a bug.

`deleteLater()` solves it. It doesn't delete anything yet: it posts a "delete me" event to the event loop, and the loop deletes the object when control gets back to it, after the whole call chain above has unwound. Calling it twice is safe. And if the loop has already finished by then, nothing leaks: the timer is a child of the scheduler, and the tree deletes it in the end.

The general rule: **if an object might be in the middle of emitting a signal, or one of its functions might be on the call stack, use `deleteLater()`, not `delete`.** Typical cases are deleting the sender of the signal you're handling, and (in Part 8) deleting a finished network reply from its own `finished()` slot.

### start() and stop() are slots

`start()` and `stop()` sit under `public slots:`. They're ordinary member functions too, but declaring them as slots says "it's fine to connect a signal or a timer straight to these", and `main()` will do exactly that. Lesson 10 shows one more thing it buys: slots can be called by name.

### finished()

When the last entry goes, the scheduler emits `finished()`. For a replay session that means "all tapes played". The app will use it to quit.

### Add it to the build

Add the new files to **`src/core/CMakeLists.txt`**:

```cmake
qt_add_library(marketwatch_core STATIC
    quote.h
    quotesource.h quotesource.cpp
    pricebook.h pricebook.cpp
    pollscheduler.h pollscheduler.cpp
    marketsession.h marketsession.cpp
)

target_include_directories(marketwatch_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(marketwatch_core PUBLIC Qt6::Core)

enable_project_warnings(marketwatch_core)
```

---

## The session owns the scheduler

`MarketSession` creates the scheduler as a third child and hands every new source to it, along with its poll interval.

Replace **`src/core/marketsession.h`**:

```cpp
#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <chrono>
#include <memory>

namespace marketwatch {

class PollScheduler;
class PriceBook;
class QuoteSource;

// The root of a running session. Owns the sources, the price book and
// the poll scheduler through Qt's parent-child tree, and connects them.
class MarketSession : public QObject
{
    Q_OBJECT

public:
    explicit MarketSession(QObject *parent = nullptr);

    // Takes ownership and schedules the source for polling. Returns the
    // source, now a child of the session, or nullptr (and the source is
    // destroyed) if the id is already in use.
    QuoteSource *addSource(std::unique_ptr<QuoteSource> source,
                           std::chrono::milliseconds pollInterval);

    QuoteSource *source(const QString &sourceId) const;
    QList<QuoteSource *> sources() const;

    // Deletes the source. Returns false if there is no such id.
    bool removeSource(const QString &sourceId);

    bool allSourcesAtEnd() const;

    PriceBook *priceBook() const;
    PollScheduler *scheduler() const;

private:
    PriceBook *m_book = nullptr;          // child, owned by the tree
    PollScheduler *m_scheduler = nullptr; // child, owned by the tree
};

} // namespace marketwatch
```

And **`src/core/marketsession.cpp`**:

```cpp
#include "marketsession.h"

#include "pollscheduler.h"
#include "pricebook.h"
#include "quotesource.h"

#include <algorithm>

namespace marketwatch {

MarketSession::MarketSession(QObject *parent)
    : QObject(parent)
    , m_book(new PriceBook(this))
    , m_scheduler(new PollScheduler(this))
{
    setObjectName("session");
}

QuoteSource *MarketSession::addSource(std::unique_ptr<QuoteSource> source,
                                      std::chrono::milliseconds pollInterval)
{
    if (!source || this->source(source->sourceId()) != nullptr)
        return nullptr; // unique_ptr deletes the rejected source

    source->setParent(this); // the session owns it from here...
    QuoteSource *added = source.release(); // ...so the unique_ptr lets go

    // Every quote from every source goes into the price book.
    connect(added, &QuoteSource::quoteReceived, m_book, &PriceBook::applyQuote);
    m_scheduler->addSource(added, pollInterval);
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
    return std::ranges::all_of(all, [](const QuoteSource *s) { return s->atEnd(); });
}

PriceBook *MarketSession::priceBook() const
{
    return m_book;
}

PollScheduler *MarketSession::scheduler() const
{
    return m_scheduler;
}

} // namespace marketwatch
```

The changes from Lesson 8: `addSource()` takes a poll interval and passes the source on to `m_scheduler->addSource()`, the constructor creates the scheduler next to the book, and there's a `scheduler()` getter. The session owns the source; the scheduler only polls it. That's why the scheduler watches `destroyed()` instead of deleting anything itself.

---

## The app gets an event loop

Replace **`src/app/main.cpp`**:

```cpp
#include "marketsession.h"
#include "pollscheduler.h"
#include "pricebook.h"
#include "quotesource.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTimeZone>
#include <QTimer>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <memory>
#include <print>
#include <string>
#include <vector>

using namespace marketwatch;
using namespace std::chrono_literals;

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
        tick("INFY",     price(1528, 10),  9200, 1),
        tick("TCS",      price(3141, 55),  4100, 2),
        tick("RELIANCE", price(1250, 85), 12100, 3),
        tick("INFY",     price(1530, 95),  7800, 4),
        tick("TCS",      price(3141, 55),  3900, 4), // unchanged
    };
}

std::vector<Quote> indicesTape()
{
    return {
        tick("NIFTY 50",   price(26112, 35), 0, 1),
        tick("NIFTY BANK", price(59240, 10), 0, 2),
        tick("NIFTY 50",   price(26138, 80), 0, 4),
    };
}

// "1252.40", "-1.55"
std::string formatPrice(Price value)
{
    const Price magnitude = std::llabs(value);
    return std::format("{}{}.{:02}", value < 0 ? "-" : "", magnitude / 100, magnitude % 100);
}

void printQuote(const QString &sourceId, const Quote &quote)
{
    std::println("{}  {:<13} {:<11} {:>9}  vol {:>6}",
                 quote.timestamp.toString("HH:mm:ss").toStdString(),
                 sourceId.toStdString(),
                 quote.symbol.toStdString(),
                 formatPrice(quote.last),
                 quote.volume);
}

void printMove(const QString &symbol, Price previous, Price current)
{
    if (previous == current)
        return; // a first quote, or no change: nothing moved
    std::println("          {} moved {}{}", symbol.toStdString(),
                 current > previous ? "+" : "", formatPrice(current - previous));
}

void printSourceFailing(const QString &sourceId, const QString &error, int failures,
                        std::chrono::milliseconds nextTry)
{
    std::println(stderr, "          !!! {} failing ({} in a row): {}. Next try in {} ms",
                 sourceId.toStdString(), failures, error.toStdString(), nextTry.count());
}

void printSourceRecovered(const QString &sourceId)
{
    std::println(stderr, "          !!! {} recovered", sourceId.toStdString());
}

// Durations are printed as plain numbers: formatting std::chrono types
// directly isn't supported by every standard library we build with.
void printHeartbeat(std::chrono::milliseconds uptime, int quoteCount, int symbolCount)
{
    std::println("--- {:.1f} s up, {} quotes, {} symbols ---",
                 static_cast<double>(uptime.count()) / 1000.0, quoteCount, symbolCount);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName("marketwatch");
    QCoreApplication::setApplicationVersion(MARKETWATCH_VERSION);

    std::println("MarketWatch {}", MARKETWATCH_VERSION);

    // --- Build the object tree ---
    MarketSession session;
    session.addSource(std::make_unique<QuoteSource>("nse-equities", equitiesTape()), 300ms);

    auto indices = std::make_unique<QuoteSource>("nse-indices", indicesTape());
    indices->simulateOutage(2, 3); // polls 2, 3 and 4 fail
    session.addSource(std::move(indices), 500ms);

    PollScheduler *scheduler = session.scheduler();
    scheduler->setMaxBackoff(2s);

    // --- The app's own listeners ---
    int quoteCount = 0;
    for (QuoteSource *source : session.sources()) {
        const QString id = source->sourceId();
        QObject::connect(source, &QuoteSource::quoteReceived, source,
                         [id, &quoteCount](const Quote &quote) {
                             ++quoteCount;
                             printQuote(id, quote);
                         });
    }
    QObject::connect(session.priceBook(), &PriceBook::priceChanged, &printMove);
    QObject::connect(scheduler, &PollScheduler::sourceFailing, scheduler,
                     [scheduler](const QString &id, const QString &error, int failures) {
                         printSourceFailing(id, error, failures, scheduler->currentInterval(id));
                     });
    QObject::connect(scheduler, &PollScheduler::sourceRecovered, &printSourceRecovered);

    // --- Heartbeat: a repeating timer that reports progress ---
    QElapsedTimer uptime;
    uptime.start();

    QTimer heartbeat;
    QObject::connect(&heartbeat, &QTimer::timeout, &heartbeat, [&] {
        printHeartbeat(std::chrono::milliseconds(uptime.elapsed()), quoteCount,
                       static_cast<int>(session.priceBook()->symbols().size()));
    });
    heartbeat.start(1s);

    // --- Shutdown: when every tape runs out, or after 30 s, whichever is first ---
    QObject::connect(scheduler, &PollScheduler::finished, &app, &QCoreApplication::quit);
    QTimer::singleShot(30s, &app, [] {
        std::println(stderr, "Session time limit reached, stopping");
        QCoreApplication::exit(2);
    });

    // Start polling once the event loop is running.
    QTimer::singleShot(0, scheduler, &PollScheduler::start);

    std::println("\nObject tree:");
    session.dumpObjectTree(); // Qt's built-in tree printer
    std::println("\nReplay:");

    const int exitCode = app.exec(); // the event loop runs here until quit()

    std::println("\nEvent loop finished after {} ms with exit code {}", uptime.elapsed(), exitCode);
    return exitCode;
}
```

The printing helpers grow by three: failures, recoveries and a once-a-second heartbeat. They're still small, so they stay in `main.cpp`'s anonymous namespace. Failure messages go to `stderr`, like the duplicate-id warning in Lesson 7.

You might wonder why `printHeartbeat` converts to a `double` instead of handing the duration to `std::println` directly. The standard does allow formatting `std::chrono` durations, but support for it arrived at different times in libstdc++ and libc++. Formatting a plain number works everywhere we build, including the llvm-mingw kit and Apple's clang.

The structure of a typical Qt console program:

1. **Create `QCoreApplication`** and set the name and version.
2. **Build the object tree** and **connect** everything.
3. **Schedule the first piece of work** with `QTimer::singleShot(0, ...)`.
4. **`app.exec()`**: the loop runs, and everything from here on happens in slots.
5. When `exec()` returns, report and return its exit code.

Some details worth a closer look.

**Pacing.** Equities poll every 300 ms, indices every 500 ms. The indices source fails on its second, third and fourth polls, and the backoff cap is two seconds.

**Starting with `singleShot(0, ...)`.** We could call `scheduler->start()` directly; timers started before `exec()` work. But "start once the loop is running" is a habit worth having. Anything the start-up code emits then happens inside the loop, where `quit()` works and queued connections are delivered. Remember: `quit()` before `exec()` does nothing.

**Two ways out.** When every tape runs out, `finished` calls `QCoreApplication::quit()`, and `exec()` returns 0. If something goes wrong and a source never finishes, the 30-second single-shot calls `exit(2)` instead. Every long-running tool should have a way out that doesn't depend on everything going right.

**`uptime` is a `QElapsedTimer`**, Qt's stopwatch, not a timer. It never fires. `start()` notes the current time, and `elapsed()` returns the milliseconds since then, which the heartbeat prints. It reads a monotonic clock, one that never jumps when the system time changes, so it's Qt's version of `std::chrono::steady_clock`.

**`quoteCount` lives in `main()`** and is captured by reference. That's safe because `main()`'s locals outlive the event loop: `exec()` returns before they're destroyed.

### Build and run

Build and run. This time the program takes about six seconds, because it's actually waiting between polls. Here's a run in a terminal:

```text
MarketWatch 0.1.0

Object tree:
marketwatch::MarketSession::session
    marketwatch::PriceBook::price-book
    marketwatch::PollScheduler::scheduler
        QTimer::nse-equities-timer
        QTimer::nse-indices-timer
    marketwatch::QuoteSource::nse-equities
    marketwatch::QuoteSource::nse-indices

Replay:
09:15:01  nse-equities  RELIANCE      1252.40  vol  18400
09:15:01  nse-indices   NIFTY 50     26112.35  vol      0
09:15:01  nse-equities  INFY          1528.10  vol   9200
09:15:02  nse-equities  TCS           3141.55  vol   4100
--- 0.9 s up, 4 quotes, 4 symbols ---
          !!! nse-indices failing (1 in a row): simulated outage: HTTP 503 on poll 2. Next try in 1000 ms
          RELIANCE moved -1.55
09:15:03  nse-equities  RELIANCE      1250.85  vol  12100
          INFY moved +2.85
09:15:04  nse-equities  INFY          1530.95  vol   7800
09:15:04  nse-equities  TCS           3141.55  vol   3900
--- 1.9 s up, 7 quotes, 4 symbols ---
          !!! nse-indices failing (2 in a row): simulated outage: HTTP 503 on poll 3. Next try in 2000 ms
--- 2.9 s up, 7 quotes, 4 symbols ---
          !!! nse-indices failing (3 in a row): simulated outage: HTTP 503 on poll 4. Next try in 2000 ms
--- 3.9 s up, 7 quotes, 4 symbols ---
--- 4.9 s up, 7 quotes, 4 symbols ---
          !!! nse-indices recovered
09:15:02  nse-indices   NIFTY BANK   59240.10  vol      0
--- 5.9 s up, 8 quotes, 5 symbols ---
          NIFTY 50 moved +26.45
09:15:04  nse-indices   NIFTY 50     26138.80  vol      0

Event loop finished after 6394 ms with exit code 0
```

Your timings will differ by a few milliseconds, and Qt Creator's output pane may place some `stderr` lines (the `!!!` ones) slightly differently.

[SCREENSHOT 2: Qt Creator Application Output pane mid-run, showing the failing and recovered lines and a heartbeat line]

Things to spot in that output:

- **Each source has its own rhythm.** Equities tick roughly twice as often as indices, and the two interleave naturally.
- **Backoff works.** After failures, the next try waits 1000 ms, then 2000 ms, then 2000 ms again (the cap). The equities feed carries on undisturbed throughout. One slow source doesn't hold up the others; that's the event loop doing its job.
- **Recovery resets.** After "recovered", indices tick every 500 ms again.
- **Timers aren't exact.** The heartbeat lands a little before or after each whole second. Qt's default timers are allowed to fire up to 5% early or late, so the system can group wake-ups and save power.
- **The program ends by itself**, when the last tape runs out.
- **The scheduler's timers are children** in the object tree. When a source is retired, its timer disappears from the tree too.

---

## Testing code that needs an event loop

The scheduler only does anything while an event loop runs. Lesson 6 said we'd need `QTEST_GUILESS_MAIN` one day; today's the day. It creates a `QCoreApplication` before running the tests, so timers and queued events work.

Qt Test gives us two ways to run the loop inside a test:

- **`spy.wait(ms)`** on a `QSignalSpy` runs the event loop until the signal is emitted, or the timeout passes. It returns `true` if the signal came.
- **`QTest::qWait(ms)`** runs the event loop for a fixed time.

There's also **`QTRY_COMPARE(actual, expected)`** and **`QTRY_VERIFY(condition)`**, which re-check a condition while running the loop, for up to five seconds by default.

Create **`tests/tst_pollscheduler.cpp`**:

```cpp
#include "pollscheduler.h"
#include "quotesource.h"

#include <QSignalSpy>
#include <QTest>

#include <chrono>
#include <vector>

using namespace marketwatch;
using namespace std::chrono_literals;

namespace {

// Three quotes, enough to see the scheduler work. Prices are illustrative.
std::vector<Quote> shortTape()
{
    return {
        Quote{"NIFTY 50", price(26112, 35), 0, {}},
        Quote{"NIFTY BANK", price(59240, 10), 0, {}},
        Quote{"NIFTY 50", price(26138, 80), 0, {}},
    };
}

} // namespace

class TestPollScheduler : public QObject
{
    Q_OBJECT

private slots:
    void pollsUntilEveryTapeRunsOut();
    void backsOffAndRecovers();
    void forgetsADeletedSource();
};

void TestPollScheduler::pollsUntilEveryTapeRunsOut()
{
    QuoteSource indices("nse-indices", shortTape());
    PollScheduler scheduler;
    scheduler.addSource(&indices, 10ms);

    QSignalSpy quotes(&indices, &QuoteSource::quoteReceived);
    QSignalSpy finished(&scheduler, &PollScheduler::finished);

    scheduler.start();
    QVERIFY(finished.wait(2000)); // runs the event loop until the signal, or times out

    QCOMPARE(quotes.count(), 3);
    QCOMPARE(scheduler.activeSourceCount(), 0);
}

void TestPollScheduler::backsOffAndRecovers()
{
    QuoteSource indices("nse-indices", shortTape());
    indices.simulateOutage(1, 3); // the first three polls fail

    PollScheduler scheduler;
    scheduler.setMaxBackoff(40ms);
    scheduler.addSource(&indices, 10ms);

    // Record the interval the scheduler picks after each failure.
    std::vector<std::chrono::milliseconds> backoffs;
    connect(&scheduler, &PollScheduler::sourceFailing, this,
            [&](const QString &id, const QString &, int) {
                backoffs.push_back(scheduler.currentInterval(id));
            });
    QSignalSpy recovered(&scheduler, &PollScheduler::sourceRecovered);

    scheduler.start();
    QVERIFY(recovered.wait(2000));

    // 10 ms doubled is 20, then 40, then capped at 40.
    const std::vector<std::chrono::milliseconds> expected{20ms, 40ms, 40ms};
    QCOMPARE(backoffs, expected);
    QCOMPARE(scheduler.currentInterval("nse-indices"), 10ms);
}

void TestPollScheduler::forgetsADeletedSource()
{
    auto *indices = new QuoteSource("nse-indices", shortTape());
    PollScheduler scheduler;
    scheduler.addSource(indices, 10ms);
    QSignalSpy finished(&scheduler, &PollScheduler::finished);

    scheduler.start();
    delete indices; // gone mid-session: the scheduler must not touch it again

    QCOMPARE(finished.count(), 1);
    QCOMPARE(scheduler.activeSourceCount(), 0);
    QTest::qWait(50); // let a few timer intervals pass; nothing should crash
}

QTEST_GUILESS_MAIN(TestPollScheduler)
#include "tst_pollscheduler.moc"
```

And register it in **`tests/CMakeLists.txt`**:

```cmake
marketwatch_add_test(tst_pollscheduler)
```

How we keep these tests fast and reliable:

- **Tiny intervals.** 10 ms instead of 300 ms. The logic is the same, and the whole file runs in about a quarter of a second.
- **Generous timeouts.** We expect `finished` within 60 ms or so, but wait up to two seconds. A busy CI machine may be slow; a test that fails because the machine was busy is worse than no test.
- **Wait for signals, not times.** `spy.wait()` returns as soon as the signal arrives. `qWait()` with a fixed time is only used where we want to prove that nothing happens.
- **Check behaviour, not timing.** `backsOffAndRecovers` records the interval the scheduler *chose* after each failure (20, 40, 40 ms). It doesn't measure how long anything actually took, which would be flaky.

`forgetsADeletedSource` deletes a source while the scheduler is running, then lets the loop run for 50 ms. If the scheduler still had the dead pointer, its timer would call `poll()` on freed memory. That might even pass by luck, which is why it's worth running the tests under the debugger now and then: a use-after-free there usually stops right on the bad line.

### Update tst_marketsession.cpp

`addSource()` needs a poll interval now. In **`tests/tst_marketsession.cpp`**, add `#include <chrono>` next to `#include <memory>`, add `using namespace std::chrono_literals;` under `using namespace marketwatch;`, and add `, 100ms` as the second argument to every `session.addSource(...)` call. For example:

```cpp
session.addSource(std::make_unique<QuoteSource>("nse-indices", indicesTape()), 100ms);
```

These tests never start the scheduler, so the interval doesn't matter to them; it just has to be valid.

Run both test executables. They should pass.

[SCREENSHOT 3: Test Results pane with tst_marketsession and tst_pollscheduler both passing]

---

## Troubleshooting

**A timer never fires.**
Three usual causes. The event loop isn't running (no `exec()`, or a test using `QTEST_APPLESS_MAIN`). The `QTimer` was a local variable that went out of scope. Or the program is stuck in a slot that never returns.

**The program never exits.**
Nothing calls `quit()`. Check the `finished` connection, and that `quit()` isn't called before `exec()`, where it does nothing. Use `QTimer::singleShot(0, ...)` for anything that might finish immediately.

**`QObject::startTimer: Timers can only be used with threads started with QThread`.**
A timer was started on a thread that Qt doesn't manage, often a `std::thread`. Part 9 covers threads; for now, keep Qt timers on the main thread.

**`QEventLoop: Cannot be used without QApplication`** (or similar), in a test.
The test uses timers or `spy.wait()` but has `QTEST_APPLESS_MAIN`. Switch to `QTEST_GUILESS_MAIN`.

**A crash shortly after a signal handler deletes something.**
You deleted an object that was still on the call stack, usually the sender of the signal you were handling. Use `deleteLater()`.

**Qt Creator's Stop button skips the cleanup code.**
Stopping a program from Qt Creator terminates the process, so `aboutToQuit()` isn't emitted and `exec()` doesn't return. That's expected, on every OS. Graceful shutdown on Ctrl+C needs OS-specific signal handling, which we'll add to the aggregator service in Lesson 44.

---

## What's next

MarketWatch now behaves like a real service: sources tick at their own pace, failures back off, and it shuts itself down. But it's opaque. To see a source's state you'd need a getter for everything, and to change a setting you'd need a setter and a line of code that calls it.

In **Lesson 10**, the last lesson of Part 2, we open up the **meta-object system**: what moc actually generates, `qobject_cast`, **properties** and **enums** that can be read and written by name, `QMetaObject::invokeMethod`, and **`QVariant`**, compared with `std::variant` and `std::any`. We'll use it to print a full status report of a running session and to apply settings from a config map, generically.

See you there.

---

## Sources

All accessed December 6, 2026.

- [The Event System](https://doc.qt.io/qt-6.12/eventsandfilters.html), Qt 6.12 documentation. Events, the event loop and event delivery.
- [QCoreApplication Class](https://doc.qt.io/qt-6.12/qcoreapplication.html), Qt 6.12 documentation. `exec()`, `quit()`, `exit()`, `aboutToQuit()` and application metadata.
- [QTimer Class](https://doc.qt.io/qt-6.12/qtimer.html), Qt 6.12 documentation. Single-shot timers with context objects, zero-interval timers, `setInterval()` on a running timer, timer types and the 5% coarse-timer margin.
- [QObject::deleteLater](https://doc.qt.io/qt-6.12/qobject.html#deleteLater), Qt 6.12 documentation. Deferred deletion and its event-loop requirements.
- [Qt::ConnectionType](https://doc.qt.io/qt-6.12/qt.html#ConnectionType-enum), Qt 6.12 documentation. Auto, direct and queued connections.
- [QTest namespace](https://doc.qt.io/qt-6.12/qtest.html), Qt 6.12 documentation. `QTEST_GUILESS_MAIN`, `qWait`, `QTRY_COMPARE`.
- [Execution control library](https://en.cppreference.com/w/cpp/execution), cppreference.com. C++26 senders and receivers, and `run_loop`.
