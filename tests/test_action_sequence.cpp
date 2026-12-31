// SPDX-License-Identifier: MIT
#include "runtime/ActionSequence.hpp"
#include "runtime/WidgetStore.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QUrl>

#define CHECK(expr) do { if (!(expr)) { qCritical() << __LINE__ << #expr; return 1; } } while (false)

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
    const QVariantMap call{{"kind","provider"}, {"provider","ext.example"}, {"target","increment"}, {"argument",""}};
    const QVariantMap wait{{"kind","wait"}, {"provider","ext.example"}, {"field","text"},
                           {"argument","Count: 1"}, {"ms",1000}};
    const QVariantMap launch{{"kind","launch"},{"target","example.desktop"}};
    const QVariantMap delay{{"kind","delay"},{"ms",1}};
    auto condition = wait;
    condition.remove("ms");
    condition["kind"] = "if";
    const auto make = [](const QVariantList& steps) {
        return QVariantMap{{"version",1},{"steps",steps}};
    };
    const auto flow = make({call,wait,delay,launch});
    QVariant current;
    int sent = 0;
    bool accept = true;
    ActionSequence::Completion reply;
    ActionSequence runner([&](const QVariantMap&, ActionSequence::Completion next) {
        ++sent;
        reply = std::move(next);
        return accept;
    }, [&](const QString&, const QString&) { return current; });
    CHECK(!runner.prepare(make({})));
    CHECK(!runner.prepare(make({condition})));
    CHECK(!runner.prepare(make(QVariantList(33, delay))));
    CHECK(!runner.prepare(make({QVariantMap{{"kind","delay"},{"ms",0}}})));
    auto invalid = launch;
    invalid["command"] = "unsupported";
    CHECK(!runner.prepare(make({invalid})));
    CHECK(runner.prepare(flow) && runner.ready() && !sent && runner.review().size() == 4);
    runner.runOnce();
    runner.runOnce();
    CHECK(!runner.prepare(flow) && sent == 1);
    reply(true);
    app.processEvents();
    CHECK(runner.running() && sent == 1);
    current = "Count: 1";
    runner.refresh();
    app.processEvents(QEventLoop::AllEvents, QDeadlineTimer(20));
    auto until = [&](auto predicate) {
        QDeadlineTimer deadline(1000);
        while (!predicate() && !deadline.hasExpired())
            app.processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 5);
        return predicate();
    };
    CHECK(until([&] { return sent == 2; }));
    reply(true);
    CHECK(until([&] { return !runner.running(); }) && runner.status() == "Completed");
    current = {};
    CHECK(runner.prepare(make({condition,call,delay})));
    runner.runOnce();
    CHECK(until([&] { return !runner.running(); }) && sent == 2);
    auto timeout = wait;
    timeout["ms"] = 2;
    CHECK(runner.prepare(make({timeout,call})));
    runner.runOnce();
    CHECK(until([&] { return !runner.running(); }) && runner.status().contains("failed") && sent == 2);
    CHECK(runner.prepare(make({wait,call})));
    runner.runOnce();
    runner.invalidateProvider("ext.unrelated");
    CHECK(runner.running());
    runner.invalidateProvider("ext.example");
    CHECK(!runner.running() && runner.status().contains("disconnected"));
    for (int i = 0; i < 10000; ++i) {
        CHECK(runner.prepare(flow));
        const auto stale = reply;
        runner.runOnce();
        stale(true);
        runner.runOnce();
        runner.cancel();
        reply(true);
        CHECK(sent == i + 3 && !runner.running() && !runner.ready());
    }
    accept = false;
    CHECK(runner.prepare(flow));
    runner.runOnce();
    CHECK(!runner.running() && runner.status().contains("failed"));
    accept = true;
    CHECK(runner.prepare(flow));
    runner.runOnce();
    reply(false);
    CHECK(!runner.running() && runner.status().contains("failed"));
    CHECK(runner.prepare(make({delay,call})));
    runner.runOnce();
    runner.cancel();
    app.processEvents();
    CHECK(sent == 10004);
    WidgetStore store;
    CHECK(argc == 2);
    const auto example = QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1]));
    CHECK(store.reviewPackage(example).value("id") == "example.counter-sequence");
    QVariantMap button{{"type","button"},{"action","sequence"},{"sequence",flow}};
    QVariantMap menu{{"type","popup"},{"children",QVariantList{button}}};
    const auto url = QUrl::fromLocalFile(dir.filePath("flow.akptwidget"));
    CHECK(store.exportPackage(url, "demo.flow", menu));
    const auto review = store.reviewPackage(url);
    CHECK(review.value("providers").toStringList().contains("ext.example"));
    CHECK(review.value("actions").toStringList().size() == 2);
    CHECK(store.installPackage(url, review.value("token").toString()));
    CHECK(store.load("demo.flow").value("root").toMap() == menu);
    button["sequence"] = make({invalid});
    CHECK(!WidgetStore::validRoot(button));
    return 0;
}
