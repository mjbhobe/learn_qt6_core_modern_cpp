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

  std::optional<Quote> QuoteSource::nextQuote()
  {
    if (atEnd())
      return std::nullopt;
    return m_tape[m_next++];
  }

  bool QuoteSource::atEnd() const { return m_next >= m_tape.size(); }

} // namespace marketwatch
