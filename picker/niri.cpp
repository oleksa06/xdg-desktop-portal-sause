#include "niri.h"

#include <QJsonDocument>

using namespace Qt::StringLiterals;

static QString address() { return qEnvironmentVariable("NIRI_SOCKET"); }

void Niri::start() {
    connect(&events_, &QLocalSocket::connected, this, [this] {
        events_.write("\"EventStream\"\n");
        askOutputs();
    });
    connect(&events_, &QLocalSocket::readyRead, this, [this] {
        while (events_.canReadLine()) {
            const QJsonObject line = QJsonDocument::fromJson(events_.readLine()).object();
            if (line.isEmpty() || line.contains(u"Ok"_s)) continue;
            const QString name = line.begin().key();
            if (name == "Err"_L1) return emit lost();
            emit event(name, line.begin().value().toObject());
            // There is no event for monitors, but their workspaces move when one comes or goes.
            if (name == "WorkspacesChanged"_L1) askOutputs();
        }
    });
    connect(&events_, &QLocalSocket::disconnected, this, &Niri::lost);
    connect(&events_, &QLocalSocket::errorOccurred, this, [this] {
        if (events_.state() != QLocalSocket::ConnectedState) emit lost();
    }, Qt::QueuedConnection);
    events_.connectToServer(address());
}

void Niri::askOutputs() {
    auto* socket = new QLocalSocket(this);
    connect(socket, &QLocalSocket::connected, socket, [socket] { socket->write("\"Outputs\"\n"); });
    connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
        if (!socket->canReadLine()) return;
        const QJsonObject line = QJsonDocument::fromJson(socket->readLine()).object();
        if (const QJsonValue all = line[u"Ok"_s][u"Outputs"_s]; all.isObject()) emit outputs(all.toObject());
        socket->deleteLater();
    });
    connect(socket, &QLocalSocket::errorOccurred, socket, &QObject::deleteLater);
    socket->connectToServer(address());
}
