// SPDX-License-Identifier: MIT
#include "runtime/WidgetStore.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdlib>
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir t;
    qputenv("XDG_CONFIG_HOME", t.path().toUtf8());
    WidgetStore s;
    if (!s.create("test.widget") || !s.addNode("", "grid") || !s.addNode("1", "button") ||
        !s.setNode("1/0", {{"text", "Run"}, {"action", "launch"}, {"target", "test.desktop"}}) || !s.save())
        return 1;
    if (s.addNode("0", "row") || s.setNode("1/0", {{"action", "shell"}}) || s.create("../x") || s.removeNode(""))
        return 2;
    WidgetStore r;
    if (!r.select("test.widget") || r.node("1/0").value("target") != "test.desktop" || r.tree().size() != 4 ||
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
    if (r.setNode("0", {{"columns", 0}}) || r.setNode("1", {{"source", "https://example.invalid/img"}}) ||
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
    return 0;
}
