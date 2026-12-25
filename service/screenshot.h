// org.freedesktop.impl.portal.Screenshot: only the picking of a colour, which niri
// does itself. For pictures see CLAUDE.md; asking for one is answered with a failure.
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>

class Requests;

class ScreenshotPortal : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Screenshot")
    Q_PROPERTY(uint version READ version CONSTANT)

public:
    ScreenshotPortal(const QDBusConnection& bus, Requests& requests, QObject* parent) : QDBusAbstractAdaptor(parent), bus_(bus), requests_(requests) {}
    uint version() const { return 2; }

public slots:
    // The replies are sent by Request; what is returned here is not used.
    uint Screenshot(const QDBusObjectPath& handle, const QString& app, const QString& window, const QVariantMap& options, const QDBusMessage& call, QVariantMap& results);
    uint PickColor(const QDBusObjectPath& handle, const QString& app, const QString& window, const QVariantMap& options, const QDBusMessage& call, QVariantMap& results);

private:
    QDBusConnection bus_;
    Requests& requests_;
};
