// org.freedesktop.impl.portal.FileChooser: hands every request to a Filer of
// its own, so several can be open at once.
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QJsonObject>
#include <functional>

#include "filer.h"

class Request;
class Requests;

class FileChooser : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.FileChooser")

public:
    FileChooser(Requests& requests, QObject* parent) : QDBusAbstractAdaptor(parent), requests_(requests) {}

public slots:
    // The replies are sent later, by Request; what is returned here is not used.
    uint OpenFile(const QDBusObjectPath& handle, const QString& app, const QString& window, const QString& title,
                  const QVariantMap& options, const QDBusMessage& call, QVariantMap& results);
    uint SaveFile(const QDBusObjectPath& handle, const QString& app, const QString& window, const QString& title,
                  const QVariantMap& options, const QDBusMessage& call, QVariantMap& results);
    uint SaveFiles(const QDBusObjectPath& handle, const QString& app, const QString& window, const QString& title,
                   const QVariantMap& options, const QDBusMessage& call, QVariantMap& results);

private:
    using Done = std::function<void(Request* request, const Filer::Answer& answer)>;
    void ask(Request* request, const QJsonObject& json, Done chosen);
    Requests& requests_;
};
