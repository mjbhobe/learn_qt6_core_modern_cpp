#pragma once

#include "quote.h"

#include <QObject>
#include <QString>

#include <cstddef>
#include <optional>
#include <vector>

namespace marketwatch {

  // A feed of quotes. For now it plays back a recorded "tape", one quote
  // per call, so we can build the whole engine offline.
  class QuoteSource : public QObject {
      Q_OBJECT
    public:
      QuoteSource(const QString &sourceId, std::vector<Quote> tape,
          QObject *parent = nullptr);

      // The id doubles as the QObject's objectName, so findChild() can use it.
      QString sourceId() const;

      // Next quote, or std::nullopt once the tape has run out.
      std::optional<Quote> nextQuote();
      bool atEnd() const;
    private:
      std::vector<Quote> m_tape;
      std::size_t m_next = 0;
  };

} // namespace marketwatch
