// The portal for niri: org.freedesktop.impl.portal.desktop.sause. It lives as
// long as the session, so there is no Qt Gui or Quick in it.
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <cstdio>

#include "appinfo.h"
#include "bustypes.h"
#include "filechooser.h"
#include "request.h"

using namespace Qt::StringLiterals;

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral(APP_NAME));
    QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    registerBusTypes();

    QDBusConnection bus = QDBusConnection::sessionBus();
    Requests requests(bus);
    QObject desktop;
    new FileChooser(requests, &desktop);
    // First the objects, then the name: whoever sees the name may call at once.
    if (!requests.registerOnBus() || !bus.registerObject(u"/org/freedesktop/portal/desktop"_s, &desktop, QDBusConnection::ExportAdaptors) ||
        !bus.registerService(QStringLiteral(BUS_NAME))) {
        fprintf(stderr, "Cannot take the name " BUS_NAME ": %s\n", qPrintable(bus.lastError().message()));
        return 1;
    }
    bus.connect({}, u"/org/freedesktop/DBus/Local"_s, u"org.freedesktop.DBus.Local"_s, u"Disconnected"_s, &app, SLOT(quit()));
    return app.exec();
}
