// org.freedesktop.impl.portal.ScreenCast: asks what may be seen, lets niri
// capture it and stops when anyone involved is gone. Nothing is ever captured
// that was not chosen in our window, now or, if it was to be remembered, before.
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QHash>

class CastSession;
class Requests;
class Session;
class Sessions;

class ScreenCast : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.ScreenCast")
    Q_PROPERTY(uint AvailableSourceTypes READ sourceTypes CONSTANT)
    Q_PROPERTY(uint AvailableCursorModes READ cursorModes CONSTANT)
    Q_PROPERTY(uint version READ version CONSTANT)

public:
    enum SourceType : uint { Monitor = 1, Window = 2 };
    ScreenCast(const QDBusConnection& bus, Requests& requests, Sessions& sessions, QObject* parent)
        : QDBusAbstractAdaptor(parent), bus_(bus), requests_(requests), sessions_(sessions) {}

    uint sourceTypes() const { return Monitor | Window; }
    uint cursorModes() const { return 1 | 2 | 4; }  // hidden, embedded, metadata: niri knows all three
    uint version() const { return 6; }

public slots:
    // The replies are sent by Request; what is returned here is not used.
    uint CreateSession(const QDBusObjectPath& handle, const QDBusObjectPath& session, const QString& app, const QVariantMap& options,
                       const QDBusMessage& call, QVariantMap& results);
    uint SelectSources(const QDBusObjectPath& handle, const QDBusObjectPath& session, const QString& app, const QVariantMap& options,
                       const QDBusMessage& call, QVariantMap& results);
    uint Start(const QDBusObjectPath& handle, const QDBusObjectPath& session, const QString& app, const QString& window, const QVariantMap& options,
               const QDBusMessage& call, QVariantMap& results);

private:
    CastSession* find(const QDBusObjectPath& session) const;
    QDBusConnection bus_;
    Requests& requests_;
    Sessions& sessions_;
    QHash<Session*, CastSession*> casts_;
};
