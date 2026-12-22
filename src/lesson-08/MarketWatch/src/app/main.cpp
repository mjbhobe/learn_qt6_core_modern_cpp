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
