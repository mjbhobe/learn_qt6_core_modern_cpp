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
