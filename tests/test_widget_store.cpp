// SPDX-License-Identifier: MIT
#include "runtime/WidgetStore.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <cstdlib>
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir t;
    qputenv("XDG_CONFIG_HOME", t.path().toUtf8());
    WidgetStore s;
    if (!s.create("test.widget") || !s.addNode("", "grid") || !s.addNode("1", "button") ||
        !s.setNode("1", {{"studioName", "Launch grid"}, {"cellWidth", 92}, {"rowSpacing", 8},
                         {"cellHeight", 54}, {"cellBorderWidth", 2}, {"cellRadius", 12}}) ||
        !s.setNode("1/0", {{"text", "Run"}, {"action", "launch"}, {"target", "test.desktop"}}) || !s.save())
        return 1;
    if (s.setNode("1", {{"backgroundImage", "https://example.invalid/wall.png"}}) ||
        s.setNode("1", {{"placement", "invalid"}}) || s.setNode("1", {{"zIndex", -101}}) ||
        s.setNode("1", {{"positionY", 10001}}) || s.setNode("1", {{"menuType", "session"}}))
        return 55;
    if (s.addNode("0", "row") || s.setNode("1/0", {{"action", "shell"}}) || s.create("../x") || s.removeNode(""))
        return 2;
    WidgetStore r;
    if (!r.select("test.widget") || r.node("1").value("studioName") != "Launch grid" ||
        r.node("1").value("cellWidth").toInt() != 92 || r.node("1/0").value("target") != "test.desktop" || r.tree().size() != 4 ||
        !r.removeNode("1/0") || r.tree().size() != 3)
        return 3;
    if (!r.canUndo())
        return 4;
    r.undo();
    if (!r.canRedo() || r.node("1/0").value("text") != "Run")
        return 5;
    r.redo();
    if (!r.moveNode("1", -1) || r.node("0").value("type") != "grid" || r.moveNode("0", -1))
        return 6;
    if (r.setNode("0", {{"cellWidth", -1}}) || r.setNode("0", {{"cellRadius", 65}}) ||
        r.setNode("0", {{"hidden", "yes"}}) || r.setNode("0", {{"columns", 0}}) || r.setNode("1", {{"source", "https://example.invalid/img"}}) ||
        r.setNode("1", {{"width", 1.5}}))
        return 7;
    if (r.node("1").contains("width") || r.canRedo())
        return 8;
    const auto url = QUrl::fromLocalFile(t.filePath("copy.json"));
    if (!r.exportWidget(url) || r.exportWidget(url) || r.importWidget(url, ""))
        return 9;
    if (!r.importWidget(url, "other") || r.canUndo() || !r.save())
        return 10;
    if (!r.select("test.widget") || !s.setNode("0", {{"text", "updated"}}) || !s.save())
        return 11;
    if (r.save() || r.load("test.widget") != s.document())
        return 12;
    if (!r.select("org.akpt.clock") || r.tree().size() != 3 || !r.setNode("", {{"type", "row"}}) || !r.save())
        return 13;
    const auto original = r.load("org.akpt.clock");
    QVariantMap node{{"type", "icon"},
                     {"provider", "item"},
                     {"states", QVariantMap{{"active", QVariantMap{{"scalePercent", 120}}}}}};
    if (!r.publish("custom", node, {}) || s.publish("custom", node, {}) || !r.editRoot(node))
        return 14;
    if (r.setNode("", {{"states", QVariantMap{{"hover", QVariantMap{{"action", "launch"}}}}}}) ||
        r.setNode("", {{"easing", "invalid"}}) ||
        r.setNode("", {{"states", QVariantMap{{"active", QVariantMap{{"opacityPercent", 101}}}}}}))
        return 15;
    // Another Studio publishes first. Losing the race must preserve this draft's undo stack.
    if (!r.create("draft") || !r.addNode("", "icon"))
        return 23;
    const auto beforeConflict = r.document();
    if (!s.publish("org.akpt.clock", node, original) || r.publish("org.akpt.clock", node, original) ||
        r.document() != beforeConflict || !r.canUndo())
        return 16;
    r.undo();
    if (r.tree().size() != 2 || !r.canRedo() || !r.save())
        return 24;
    if (r.previous("org.akpt.clock") != original || !r.previous("../test").isEmpty() ||
        !r.previous("custom").isEmpty() || r.load("org.akpt.clock").value("root").toMap() != node)
        return 17;
    const auto lines = r.factory("org.akpt.clock").value("root").toMap().value("children").toList();
    if (lines.size() != 2 || lines.front().toMap().value("fontSize") != 17 || lines.back().toMap().value("fontSize") != 15 ||
        lines.front().toMap().value("format") != "h:mm:ss AP" || lines.back().toMap().value("format") != "M/d/yy")
        return 18;
    QFile draft(t.filePath("akpt/widgets/sample.json"));
    const QVariantMap meta{{"name", "Sample clock"}};
    const QVariantMap sample{{"id", "sample"}, {"root", node}, {"version", 1}, {"metadata", meta}};
    const auto bytes = QJsonDocument::fromVariant(sample).toJson();
    const auto replace = [&](const QByteArray& data) {
        if (!draft.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        const auto written = draft.write(data);
        draft.close();
        return written == data.size();
    };
    if (!replace(bytes) || !r.ids().contains("sample") || r.runtimeDocument("sample") != sample)
        return 19;
    if (!replace("{") || r.ids().contains("sample") || !r.load("sample").isEmpty() ||
        r.runtimeDocument("sample") != sample || r.publish("sample", node, sample) ||
        r.importWidget(QUrl::fromLocalFile(draft.fileName()), "") || !r.error().contains("byte"))
        return 20;
    if (!replace(bytes) || !r.publish("sample", {{"type", "text"}}, sample) ||
        r.runtimeDocument("sample").value("metadata").toMap() != meta)
        return 21;
    if (!draft.remove() || !r.runtimeDocument("sample").isEmpty() || !QFile::link(url.toLocalFile(), draft.fileName()) ||
        !r.load("sample").isEmpty() || r.ids().contains("sample") || r.publish("sample", node, {}))
        return 22;
    return 0;
}
