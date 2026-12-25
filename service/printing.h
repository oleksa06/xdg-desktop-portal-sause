// org.freedesktop.impl.portal.Print. There is no printer yet: everything becomes a file.
//   PreparePrint: our window, then Filer for the place; the program gets the settings and a token
//   Print: with the token the document goes to that place, without one only Filer asks
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusUnixFileDescriptor>
#include <QHash>
#include <QJsonObject>
#include <QVariantMap>
#include <functional>

class Request;
class Requests;

class Printing : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Print")

public:
    Printing(const QDBusConnection& bus, Requests& requests, QObject* parent) : QDBusAbstractAdaptor(parent), bus_(bus), requests_(requests) {}

public slots:
    // The replies are sent by Request; what is returned here is not used.
    uint PreparePrint(const QDBusObjectPath& handle, const QString& app, const QString& window, const QString& title, const QVariantMap& settings,
                      const QVariantMap& pageSetup, const QVariantMap& options, const QDBusMessage& call, QVariantMap& results);
    uint Print(const QDBusObjectPath& handle, const QString& app, const QString& window, const QString& title, const QDBusUnixFileDescriptor& fd,
               const QVariantMap& options, const QDBusMessage& call, QVariantMap& results);

private:
    struct Place {
        QString app;
        QByteArray path;
    };
    void openWindow(Request* request, const QString& app, const QJsonObject& question);
    // Asks Filer; `refused` is what happens after Cancel.
    void choosePlace(Request* request, const QString& name, const QString& format, std::function<void(const QByteArray& path)> chosen, std::function<void()> refused);
    void write(Request* request, const QDBusUnixFileDescriptor& fd, const QByteArray& path);
    QDBusConnection bus_;
    Requests& requests_;
    QHash<uint, Place> places_;  // by token
};
