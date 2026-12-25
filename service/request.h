// One question of a program, from the call until its answer. While it is open,
// it can be withdrawn through org.freedesktop.impl.portal.Request at its handle.
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusServiceWatcher>
#include <QDBusVirtualObject>
#include <QHash>
#include <QObject>
#include <QVariantMap>

class Requests;

class Request : public QObject {
    Q_OBJECT

public:
    enum Response : uint { Success = 0, Cancelled = 1, Failed = 2 };
    ~Request() override;

    void answer(Response response, const QVariantMap& results = {});  // only the first one counts; deletes this later
    void withdraw();

signals:
    void withdrawn();  // by the portal, or because it went away; already answered

private:
    friend class Requests;
    Request(Requests* all, const QDBusConnection& bus, const QDBusMessage& call, const QString& path);
    void forget();
    Requests* all_;
    QDBusConnection bus_;
    QDBusMessage call_;
    QString path_;
    QDBusServiceWatcher watcher_;
    bool answered_ = false;
};

// All open requests, and everything below their common path on the bus. An
// object of its own for each would not do: QtDBus looks for the object as soon
// as a message comes in, and a quick Close() would be there before it.
class Requests : public QDBusVirtualObject {
    Q_OBJECT

public:
    explicit Requests(const QDBusConnection& bus, QObject* parent = nullptr) : QDBusVirtualObject(parent), bus_(bus) {}
    bool registerOnBus();

    // Takes over answering the call. Null, with an error sent, if the handle cannot be used.
    Request* open(const QDBusMessage& call, const QDBusObjectPath& handle);

    QString introspect(const QString& path) const override;
    bool handleMessage(const QDBusMessage& message, const QDBusConnection& connection) override;

private:
    friend class Request;
    QDBusConnection bus_;
    QHash<QString, Request*> open_;
};
