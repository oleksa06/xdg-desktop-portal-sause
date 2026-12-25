// A socket that answers like niri, with windows and monitors made up by the test.
#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTemporaryDir>

class FakeNiri : public QObject {
public:
    FakeNiri() {
        connect(&server_, &QLocalServer::newConnection, this, [this] {
            QLocalSocket* s = server_.nextPendingConnection();
            connect(s, &QLocalSocket::readyRead, this, [this, s] {
                while (s->canReadLine()) {
                    const QByteArray line = s->readLine().trimmed();
                    if (line == "\"Outputs\"") send(s, {{QStringLiteral("Ok"), QJsonObject{{QStringLiteral("Outputs"), outputs}}}});
                    if (line == "\"Windows\"") send(s, {{QStringLiteral("Ok"), QJsonObject{{QStringLiteral("Windows"), windows}}}});
                    if (line != "\"EventStream\"") continue;
                    streams_ << s;
                    send(s, {{QStringLiteral("Ok"), QStringLiteral("Handled")}});
                    send(s, {{QStringLiteral("WorkspacesChanged"), QJsonObject{{QStringLiteral("workspaces"), QJsonArray()}}}});
                    send(s, {{QStringLiteral("WindowsChanged"), QJsonObject{{QStringLiteral("windows"), windows}}}});
                }
            });
        });
        server_.listen(dir_.filePath(QStringLiteral("niri.sock")));
        qputenv("NIRI_SOCKET", server_.fullServerName().toUtf8());
    }
    static QJsonObject window(int id, const QString& app, const QString& title, int used = 0, qint64 pid = 1) {
        return {{QStringLiteral("pid"), pid}, {QStringLiteral("id"), id}, {QStringLiteral("app_id"), app}, {QStringLiteral("title"), title},
                {QStringLiteral("focus_timestamp"), QJsonObject{{QStringLiteral("secs"), used}, {QStringLiteral("nanos"), 0}}}};
    }
    static QJsonObject output(const QString& name, const QString& model, int x, int y, int w, int h, int hz) {
        const QJsonObject mode{{QStringLiteral("width"), w}, {QStringLiteral("height"), h}, {QStringLiteral("refresh_rate"), hz * 1000}};
        return {{QStringLiteral("name"), name}, {QStringLiteral("model"), model}, {QStringLiteral("modes"), QJsonArray{mode}}, {QStringLiteral("current_mode"), 0},
                {QStringLiteral("logical"), QJsonObject{{QStringLiteral("x"), x}, {QStringLiteral("y"), y}, {QStringLiteral("width"), w}, {QStringLiteral("height"), h}, {QStringLiteral("scale"), 1}}}};
    }
    void open(const QJsonObject& window) { event("WindowOpenedOrChanged", {{QStringLiteral("window"), window}}); }
    void close(int id) { event("WindowClosed", {{QStringLiteral("id"), id}}); }
    void moveMonitors(const QJsonObject& now) {
        outputs = now;
        event("WorkspacesChanged", {{QStringLiteral("workspaces"), QJsonArray()}});
    }
    void event(const char* name, const QJsonObject& body) {
        for (QLocalSocket* s : streams_) send(s, {{QLatin1String(name), body}});
    }
    void die() {
        for (QLocalSocket* s : std::exchange(streams_, {})) s->disconnectFromServer();
        server_.close();
    }

    QJsonArray windows;
    QJsonObject outputs;

private:
    static void send(QLocalSocket* s, const QJsonObject& o) { s->write(QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n'); }
    QTemporaryDir dir_;
    QLocalServer server_;
    QList<QLocalSocket*> streams_;
};
