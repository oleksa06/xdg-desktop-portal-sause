// What niri tells over its socket: windows as they come, change and go, and the monitors.
#pragma once

#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>

class Niri : public QObject {
    Q_OBJECT

public:
    explicit Niri(QObject* parent = nullptr) : QObject(parent) {}
    void start();

signals:
    void event(const QString& name, const QJsonObject& body);
    void outputs(const QJsonObject& all);
    void lost();  // it does not answer, or not any more

private:
    void askOutputs();
    QLocalSocket events_;
};
