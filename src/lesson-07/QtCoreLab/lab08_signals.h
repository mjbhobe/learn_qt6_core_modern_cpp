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
