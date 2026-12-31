// SPDX-License-Identifier: MIT
#pragma once
#include "core/PanelState.hpp"
#include "runtime/FileWatch.hpp"
#include <QVariantMap>

// Each writer can only replace the exact revision it successfully read.
class LayoutFile : public QObject {
    Q_OBJECT
public:
    explicit LayoutFile(QString path);
    bool read(akpt::PanelState& state);
    bool write(const akpt::Layout& layout);
    bool updatePins(const QString& id, const QStringList& before, const QStringList& after);
    void resetRevision() { revision_.clear(); }
    QString error() const { return error_; }
    static bool validOptions(const std::string& type, const QVariantMap& options);
    static bool setArtwork(akpt::PanelStyle& style, const QVariant& value);
    static QVariantMap panelMap(const akpt::Panel& panel);
signals:
    void modified();

private:
    QString path_;
    QString error_;
    QByteArray revision_;
    FileWatch watcher_;
    void watch();
    bool fail(const QString& message) {
        error_ = message;
        return false;
    }
};
