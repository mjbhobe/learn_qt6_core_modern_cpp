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
