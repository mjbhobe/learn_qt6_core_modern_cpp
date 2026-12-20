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

// #include "lab08_signals.moc"
