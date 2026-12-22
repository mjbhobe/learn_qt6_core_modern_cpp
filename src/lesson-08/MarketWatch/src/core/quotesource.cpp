#include "quotesource.h"

#include <utility>

namespace marketwatch {

  QuoteSource::QuoteSource(
      const QString &sourceId, std::vector<Quote> tape, QObject *parent)
      : QObject(parent),
        m_tape(std::move(tape))
  {
    setObjectName(sourceId);
  }

  QString QuoteSource::sourceId() const { return objectName(); }

  void QuoteSource::poll()
  {
    if (atEnd())
      return;

    const Quote quote = m_tape[m_next++];
    emit quoteReceived(quote);

    if (atEnd())
      emit exhausted();
  }

  bool QuoteSource::atEnd() const { return m_next >= m_tape.size(); }

} // namespace marketwatch
