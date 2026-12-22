#pragma once

#include "quote.h"

#include <QObject>
#include <QString>

#include <cstddef>
#include <vector>

namespace marketwatch {

  // A feed of quotes. For now it plays back a recorded "tape", one quote
  // per poll, so we can build the whole engine offline.
  class QuoteSource : public QObject {
      Q_OBJECT
    public:
      QuoteSource(const QString &sourceId, std::vector<Quote> tape,
          QObject *parent = nullptr);

      // The id doubles as the QObject's objectName, so findChild() can use it.
      QString sourceId() const;

      // Asks for the next quote. The answer arrives through quoteReceived()
      // instead of a return value, so whoever cares can listen.
      void poll();
      bool atEnd() const;

    signals:
      void quoteReceived(const marketwatch::Quote &quote);
      void exhausted();
    private:
      std::vector<Quote> m_tape;
      std::size_t m_next = 0;
  };

} // namespace marketwatch
