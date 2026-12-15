// Lesson 7 lab: QObject ownership, one rule at a time.
#include <QObject>
#include <QPointer>
#include <QString>

#include <memory>
#include <print>

#include "lab07_objects.h"

namespace {

  void section(const char *title) { std::println("\n== {} ==", title); }

  std::string nameOf(const QObject *object)
  {
    return object ? object->objectName().toStdString() : std::string("(null)");
  }

} // namespace

int main()
{
  section("1. A parent deletes its children");
  {
    Node session("session");                    // the "parent" class object
    auto *nse = new Node("nse-feed", &session); // children, with new
    new Node("bse-feed", &session);
    new Node("infy-alert", nse); // a grandchild
    std::println("  session has {} children", session.children().size());
  } // only session is destroyed here; it takes the whole tree with it

  section("2. Deleting a child early is safe");
  {
    Node session("session");
    auto *nse = new Node("nse-feed", &session);
    new Node("bse-feed", &session);
    std::println("  session has {} children", session.children().size());
    delete nse; // leaves the tree on its way out
    std::println("  session has {} child left", session.children().size());
  }

  section("3. Finding children by name and type");
  {
    Node session("session");
    auto *nse = new Node("nse-feed", &session);
    new Node("infy-alert", nse);
    auto *plain = new QObject(&session); // a child that isn't a Node
    plain->setObjectName("plain");

    const Node *alert = session.findChild<Node *>("infy-alert");
    std::println("  findChild(\"infy-alert\"): found, parent is {}",
        nameOf(alert->parent()));

    const Node *direct =
        session.findChild<Node *>("infy-alert", Qt::FindDirectChildrenOnly);
    std::println("  same, direct children only: {}", nameOf(direct));

    std::println(
        "  findChildren<Node *>(): {} Nodes (the plain QObject doesn't count)",
        session.findChildren<Node *>().size());
  }

  section("4. setParent(nullptr) takes an object back");
  {
    std::unique_ptr<Node> survivor;
    {
      Node session("session");
      auto *nse = new Node("nse-feed", &session);
      nse->setParent(nullptr); // no parent now: we own it
      survivor.reset(nse);     // so hand it to a unique_ptr
    }
    std::println("  session is gone, {} survived", nameOf(survivor.get()));
  } // the unique_ptr deletes it

  section("5. Handing a unique_ptr over to a parent");
  {
    Node session("session");
    auto feed = std::make_unique<Node>("nse-feed");
    feed->setParent(&session);     // the parent owns it now...
    Node *handle = feed.release(); // ...so the unique_ptr must let go
    std::println(
        "  {}'s parent is {}", nameOf(handle), nameOf(handle->parent()));
  }

  section("6. QPointer notices when an object dies");
  {
    Node session("session");
    QPointer<Node> watcher = new Node("nse-feed", &session);
    std::println("  before delete, watcher is null: {}", watcher.isNull());
    delete watcher.data();
    std::println("  after delete,  watcher is null: {}", watcher.isNull());
  }

  std::println("\nDone.");
  return 0;
}

// #include "lab07_objects.moc"
