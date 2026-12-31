// SPDX-License-Identifier: MIT
#include <QCoreApplication>
#include <QDBusConnection>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
// AKPT reads the complete snapshot after Changed. Keep the counter in the
// provider so all panels observe the same value, even after a panel restart.
class Provider : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.akpt.Provider1")
    int count = 0;
  signals:
    void Changed();
  public slots:
    QString Snapshot() {
        return QString::fromUtf8(
            QJsonDocument(QJsonObject{{"text", QString("Count: %1").arg(count)}, {"percent", count % 101}})
                .toJson(QJsonDocument::Compact));
    }
    void Invoke(const QString& action, const QString& argument) {
        if (action == "set") {
            bool valid = false;
            const int value = argument.toInt(&valid);
            if (!valid || value < 0 || value > 100)
                return;
            count = value;
        } else if (action == "increment")
            count = (count + 1) % 101;
        else if (action == "reset")
            count = 0;
        else
            return;
        emit Changed();
    }
};
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    Provider p;
    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerObject("/Provider", &p,
                            QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals) ||
        !bus.registerService("org.akpt.Provider.Example"))
        return 1;
    return app.exec();
}
#include "main.moc"
