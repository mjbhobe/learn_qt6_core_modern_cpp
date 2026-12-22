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
