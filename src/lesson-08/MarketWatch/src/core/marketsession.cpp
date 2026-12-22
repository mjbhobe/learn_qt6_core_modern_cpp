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
