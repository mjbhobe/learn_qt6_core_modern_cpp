#pragma once

#include "quote.h"

#include <QHash>
#include <QObject>
#include <QStringList>

#include <optional>

namespace marketwatch {

  // The latest quote for every symbol we've seen, from any source.
  class PriceBook : public QObject {
      Q_OBJECT
    public:
      explicit PriceBook(QObject *parent = nullptr);

      std::optional<Quote> latest(const QString &symbol) const;
      QStringList symbols() const; // sorted

    public slots:
      void applyQuote(const marketwatch::Quote &quote);

    signals:
      // Emitted for every applied quote. For a symbol's first quote,
      // previous equals current.
      void priceChanged(const QString &symbol, marketwatch::Price previous,
          marketwatch::Price current);
    private:
      QHash<QString, Quote> m_latest;
  };

} // namespace marketwatch
