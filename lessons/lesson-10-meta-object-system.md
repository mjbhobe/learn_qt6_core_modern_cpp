# Qt 6 Core and Modern C++, Lesson 10: The Meta-Object System, Properties and QVariant

*Part 2: Qt Core Foundations · Lesson 10 of 44*

For three lessons we've been writing `Q_OBJECT` and trusting moc to make things work. Today we open the box.

The **meta-object system** is Qt's run-time type information. Every `Q_OBJECT` class carries a description of itself: its class name and base class, its signals and slots, its properties and its enums. You can read all of it at run time, and use it to call functions and change values *by name*. C++ itself can't do that (reflection is coming in C++26, more on that later), and it's the machinery behind signals and slots, Qt's scripting and QML bindings, and a lot of tooling.

For MarketWatch, it solves two real problems:

- **Status reports.** We want to see the state of every object in a running session (Is the scheduler running? Which sources are failing? Which alerts have fired?) without writing a print function for every class.
- **Configuration.** We want to change settings from a config file ("scheduler.maxBackoffMs = 2000") without writing a line of code per setting.

In this lesson we'll:

- read what moc generates, and see `QMetaObject` at work,
- compare `qobject_cast` with `dynamic_cast`,
- declare **properties** with `Q_PROPERTY` and **enums** with `Q_ENUM`,
- call methods by name with `Q_INVOKABLE` and `QMetaObject::invokeMethod`,
- get to know **`QVariant`**, and compare it with `std::variant` and `std::any`,
- and build a generic status report and a generic settings loader for MarketWatch.

---

## What moc actually generates

Build the project from Lesson 9, then look in your build folder. Under `src/core/marketwatch_core_autogen/` there's a folder with a generated name (like `EWIEGA46WW`), and in it one `moc_*.cpp` per header with `Q_OBJECT`. Open `moc_pricealert.cpp`. It's not pretty, but three parts are worth recognizing.

**String and data tables.** Near the top, a big table holds the class name, every signal and slot name, and parameter type information, all packed together. This is the "description of itself" that `QMetaObject` reads.

**Signal bodies.** Remember that signals are declared and never implemented? Search the file for `PriceAlert::triggered`, and you'll find the implementation. The exact code changes between Qt versions, but it always boils down to this:

```cpp
void marketwatch::PriceAlert::triggered(const QString &_t1, marketwatch::Price _t2,
                                        marketwatch::Price _t3)
{
    // simplified: the real code differs in detail between Qt versions
    QMetaObject::activate(this, &staticMetaObject, 0 /* signal number */,
                          /* pointers to _t1, _t2 and _t3 */);
}
```

It hands the signal's number and pointers to its arguments to `QMetaObject::activate()`, which walks this object's connection list for that signal and calls each slot. That's all `emit` is.

**`qt_static_metacall`.** A big `switch` that, given a method number and an argument array, calls the right member function. It's how a slot gets called from a queued event, or by name. The same function reads and writes properties by number.

You never edit this file, and it's regenerated on every build when the header changes. But knowing it's there takes the mystery out of the error messages in earlier lessons' troubleshooting sections.

[SCREENSHOT 1: Qt Creator with moc_pricealert.cpp open, showing the generated triggered() function]

---

## QMetaObject

Every `Q_OBJECT` class has one static `QMetaObject`, and `obj->metaObject()` returns the one for the object's *real* class. We've already used `metaObject()->className()` in the object tree. Some other things it can tell you:

- `className()`, and `superClass()` for the base class's meta-object,
- `inherits(...)`: is this class derived from that one?
- `methodCount()` and `method(i)`: signals, slots and invokable methods,
- `propertyCount()` and `property(i)`: properties,
- `enumeratorCount()` and `enumerator(i)`: registered enums.

Everything is numbered with base classes first. So `QObject`'s own members come before `QuoteSource`'s, which come before `ReplaySource`'s. We'll use that to skip `QObject`'s built-in `objectName` property later.

---

## qobject_cast vs dynamic_cast

`qobject_cast<T *>(obj)` returns `obj` as a `T *` if it really is a `T` (or derived from it), and `nullptr` if it isn't. That's exactly what `dynamic_cast` does. So why does Qt have its own?

- **It doesn't need C++ RTTI.** It reads the meta-object instead. Some projects turn RTTI off; `qobject_cast` keeps working.
- **It works across library boundaries.** `dynamic_cast` can fail across shared libraries on some platforms when type information gets duplicated. `qobject_cast` compares meta-objects, which are unique.
- **It's usually faster**, because it walks a short chain of meta-objects instead of the compiler's type information.

The catch: the target class must have `Q_OBJECT`. If it doesn't, Qt 6 refuses at compile time with "qobject_cast requires the type to have a Q_OBJECT macro". (That's another reason Lesson 7 said to always add it.)

Use `qobject_cast` for `QObject` types and `dynamic_cast` for everything else. And as always with casts, if you find yourself writing lots of them, a virtual function is often the better design. We'll use one, deliberately, where it fits: a summary that only makes sense for replay sources.

There's also `obj->inherits("marketwatch::QuoteSource")`, which takes the class name as a string. Handy when you only have a name, such as in a config file. Note the full name, namespace included.

---

## Properties

A **property** is a named value on an object that the meta-object system knows how to read, and optionally write. You declare one with the `Q_PROPERTY` macro, right after `Q_OBJECT`:

```cpp
Q_PROPERTY(int maxBackoffMs READ maxBackoffMs WRITE setMaxBackoffMs NOTIFY maxBackoffChanged)
```

The parts:

- **type and name**: `int maxBackoffMs`. The name is what you use from outside: `obj->property("maxBackoffMs")`.
- **`READ getter`**: the member function that returns the value. Required (unless you use `MEMBER`).
- **`WRITE setter`**: the function that sets it. Leave it out and the property is read-only.
- **`NOTIFY signal`**: the signal emitted when the value changes. It lets other code (and in GUI land, QML bindings) react to changes. The signal should be emitted only on an actual change.
- **`CONSTANT`**: the value never changes after construction. No setter, no notify signal.

A few others you'll see:

- **`MEMBER m_x`** generates the getter and setter for you, straight from a member variable. Short, but you can't validate the value, so we don't use it here.
- **`RESET`** names a function that restores the default.
- **`BINDABLE`** is Qt 6's bindable property system (`QProperty`), where one property can be defined as an expression of others and updates automatically. It's powerful, and mostly used in QML-heavy code. We'll leave it there.

A property doesn't store anything. It's a description that points at your getter and setter, so the C++ API stays exactly as it was. `scheduler->maxBackoffMs()` still works, and is still the fastest way when you know the type at compile time. Properties add a *second*, by-name way in.

### Choosing property types

The meta-object system moves property values around as `QVariant`s (more on those below). So property types should be types `QVariant` handles well: `int`, `bool`, `double`, `QString`, `QDateTime`, registered enums, and so on.

That's why `PollScheduler` gets an `int maxBackoffMs` property next to its `std::chrono::milliseconds maxBackoff()`. A config file says "2000", and Qt can convert the string "2000" to an `int`. It has no idea how to turn a string into a `std::chrono::duration`. Keep the strongly typed C++ API for code, and add simple-typed property accessors for the outside world.

Same story for prices. Our `Price` is `std::int64_t`. That's `long` on Linux and macOS but `long long` on Windows, so the property uses Qt's `qint64`, which means the same type name everywhere, and converts implicitly to and from `Price`.

---

## Enums the meta-object system knows

C++ can't turn an enum value into its name. Every codebase grows its own `toString(State)` switch statement, and it's always one value out of date.

`Q_ENUM` fixes that. Put it right after an enum declared inside a `Q_OBJECT` class:

```cpp
enum class State { Idle, Active, Failing, Exhausted };
Q_ENUM(State)
```

moc records the names. Then:

```cpp
const QMetaEnum states = QMetaEnum::fromType<QuoteSource::State>();
states.valueToKey(int(QuoteSource::State::Failing)); // "Failing"
states.keyToValue("Exhausted", &ok);                // 3, with ok == true
```

`Q_ENUM` also registers the enum type, so it can be a property type and live in a `QVariant`. For enums used as bit flags, there's `Q_FLAG`, which handles combinations like `Read | Write`.

For an enum that isn't inside a class, use `Q_ENUM_NS` with a `Q_NAMESPACE` in the namespace. We'll keep ours inside classes.

---

## Adding properties to MarketWatch

Time to put this to work. Four classes get properties.

### QuoteSource: a state you can read

A source is either `Idle` (not polled yet), `Active` (last poll gave a quote), `Failing` (last poll failed) or `Exhausted` (nothing left). Replace **`src/core/quotesource.h`**:

```cpp
#pragma once

#include "quote.h"

#include <QObject>
#include <QString>

namespace marketwatch {

// Base class for anything that produces quotes: a replayed tape today,
// an HTTP price API in Part 8.
class QuoteSource : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sourceId READ sourceId CONSTANT)
    Q_PROPERTY(State state READ state NOTIFY stateChanged)

public:
    enum class State { Idle, Active, Failing, Exhausted };
    Q_ENUM(State)

    explicit QuoteSource(const QString &sourceId, QObject *parent = nullptr);
    ~QuoteSource() override;

    // The id doubles as the QObject's objectName, so findChild() can use it.
    QString sourceId() const;
    State state() const;

    // Asks for fresh data. Results arrive later through the signals below,
    // which is what lets a network source answer seconds after the call.
    virtual void poll() = 0;
    virtual bool atEnd() const = 0;

signals:
    void quoteReceived(const marketwatch::Quote &quote);
    void errorOccurred(const QString &message);
    void exhausted();
    void stateChanged(marketwatch::QuoteSource::State state);

private:
    void setState(State state);

    State m_state = State::Idle;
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

    // The base class tracks state by listening to its own signals, so
    // subclasses only have to emit them.
    connect(this, &QuoteSource::quoteReceived, this, [this] { setState(State::Active); });
    connect(this, &QuoteSource::errorOccurred, this, [this] { setState(State::Failing); });
    connect(this, &QuoteSource::exhausted, this, [this] { setState(State::Exhausted); });
}

QuoteSource::~QuoteSource() = default;

QString QuoteSource::sourceId() const
{
    return objectName();
}

QuoteSource::State QuoteSource::state() const
{
    return m_state;
}

void QuoteSource::setState(State state)
{
    if (state == m_state)
        return; // NOTIFY signals fire on real changes only
    m_state = state;
    emit stateChanged(m_state);
}

} // namespace marketwatch
```

How does the base class know the state? It listens to its own signals. The constructor connects `quoteReceived`, `errorOccurred` and `exhausted` to small lambdas that set the state. Subclasses only have to emit the signals they already emit, and the state stays correct. No changes to `ReplaySource::poll()`, and the HTTP source in Part 8 gets it for free.

`setState()` returns early if nothing changed, so `stateChanged` fires on real changes only, as a `NOTIFY` signal should.

The signal's parameter is written `marketwatch::QuoteSource::State`, fully qualified, for the same string-matching reason as `marketwatch::Quote` in Lesson 8.

### ReplaySource: how much tape is left

In **`src/core/replaysource.h`**, add one line under `Q_OBJECT`:

```cpp
    Q_PROPERTY(qsizetype remaining READ remaining)
```

That's it. It reads the existing `remaining()` function. No `NOTIFY` this time: `remaining` changes on every quote, and anyone who cares can listen to `quoteReceived`. Leaving out `NOTIFY` is fine for values nobody needs to watch.

### PriceAlert: adjustable thresholds

Traders move their alerts. Replace **`src/core/pricealert.h`**:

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
    Q_PROPERTY(QString symbol READ symbol CONSTANT)
    Q_PROPERTY(Direction direction READ direction CONSTANT)
    Q_PROPERTY(qint64 threshold READ threshold WRITE setThreshold NOTIFY thresholdChanged)
    Q_PROPERTY(bool armed READ isArmed WRITE setArmed NOTIFY armedChanged)

public:
    enum class Direction { Above, Below };
    Q_ENUM(Direction)

    PriceAlert(const QString &symbol, Direction direction, Price threshold,
               QObject *parent = nullptr);

    QString symbol() const;
    Direction direction() const;
    Price threshold() const;
    void setThreshold(Price threshold);

    bool isArmed() const;
    void setArmed(bool armed);

    // Callable by name through the meta-object system.
    Q_INVOKABLE void rearm();

public slots:
    void evaluate(const QString &symbol, marketwatch::Price previous,
                  marketwatch::Price current);

signals:
    void triggered(const QString &symbol, marketwatch::Price threshold,
                   marketwatch::Price price);
    void thresholdChanged(qint64 threshold);
    void armedChanged(bool armed);

private:
    bool crossed(Price previous, Price current) const;
    void updateName();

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
    updateName();
}

QString PriceAlert::symbol() const { return m_symbol; }
PriceAlert::Direction PriceAlert::direction() const { return m_direction; }
Price PriceAlert::threshold() const { return m_threshold; }
bool PriceAlert::isArmed() const { return m_armed; }

void PriceAlert::setThreshold(Price threshold)
{
    if (threshold == m_threshold)
        return;
    m_threshold = threshold;
    updateName();
    emit thresholdChanged(m_threshold);
}

void PriceAlert::setArmed(bool armed)
{
    if (armed == m_armed)
        return;
    m_armed = armed;
    emit armedChanged(m_armed);
}

void PriceAlert::rearm()
{
    setArmed(true);
}

void PriceAlert::evaluate(const QString &symbol, Price previous, Price current)
{
    if (!m_armed || symbol != m_symbol || !crossed(previous, current))
        return;

    setArmed(false);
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

void PriceAlert::updateName()
{
    // A readable name for object-tree dumps: "INFY above 1532.00"
    const QString word = (m_direction == Direction::Above) ? "above" : "below";
    setObjectName(m_symbol + ' ' + word + ' ' + QString::fromStdString(formatPrice(m_threshold)));
}

} // namespace marketwatch
```

What changed:

- **Four properties.** `symbol` and `direction` are `CONSTANT`. `threshold` and `armed` are writable, each with a setter that only emits on a real change.
- **`Q_ENUM(Direction)`**, so the direction prints as `Above` rather than `0`.
- **`setThreshold()` renames the object**, so the object tree stays truthful: "TCS above 3200.00" becomes "TCS above 3140.00". The naming code moved into `updateName()` so both the constructor and the setter can use it.
- **`evaluate()` uses `setArmed(false)`** instead of assigning the member, so `armedChanged` fires when an alert triggers.
- **`rearm()` is `Q_INVOKABLE`.** More on that next.

### PollScheduler: running state and the backoff cap

In **`src/core/pollscheduler.h`**, add three properties under `Q_OBJECT`:

```cpp
    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    Q_PROPERTY(int maxBackoffMs READ maxBackoffMs WRITE setMaxBackoffMs NOTIFY maxBackoffChanged)
    Q_PROPERTY(int activeSources READ activeSourceCount)
```

Add the `int` accessors after `maxBackoff()`:

```cpp
    // Property-friendly versions: QVariant and config files speak int.
    int maxBackoffMs() const;
    void setMaxBackoffMs(int ms);
```

And two signals after `finished()`:

```cpp
    void runningChanged(bool running);
    void maxBackoffChanged(int ms);
```

In **`src/core/pollscheduler.cpp`**, replace `start()`, `stop()` and `setMaxBackoff()`, and add the two new functions after `setMaxBackoff()`:

```cpp
void PollScheduler::start()
{
    for (const Entry &entry : m_entries)
        entry.timer->start(entry.baseInterval);

    if (!m_running) {
        m_running = true;
        emit runningChanged(true);
    }
}

void PollScheduler::stop()
{
    for (const Entry &entry : m_entries)
        entry.timer->stop();

    if (m_running) {
        m_running = false;
        emit runningChanged(false);
    }
}
```

```cpp
void PollScheduler::setMaxBackoff(milliseconds cap)
{
    if (cap <= milliseconds{0} || cap == m_maxBackoff)
        return;
    m_maxBackoff = cap;
    emit maxBackoffChanged(maxBackoffMs());
}

int PollScheduler::maxBackoffMs() const
{
    return static_cast<int>(m_maxBackoff.count());
}

void PollScheduler::setMaxBackoffMs(int ms)
{
    setMaxBackoff(milliseconds{ms});
}
```

Finally, at the end of `retire()`, stop the scheduler when the last source goes, so `running` reads `false` afterwards:

```cpp
    if (m_entries.empty()) {
        stop();
        emit finished();
    }
```

---

## Calling methods by name

A method marked `Q_INVOKABLE` (or declared as a slot) is listed in the meta-object, and can be called by name:

```cpp
QMetaObject::invokeMethod(alert, "rearm");
```

It returns `false` if there's no such method, instead of crashing. Why would you want this, when `alert->rearm()` is right there?

- **When the name comes from outside**: a command typed into an admin console, a message from another process, a test script.
- **To call a method later, or on another thread.** `QMetaObject::invokeMethod(obj, "rearm", Qt::QueuedConnection)` posts the call to `obj`'s event loop, exactly like a queued signal. Qt 6 also has a type-safe version that takes a pointer to member function or a lambda instead of a string: `QMetaObject::invokeMethod(alert, &PriceAlert::rearm, Qt::QueuedConnection)`. Prefer that one whenever you know the method at compile time; it's checked by the compiler.

We'll use the queued form in Part 9 to hand work to objects on other threads.

---

## QVariant

Properties go in and out as `QVariant`, so let's get to know it.

A `QVariant` holds one value of (almost) any type, and remembers which type it is:

```cpp
QVariant v = 2000;                    // holds an int
v.metaType().name();                  // "int"
v.toInt();                            // 2000
v.toString();                         // "2000"

QVariant s = QString("2000");
s.canConvert<int>();                  // true: Qt knows string -> int
s.convert(QMetaType::fromType<int>()); // true, s now holds the int 2000

QVariant bad = QString("fast");
bad.convert(QMetaType::fromType<int>()); // false: not a number
```

The key ideas:

- **It's a value type.** Copy it, store it in containers. `QVariantMap` is `QMap<QString, QVariant>`, and `QVariantList` is `QList<QVariant>`. Qt's JSON, settings and SQL classes all speak these.
- **It knows its type at run time**, as a `QMetaType`. Qt's type registry holds every type Qt knows about, by name and by id. Built-in types are always there; Qt 6 adds your own types automatically when they're used in signals, properties or `QVariant::fromValue()`.
- **It converts.** `toInt()`, `toString()`, `toBool()` and friends convert between common types, and `convert()` tells you whether it worked.
- **Your own types work too.** `QVariant::fromValue(quote)` stores a `Quote`, and `v.value<Quote>()` gets it back. That's what `QSignalSpy` did in Lesson 8.

One sharp edge: `toInt()` on something that isn't a number returns 0. If you need to know whether it worked, pass a `bool *ok`, or use `convert()` and check the result, as our settings loader does.

---

## A status report from properties

Now we can describe *any* object without knowing its class. We'll extend Lesson 7's object tree so it can print each object's properties.

Replace **`src/core/objecttree.h`**:

```cpp
#pragma once

#include <string>
#include <vector>

class QObject;

namespace marketwatch {

enum class TreeDetail { NamesOnly, WithProperties };

// One line per object, children indented under their parent:
//   MarketSession "session"
//     ReplaySource "nse-equities"  sourceId=nse-equities state=Active remaining=4
// The core library never prints, so we return lines and let the app decide.
std::vector<std::string> describeObjectTree(const QObject *root,
                                            TreeDetail detail = TreeDetail::NamesOnly);

// "name=value" for every property a class declares beyond QObject's own.
std::string describeProperties(const QObject *object);

} // namespace marketwatch
```

And **`src/core/objecttree.cpp`**:

```cpp
#include "objecttree.h"

#include <QMetaEnum>
#include <QMetaObject>
#include <QMetaProperty>
#include <QObject>
#include <QVariant>

#include <format>

namespace marketwatch {

namespace {

std::string valueText(const QObject *object, const QMetaProperty &property)
{
    const QVariant value = property.read(object);

    // Enums: print the key ("Exhausted"), not the number (3).
    if (property.isEnumType()) {
        const char *key = property.enumerator().valueToKey(value.toInt());
        return key ? key : "?";
    }
    return value.toString().toStdString();
}

void describe(const QObject *object, int depth, TreeDetail detail,
              std::vector<std::string> &lines)
{
    const std::string name = object->objectName().isEmpty()
                                 ? std::string("(unnamed)")
                                 : std::format("\"{}\"", object->objectName().toStdString());

    std::string line = std::format("{:{}}{} {}", "", depth * 2,
                                   object->metaObject()->className(), name);
    if (detail == TreeDetail::WithProperties) {
        const std::string properties = describeProperties(object);
        if (!properties.empty())
            line += "  " + properties;
    }
    lines.push_back(std::move(line));

    for (const QObject *child : object->children())
        describe(child, depth + 1, detail, lines);
}

} // namespace

std::vector<std::string> describeObjectTree(const QObject *root, TreeDetail detail)
{
    std::vector<std::string> lines;
    if (root != nullptr)
        describe(root, 0, detail, lines);
    return lines;
}

std::string describeProperties(const QObject *object)
{
    std::string text;
    if (object == nullptr)
        return text;

    const QMetaObject *meta = object->metaObject();

    // Properties are numbered base class first. Starting at QObject's
    // count skips objectName, which we already print.
    for (int i = QObject::staticMetaObject.propertyCount(); i < meta->propertyCount(); ++i) {
        const QMetaProperty property = meta->property(i);
        if (!text.empty())
            text += ' ';
        text += std::format("{}={}", property.name(), valueText(object, property));
    }
    return text;
}

} // namespace marketwatch
```

The interesting part is `describeProperties()`:

- `metaObject()` gives us the object's real class description.
- We loop from `QObject::staticMetaObject.propertyCount()` to `meta->propertyCount()`. Since base-class properties come first, that skips exactly `QObject`'s own (`objectName`), which the tree prints anyway.
- `property.read(object)` calls the getter and hands back a `QVariant`.
- For enum properties, `property.enumerator()` gives the `QMetaEnum`, which turns the number into its key.

Not one line of this mentions `PriceAlert` or `PollScheduler`. Add a property to any class, and it shows up in the report. Add a new class with properties, and it shows up too.

---

## A settings loader from properties

The second use is the reverse: setting values by name. Settings will come from a config file (Lesson 27 reads INI files with `QSettings`, which hands you `QVariant`s). The keys look like `objectName.propertyName`.

Create **`src/core/settingsapplier.h`**:

```cpp
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

class QObject;

namespace marketwatch {

struct SettingsReport
{
    QStringList applied;
    QStringList errors;

    bool ok() const { return errors.isEmpty(); }
};

// Applies "objectName.propertyName" = value pairs to the object tree under
// root, through the meta-object system. Values may be strings ("2000"), as
// they are when they come from a config file; they're converted to the
// property's type, and anything that doesn't fit is reported, not guessed.
SettingsReport applySettings(QObject *root, const QVariantMap &settings);

} // namespace marketwatch
```

And **`src/core/settingsapplier.cpp`**:

```cpp
#include "settingsapplier.h"

#include <QMetaObject>
#include <QMetaProperty>
#include <QObject>

namespace marketwatch {

namespace {

QObject *findByName(QObject *root, const QString &name)
{
    if (root->objectName() == name)
        return root;
    return root->findChild<QObject *>(name); // searches the whole subtree
}

} // namespace

SettingsReport applySettings(QObject *root, const QVariantMap &settings)
{
    SettingsReport report;
    if (root == nullptr) {
        report.errors << "no object tree to configure";
        return report;
    }

    for (auto it = settings.cbegin(); it != settings.cend(); ++it) {
        const QString &key = it.key();

        // Split at the last dot: object names may contain dots
        // ("INFY above 1532.00"), property names never do.
        const qsizetype dot = key.lastIndexOf('.');
        if (dot <= 0 || dot == key.size() - 1) {
            report.errors << key + ": expected objectName.propertyName";
            continue;
        }
        const QString objectName = key.left(dot);
        const QByteArray propertyName = key.mid(dot + 1).toLatin1();

        QObject *target = findByName(root, objectName);
        if (target == nullptr) {
            report.errors << key + ": no object named \"" + objectName + "\"";
            continue;
        }

        const QMetaObject *meta = target->metaObject();
        const int index = meta->indexOfProperty(propertyName.constData());
        if (index < 0) {
            // setProperty() would quietly create a *dynamic* property here,
            // which is exactly how a typo in a config file goes unnoticed.
            report.errors << key + ": " + meta->className() + " has no such property";
            continue;
        }

        const QMetaProperty property = meta->property(index);
        if (!property.isWritable()) {
            report.errors << key + ": property is read-only";
            continue;
        }

        QVariant value = it.value();
        if (!value.convert(property.metaType())) {
            report.errors << key + ": \"" + it.value().toString() + "\" is not a valid "
                                 + property.typeName();
            continue;
        }

        if (!property.write(target, value)) {
            report.errors << key + ": rejected by the object";
            continue;
        }
        report.applied << key;
    }
    return report;
}

} // namespace marketwatch
```

And list both in **`src/core/CMakeLists.txt`**, after `objecttree.h objecttree.cpp`:

```cmake
    settingsapplier.h settingsapplier.cpp
```

It checks every step and explains every failure, because a config loader that silently ignores mistakes is worse than none:

- **No such object?** `findChild<QObject *>(name)` searches the whole tree (recursive by default, remember).
- **No such property?** `indexOfProperty()` returns -1.
- **Read-only?** `isWritable()` says so.
- **Wrong type?** `convert()` to the property's `metaType()` fails, and we report the type name.
- **Rejected?** `write()` returns `false` if the setter couldn't be called.

### The dynamic property trap

`QObject` has a shortcut: `obj->setProperty("name", value)`. Why don't we just call that?

Because when the name isn't a declared property, `setProperty()` doesn't fail. It creates a **dynamic property**: an extra name-value pair stored on that one object, at run time. That's a real feature (it's handy for tagging objects with extra data). But in a config loader, it means a typo like `maxBackof` would "succeed", the real setting would keep its old value, and nobody would know. That's why we look the property up first. One of our tests checks that no dynamic properties appear.

---

## Using it in main.cpp

Replace **`src/app/main.cpp`**:

```cpp
#include "alertengine.h"
#include "consoleticker.h"
#include "marketsession.h"
#include "objecttree.h"
#include "pollscheduler.h"
#include "pricebook.h"
#include "replaysource.h"
#include "sampletapes.h"
#include "settingsapplier.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTimer>
#include <QVariantMap>

#include <chrono>
#include <memory>
#include <print>

using namespace marketwatch;
using namespace std::chrono_literals;

namespace {

void addSampleAlerts(AlertEngine &alerts)
{
    alerts.addAlert("INFY", PriceAlert::Direction::Above, price(1532, 0));
    alerts.addAlert("RELIANCE", PriceAlert::Direction::Below, price(1248, 0));
    alerts.addAlert("NIFTY 50", PriceAlert::Direction::Above, price(26150, 0));
    alerts.addAlert("TCS", PriceAlert::Direction::Above, price(3200, 0)); // won't fire today
}

// Stand-in for a config file. Lesson 27 loads the same kind of map from
// an INI file with QSettings; applySettings() won't need to change.
QVariantMap sampleSettings()
{
    return {
        {"scheduler.maxBackoffMs", "2000"},
        {"TCS above 3200.00.threshold", "314000"},  // move the TCS alert closer
        {"INFY above 1532.00.threshold", "1535.00"}, // mistake: wants paise, not rupees
        {"scheduler.activeSources", 5},              // mistake: read-only
        {"nse-futures.state", "Active"},             // mistake: no such object
    };
}

void reportSettings(const SettingsReport &report)
{
    for (const QString &key : report.applied)
        std::println("config: applied {}", key.toStdString());
    for (const QString &error : report.errors)
        std::println(stderr, "config: ERROR {}", error.toStdString());
}

void printReplaySummary(const MarketSession &session)
{
    for (QuoteSource *source : session.sources()) {
        // Only replay sources have a tape. qobject_cast says which ones are.
        if (const auto *replay = qobject_cast<ReplaySource *>(source))
            std::println("{}: replay source, {} quotes left on tape",
                         replay->sourceId().toStdString(), replay->remaining());
        else
            std::println("{}: live source", source->sourceId().toStdString());
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName("marketwatch");
    QCoreApplication::setApplicationVersion(MARKETWATCH_VERSION);

    std::println("MarketWatch {}", MARKETWATCH_VERSION);

    MarketSession session;
    session.addSource(std::make_unique<ReplaySource>("nse-equities", equitiesMorningTape()), 300ms);

    auto indices = std::make_unique<ReplaySource>("nse-indices", indicesMorningTape());
    indices->simulateOutage(3, 3); // polls 3, 4 and 5 fail
    session.addSource(std::move(indices), 500ms);

    addSampleAlerts(*session.alertEngine());
    reportSettings(applySettings(&session, sampleSettings()));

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
    QObject::connect(session.alertEngine(), &AlertEngine::alertTriggered, &printAlert);

    PollScheduler *scheduler = session.scheduler();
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
    printLines(describeObjectTree(&session));
    std::println("\nReplay:");

    const int exitCode = app.exec(); // the event loop runs here until quit()

    std::println("\nEvent loop finished after {} ms with exit code {}", uptime.elapsed(), exitCode);

    std::println("\nFinal state:");
    printLines(describeObjectTree(&session, TreeDetail::WithProperties));
    std::println("");
    printReplaySummary(session);

    return exitCode;
}
```

What's new compared with Lesson 9:

- **`sampleSettings()`** stands in for a config file. One good setting moves the TCS alert, one replaces the hard-coded `setMaxBackoff(2s)` line from Lesson 9, and three contain the kind of mistakes real config files contain.
- **`applySettings()`** runs after the alerts are added and before the loop starts, and its report is printed.
- **After the loop**, we print the tree with properties, and a summary that uses `qobject_cast` to pick out the replay sources. Today they all are; in Part 8 there'll be a live source next to them.

The values in `sampleSettings()` are strings, even the numbers, because that's what you get from a text file. The loader converts them.

### Build and run

Build and run (quotes and heartbeats trimmed):

```text
MarketWatch 0.1.0
config: applied TCS above 3200.00.threshold
config: applied scheduler.maxBackoffMs
config: ERROR INFY above 1532.00.threshold: "1535.00" is not a valid qlonglong
config: ERROR nse-futures.state: no object named "nse-futures"
config: ERROR scheduler.activeSources: property is read-only

Object tree:
marketwatch::MarketSession "session"
  marketwatch::PriceBook "price-book"
  marketwatch::AlertEngine "alerts"
    marketwatch::PriceAlert "INFY above 1532.00"
    marketwatch::PriceAlert "RELIANCE below 1248.00"
    marketwatch::PriceAlert "NIFTY 50 above 26150.00"
    marketwatch::PriceAlert "TCS above 3140.00"
  ...

Replay:
...

Event loop finished after 8110 ms with exit code 0

Final state:
marketwatch::MarketSession "session"
  marketwatch::PriceBook "price-book"
  marketwatch::AlertEngine "alerts"
    marketwatch::PriceAlert "INFY above 1532.00"  symbol=INFY direction=Above threshold=153200 armed=false
    marketwatch::PriceAlert "RELIANCE below 1248.00"  symbol=RELIANCE direction=Below threshold=124800 armed=false
    marketwatch::PriceAlert "NIFTY 50 above 26150.00"  symbol=NIFTY 50 direction=Above threshold=2615000 armed=false
    marketwatch::PriceAlert "TCS above 3140.00"  symbol=TCS direction=Above threshold=314000 armed=true
  marketwatch::PollScheduler "scheduler"  running=false maxBackoffMs=2000 activeSources=0
  marketwatch::ReplaySource "nse-equities"  sourceId=nse-equities state=Exhausted remaining=0
  marketwatch::ReplaySource "nse-indices"  sourceId=nse-indices state=Exhausted remaining=0

nse-equities: replay source, 0 quotes left on tape
nse-indices: replay source, 0 quotes left on tape
```

[SCREENSHOT 2: Application Output pane showing the config lines at the top and the Final state tree with properties]

Read it top to bottom:

- **The settings report.** Two applied, three errors, each with a reason. `qlonglong` is the registered name of `qint64`: the meta-object system reports the canonical type name. The threshold mistake is a good one to catch: the alert wants paise, and "1535.00" isn't a whole number.
- **The renamed alert.** "TCS above 3200.00" is now "TCS above 3140.00", and that's the name in the tree. Settings are applied in key order (`QVariantMap` is sorted), and each key is looked up when its turn comes, so the original name is the one to use.
- **The final state** tells the whole story of the session: three alerts fired (`armed=false`), TCS never got there, the scheduler stopped by itself, both tapes ran out. Not one line of code in `objecttree.cpp` knows any of those classes.
- **The scheduler's timers are gone** from the final tree: `deleteLater()` from Lesson 9 did its job before the loop exited.

---

## Qt vs the standard library: QVariant, std::variant and std::any

The standard library has two types that overlap with `QVariant`, and they're both good at different things.

**`std::variant<Ts...>`** (C++17) holds exactly one of a *fixed list* of types, chosen at compile time. If our settings were plain C++, a setting value could be:

```cpp
using SettingValue = std::variant<bool, std::int64_t, double, std::string>;

std::string describe(const SettingValue &value)
{
    return std::visit([](const auto &v) -> std::string {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, bool>)
            return v ? "true" : "false";
        else if constexpr (std::is_same_v<T, std::string>)
            return '"' + v + '"';
        else
            return std::to_string(v);
    }, value);
}
```

`std::visit` makes you handle every alternative, checked at compile time, and the value is stored inline with no heap allocation. `std::get_if<std::int64_t>(&value)` gives you a pointer to the value if it holds that type, or `nullptr`.

**`std::any`** (C++17) holds a value of *any* copyable type, like `QVariant`. But it only gives the value back if you ask for exactly the right type:

```cpp
std::any anything = std::int64_t{2000};
std::any_cast<int>(anything);          // throws std::bad_any_cast: it's not an int
std::any_cast<std::int64_t>(anything); // 2000
```

No conversions, no type names you can print portably, no idea how to turn "2000" into a number.

How they compare:

- **Set of types**: `std::variant` has a fixed list in the type. `std::any` and `QVariant` take anything.
- **Type safety**: `std::variant` with `std::visit` is checked at compile time. `std::any` checks at run time and throws. `QVariant` checks at run time and returns a default value (or `false` from `convert()`).
- **Conversions**: only `QVariant` converts between types ("2000" to `int`, `int` to `QString`, enum to its key).
- **Introspection**: only `QVariant` knows its type's name, and can be read and written through the meta-object system, properties, `QSettings`, JSON and SQL.
- **Dependencies**: the standard types need nothing but the standard library.

The practical rule:

- Use **`std::variant`** inside your own logic, when you know the set of alternatives. A parsed CSV cell that's a number, a date or text. A result that's a value or an error.
- Use **`QVariant`** at the edges where Qt hands you data: properties, settings, JSON, SQL rows.
- Reach for **`std::any`** rarely. If you don't know the type at all, you usually want `QVariant`'s conversions or a better design.

### And C++26 reflection?

C++26 adds static reflection: the compiler can describe a class's members to your code at compile time, without macros or code generators. In time, that could do much of what moc does. But compilers are only starting to implement it, Qt 6.12 doesn't use it, and moc's run-time features (connections by name, dynamic properties, queued calls) go beyond compile-time reflection anyway. For this series, moc is the tool.

---

## Testing the meta-object features

Create **`tests/tst_introspection.cpp`**:

```cpp
#include "objecttree.h"
#include "pollscheduler.h"
#include "pricealert.h"
#include "replaysource.h"
#include "sampletapes.h"
#include "settingsapplier.h"

#include <QMetaEnum>
#include <QSignalSpy>
#include <QTest>

using namespace marketwatch;

class TestIntrospection : public QObject
{
    Q_OBJECT

private slots:
    void appliesValidSettings();
    void reportsBadSettings_data();
    void reportsBadSettings();
    void enumKeysComeFromMoc();
    void qobjectCastChecksTheRealType();
    void invokesMethodByName();
    void describesProperties();
};

void TestIntrospection::appliesValidSettings()
{
    QObject root;
    root.setObjectName("session");
    auto *scheduler = new PollScheduler(&root);
    QSignalSpy changed(scheduler, &PollScheduler::maxBackoffChanged);

    const SettingsReport report = applySettings(&root, {{"scheduler.maxBackoffMs", "2500"}});

    QVERIFY(report.ok());
    QCOMPARE(report.applied, QStringList{"scheduler.maxBackoffMs"});
    QCOMPARE(scheduler->maxBackoffMs(), 2500);
    QCOMPARE(changed.count(), 1);
}

void TestIntrospection::reportsBadSettings_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<QVariant>("value");

    QTest::newRow("no dot") << QString("scheduler") << QVariant(1);
    QTest::newRow("unknown object") << QString("nse-futures.state") << QVariant("Active");
    QTest::newRow("unknown property") << QString("scheduler.maxBackof") << QVariant(100);
    QTest::newRow("read-only") << QString("scheduler.activeSources") << QVariant(5);
    QTest::newRow("not a number") << QString("scheduler.maxBackoffMs") << QVariant("fast");
}

void TestIntrospection::reportsBadSettings()
{
    QFETCH(QString, key);
    QFETCH(QVariant, value);

    QObject root;
    auto *scheduler = new PollScheduler(&root);
    const int before = scheduler->maxBackoffMs();

    const SettingsReport report = applySettings(&root, {{key, value}});

    QCOMPARE(report.errors.size(), 1);
    QVERIFY(report.applied.isEmpty());
    QCOMPARE(scheduler->maxBackoffMs(), before);
    QVERIFY(scheduler->dynamicPropertyNames().isEmpty()); // no typo-properties created
}

void TestIntrospection::enumKeysComeFromMoc()
{
    const QMetaEnum states = QMetaEnum::fromType<QuoteSource::State>();
    QCOMPARE(states.keyCount(), 4);
    QCOMPARE(QByteArray(states.valueToKey(int(QuoteSource::State::Failing))), QByteArray("Failing"));

    bool ok = false;
    const int value = states.keyToValue("Exhausted", &ok);
    QVERIFY(ok);
    QCOMPARE(QuoteSource::State(value), QuoteSource::State::Exhausted);
}

void TestIntrospection::qobjectCastChecksTheRealType()
{
    ReplaySource replay("nse-indices", indicesMorningTape());
    PollScheduler scheduler;

    QObject *a = &replay;
    QObject *b = &scheduler;

    QCOMPARE(qobject_cast<ReplaySource *>(a), &replay);
    QVERIFY(qobject_cast<QuoteSource *>(a) != nullptr); // base classes work too
    QCOMPARE(qobject_cast<ReplaySource *>(b), nullptr);
    QVERIFY(a->inherits("marketwatch::QuoteSource"));
}

void TestIntrospection::invokesMethodByName()
{
    PriceAlert alert("INFY", PriceAlert::Direction::Above, price(1532, 0));
    alert.setArmed(false);

    QVERIFY(QMetaObject::invokeMethod(&alert, "rearm"));
    QVERIFY(alert.isArmed());
    QVERIFY(!QMetaObject::invokeMethod(&alert, "explode")); // no such method: false, no crash
}

void TestIntrospection::describesProperties()
{
    ReplaySource replay("nse-indices", indicesMorningTape());
    replay.poll();

    QCOMPARE(describeProperties(&replay),
             std::string("sourceId=nse-indices state=Active remaining=5"));
}

QTEST_APPLESS_MAIN(TestIntrospection)
#include "tst_introspection.moc"
```

And register it at the end of **`tests/CMakeLists.txt`**:

```cmake
marketwatch_add_test(tst_introspection)
```

The tests pin down the important behaviour:

- **`appliesValidSettings`** converts the string "2500" and checks the `NOTIFY` signal fired once.
- **`reportsBadSettings`** is data-driven, one row per kind of mistake. Each must produce exactly one error, change nothing, and create no dynamic properties.
- **`enumKeysComeFromMoc`** checks key-to-value and value-to-key.
- **`qobjectCastChecksTheRealType`** checks casting to the real class, to a base class, and to an unrelated class.
- **`invokesMethodByName`** calls `rearm` by name, and checks that an unknown name returns `false` rather than crashing.
- **`describesProperties`** pins the report format, so a change to it is a conscious decision.

Run all four test executables.

[SCREENSHOT 3: Test Results pane with all four MarketWatch test executables passing, tst_introspection expanded]

---

## Troubleshooting

**A property doesn't show up, or `indexOfProperty()` returns -1.**
Check the `Q_PROPERTY` line is inside the class, after `Q_OBJECT`, and that the name matches exactly (case-sensitive). AUTOMOC regenerates on the next build; if it doesn't seem to, re-run CMake.

**An enum property prints as a number.**
`Q_ENUM(...)` is missing, or it's placed before the enum declaration instead of after it. The enum must also be declared inside the `Q_OBJECT` class (or use `Q_ENUM_NS`).

**`qobject_cast requires the type to have a Q_OBJECT macro`.**
Exactly what it says: add `Q_OBJECT` to the class you're casting to, and rebuild.

**A compile error inside a `moc_*.cpp` file that mentions your property.**
The getter, setter or signal named in `Q_PROPERTY` doesn't exist, or has the wrong signature. The getter must be `const` and return the property type (or something convertible). The setter takes one argument.

**`QMetaProperty::read: Unable to handle unregistered datatype`.**
The property's type isn't in Qt's type registry. Use a Qt-friendly type for the property, or make sure the type is complete (not just forward-declared) where moc's output is compiled.

**`setProperty()` returns `false` but nothing seems wrong.**
For a declared property, the value couldn't be converted or there's no setter. For an undeclared name, it created a dynamic property and returned `false`. Use the `QMetaProperty` route, as in `applySettings()`, to know which.

---

## Part 2 wrap-up

That's Part 2 done. Let's recap what MarketWatch has picked up in four lessons:

- **Lesson 7**: `QObject` subclasses in a parent-child tree, with a `std::unique_ptr` hand-over and `QPointer` for objects we don't own.
- **Lesson 8**: signals and slots decouple the sources from the price book and alerts; `QSignalSpy` tests them.
- **Lesson 9**: the event loop paces each source with its own `QTimer`, backs off on failure, and uses `deleteLater()` where `delete` would be unsafe.
- **Lesson 10**: the meta-object system describes and configures the whole session generically.

That's the backbone of every Qt Core program, and the aggregator project will be built on exactly this core. In Part 6, MarketWatch's `src/core` moves into the aggregator.

## What's next

**Part 3** is about text and output. **Lesson 11** starts with `QString`: why Qt uses UTF-16, how implicit sharing makes copies cheap, and how `QString` compares with `std::string`, `std::u16string` and friends. We've been calling `toStdString()` and `fromStdString()` all through Part 2; next lesson explains what they actually cost.

See you there.

---

## Sources

All accessed December 6, 2026.

- [The Meta-Object System](https://doc.qt.io/qt-6.12/metaobjects.html), Qt 6.12 documentation. moc, `QMetaObject`, `qobject_cast` and `inherits()`.
- [The Property System](https://doc.qt.io/qt-6.12/properties.html), Qt 6.12 documentation. `Q_PROPERTY` attributes, dynamic properties and `setProperty()` behaviour.
- [QMetaObject Struct](https://doc.qt.io/qt-6.12/qmetaobject.html), Qt 6.12 documentation. `invokeMethod`, property and enumerator access, base-class-first numbering.
- [QMetaEnum Class](https://doc.qt.io/qt-6.12/qmetaenum.html), Qt 6.12 documentation. `fromType`, `valueToKey`, `keyToValue`.
- [QObject Class: Q_ENUM, Q_INVOKABLE, qobject_cast](https://doc.qt.io/qt-6.12/qobject.html), Qt 6.12 documentation.
- [QVariant Class](https://doc.qt.io/qt-6.12/qvariant.html), Qt 6.12 documentation. Conversions, `convert()`, `canConvert()`, `fromValue()`.
- [std::variant](https://en.cppreference.com/w/cpp/utility/variant) and [std::any](https://en.cppreference.com/w/cpp/utility/any), cppreference.com.
