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
