#pragma once

#include <QObject>
#include <QString>

// The sender: one share and its last traded price. Change the price
// through setPrice(), and the Stock tells everyone who's listening.
class Stock : public QObject {
    Q_OBJECT
  public:
    explicit Stock(const QString &symbol, QObject *parent = nullptr);

    QString symbol() const;
    qint64 price() const;
    void setPrice(qint64 paise);

  signals:
    void priceChanged(const QString &symbol, qint64 paise);
  private:
    QString m_symbol;
    qint64 m_price = 0;
};

// A receiver with an ordinary member function as its slot.
class TradeLog : public QObject {
    Q_OBJECT

  public slots:
    void record(const QString &symbol, qint64 paise);
};

// A free function can be a slot too.
void printToScreen(const QString &symbol, qint64 paise);
