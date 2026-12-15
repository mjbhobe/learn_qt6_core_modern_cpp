#pragma once

#include <QObject>

#include <print>

// A QObject that announces when it's created and destroyed,
// so we can watch the ownership rules at work.
class Node : public QObject {
    Q_OBJECT
  public:
    explicit Node(const QString &name, QObject *parent = nullptr)
        : QObject(parent)
    {
      setObjectName(name);
      // why name.toStdString()? Because std::println works only with
      // std::string or const char*, not with QString
      std::println("  + {}", name.toStdString());
    }

    ~Node() override { std::println("  - {}", objectName().toStdString()); }
};
