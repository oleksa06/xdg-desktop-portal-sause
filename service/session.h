// Something that goes on after the answer: org.freedesktop.impl.portal.Session.
// Either side can end it, and it ends when the portal goes away.
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusServiceWatcher>
#include <QDBusVirtualObject>
#include <QHash>
#include <QObject>

class Sessions;

class Session : public QObject {
    Q_OBJECT

public:
    ~Session() override;
    QString program() const;  // unique name of the one behind the portal, as its handle says; or empty
    void end();  // from our side: tells the portal. Deletes this later

signals:
    void ended();  // once, whoever ended it

private:
    friend class Sessions;
    Session(Sessions* all, const QDBusConnection& bus, const QString& path, const QString& caller);
    void finish();
    Sessions* all_;
    QDBusConnection bus_;
    QString path_;
    QDBusServiceWatcher watcher_;
};

// All of them, as one object on the bus; see Requests for the reason.
class Sessions : public QDBusVirtualObject {
    Q_OBJECT

public:
    explicit Sessions(const QDBusConnection& bus, QObject* parent = nullptr) : QDBusVirtualObject(parent), bus_(bus) {}
    bool registerOnBus();

    Session* open(const QDBusObjectPath& handle, const QString& caller);  // null: the handle cannot be used
    Session* find(const QDBusObjectPath& handle) const { return open_.value(handle.path()); }

    QString introspect(const QString& path) const override;
    bool handleMessage(const QDBusMessage& message, const QDBusConnection& connection) override;

private:
    friend class Session;
    QDBusConnection bus_;
    QHash<QString, Session*> open_;
};
