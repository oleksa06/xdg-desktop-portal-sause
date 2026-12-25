// The interfaces of niri for capturing, on the bus of a test. Captures nothing.
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QPoint>
#include <QSet>
#include <QVariantMap>

using FakeWindows = QMap<quint64, QVariantMap>;
struct FakeMode {
    QDBusArgument& write(QDBusArgument& a) const {
        a.beginStructure();
        a << QStringLiteral("1920x1080") << 1920 << 1080 << 60.0 << 1.0 << QList<double>{1.0} << QVariantMap();
        a.endStructure();
        return a;
    }
};
struct FakeMonitor {
    QStringList names;  // connector, maker, model, serial
};
struct FakeLogical {};
Q_DECLARE_METATYPE(FakeMode)
Q_DECLARE_METATYPE(FakeMonitor)
Q_DECLARE_METATYPE(FakeLogical)
inline QDBusArgument& operator<<(QDBusArgument& a, const FakeMode& m) { return m.write(a); }
inline const QDBusArgument& operator>>(const QDBusArgument& a, FakeMode&) { return a; }
inline QDBusArgument& names(QDBusArgument& a, const QStringList& n) {
    a.beginStructure();
    for (int i = 0; i < 4; ++i) a << n.value(i);
    a.endStructure();
    return a;
}
inline QDBusArgument& operator<<(QDBusArgument& a, const FakeMonitor& m) {
    a.beginStructure();
    names(a, m.names) << QList<FakeMode>{{}, {}} << QVariantMap{{QStringLiteral("is-builtin"), false}};
    a.endStructure();
    return a;
}
inline const QDBusArgument& operator>>(const QDBusArgument& a, FakeMonitor&) { return a; }

class FakeMutter : public QDBusVirtualObject {
    Q_OBJECT

public:
    explicit FakeMutter(QDBusConnection bus) : bus_(bus) {
        qDBusRegisterMetaType<FakeWindows>();
        qDBusRegisterMetaType<FakeMode>();
        qDBusRegisterMetaType<QList<FakeMode>>();
        qDBusRegisterMetaType<FakeMonitor>();
        qDBusRegisterMetaType<QList<FakeMonitor>>();
        qDBusRegisterMetaType<QList<double>>();
        bus_.registerVirtualObject(QStringLiteral("/org/gnome"), this, QDBusConnection::SubPath);
        for (const QString& name : services()) bus_.registerService(name);
    }
    ~FakeMutter() override {
        for (const QString& name : services()) bus_.unregisterService(name);
        bus_.unregisterObject(QStringLiteral("/org/gnome"));
    }

    // What niri does by itself: a window was closed, a monitor is gone.
    void closeAll() {
        for (const QString& s : std::exchange(running, {})) closed(s);
    }

    FakeWindows windows;
    QList<FakeMonitor> monitors;
    QSet<QString> running;                // sessions that exist
    QList<QVariantList> recorded;         // method and arguments
    QStringList stopped;
    bool silent = false;                  // no stream ever comes
    bool mute = false;                    // no session either, until answerLate()
    uint node = 70;
    QDBusMessage picking;                 // waits for a colour
    bool picks = false;
    void answerPick(const QDBusMessage& reply) { bus_.send(reply); }

    void answerLate() {
        mute = false;
        create(late_);
    }

    QString introspect(const QString&) const override { return {}; }
    bool handleMessage(const QDBusMessage& m, const QDBusConnection&) override {
        const QString member = m.member();
        const QVariantList args = m.arguments();
        if (member == QLatin1String("GetWindows")) return bus_.send(m.createReply(QVariant::fromValue(windows)));
        if (member == QLatin1String("GetCurrentState")) return bus_.send(m.createReply({7u, QVariant::fromValue(monitors)}));
        if (member == QLatin1String("PickColor")) {
            picking = m;
            return picks = true;
        }
        if (member == QLatin1String("CreateSession")) {
            if (mute) late_ = m;
            else create(m);
            return true;
        }
        if (member == QLatin1String("Get"))
            return bus_.send(m.createReply(QVariant::fromValue(QDBusVariant(QVariantMap{{QStringLiteral("position"), QPoint(1920, 0)}, {QStringLiteral("size"), QPoint(2560, 1440)}}))));
        if (!running.contains(m.path())) return false;  // no such object
        if (member.startsWith(QLatin1String("Record"))) {
            recorded << (QVariantList{member} + args);
            return bus_.send(m.createReply(QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/gnome/Mutter/ScreenCast/Stream/u1")))));
        }
        if (member == QLatin1String("Start")) {
            bus_.send(m.createReply());
            if (silent) return true;
            QDBusMessage added = QDBusMessage::createSignal(QStringLiteral("/org/gnome/Mutter/ScreenCast/Stream/u1"), QStringLiteral("org.gnome.Mutter.ScreenCast.Stream"), QStringLiteral("PipeWireStreamAdded"));
            added << ++node;
            return bus_.send(added);
        }
        if (member != QLatin1String("Stop")) return false;
        running.remove(m.path());
        stopped << m.path();
        closed(m.path());
        return bus_.send(m.createReply());
    }

private:
    static QStringList services() {
        return {QStringLiteral("org.gnome.Mutter.ScreenCast"), QStringLiteral("org.gnome.Shell.Introspect"), QStringLiteral("org.gnome.Mutter.DisplayConfig"),
                QStringLiteral("org.gnome.Shell.Screenshot")};
    }
    void create(const QDBusMessage& m) {
        const QString path = QStringLiteral("/org/gnome/Mutter/ScreenCast/Session/u%1").arg(++sessions_);
        running << path;
        bus_.send(m.createReply(QVariant::fromValue(QDBusObjectPath(path))));
    }
    void closed(const QString& path) { bus_.send(QDBusMessage::createSignal(path, QStringLiteral("org.gnome.Mutter.ScreenCast.Session"), QStringLiteral("Closed"))); }
    QDBusConnection bus_;
    QDBusMessage late_;
    int sessions_ = 0;
};
