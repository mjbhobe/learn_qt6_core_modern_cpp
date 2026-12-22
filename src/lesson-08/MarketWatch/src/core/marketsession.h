#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

namespace marketwatch {

  class PriceBook;
  class QuoteSource;

  // The root of a running session. Owns the sources and the price book
  // through Qt's parent-child tree, and connects them.
  class MarketSession : public QObject {
      Q_OBJECT
    public:
      explicit MarketSession(QObject *parent = nullptr);

      // Takes ownership. Returns the source, now a child of the session,
      // or nullptr (and the source is destroyed) if the id is already in use.
      QuoteSource *addSource(std::unique_ptr<QuoteSource> source);

      QuoteSource *source(const QString &sourceId) const;
      QList<QuoteSource *> sources() const;

      // Deletes the source. Returns false if there is no such id.
      bool removeSource(const QString &sourceId);

      bool allSourcesAtEnd() const;

      PriceBook *priceBook() const;
    private:
      PriceBook *m_book = nullptr; // child, owned by the tree
  };

} // namespace marketwatch
