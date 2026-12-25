#include "asker.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTimer>

using namespace Qt::StringLiterals;

constexpr int kPatienceMs = 1000;

Asker::Asker(const Programs& programs, const QString& app, qint64 pid, QObject* parent)
    : QObject(parent), programs_(programs), id_(app), pid_(pid), done_(!app.isEmpty() || pid <= 0) {
    if (done_) return;
    auto* socket = new QLocalSocket(this);
    connect(socket, &QLocalSocket::connected, socket, [socket] { socket->write("\"Windows\"\n"); });
    connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
        if (!socket->canReadLine()) return;
        QString id;
        const QJsonDocument reply = QJsonDocument::fromJson(socket->readLine());
        for (const QJsonValue& w : reply[u"Ok"_s][u"Windows"_s].toArray())
            if (w[u"pid"_s].toInteger() == pid_ && id.isEmpty()) id = w[u"app_id"_s].toString();
        finish(id);
    });
    connect(socket, &QLocalSocket::errorOccurred, this, [this] { finish({}); }, Qt::QueuedConnection);
    QTimer::singleShot(kPatienceMs, this, [this] { finish({}); });
    socket->connectToServer(qEnvironmentVariable("NIRI_SOCKET"));
}

void Asker::finish(const QString& id) {
    if (done_) return;
    done_ = true;
    // Without a window at least the name of its file.
    id_ = id.isEmpty() ? QFileInfo(QFileInfo(u"/proc/%1/exe"_s.arg(pid_)).symLinkTarget()).fileName() : id;
    emit found();
}

QString Asker::name() const {
    const QString name = programs_.find(id_).name;
    return name.isEmpty() ? harmless(id_) : name;
}
