// The portal for niri: org.freedesktop.impl.portal.desktop.sause. It lives as
// long as the session, so there is no Qt Gui or Quick in it.
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <cstdio>

#include "appinfo.h"
#include "bustypes.h"
#include "filechooser.h"
#include "niricast.h"
#include "printing.h"
#include "request.h"
#include "screencast.h"
#include "screenshot.h"
#include "session.h"

using namespace Qt::StringLiterals;

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral(APP_NAME));
    QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    registerBusTypes();

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (argc > 1 && qstrcmp(argv[1], "--stop-casts") == 0) {  // systemd, after we ended in whatever way
        NiriCast::stopLeftovers(bus);
        return 0;
    }
    Requests requests(bus);
    Sessions sessions(bus);
    QObject desktop;
    new FileChooser(requests, &desktop);
    new ScreenshotPortal(bus, requests, &desktop);
    new Printing(bus, requests, &desktop);
    new ScreenCast(bus, requests, sessions, &desktop);
    // First the objects, then the name: whoever sees the name may call at once.
    if (!requests.registerOnBus() || !sessions.registerOnBus() || !bus.registerObject(u"/org/freedesktop/portal/desktop"_s, &desktop, QDBusConnection::ExportAdaptors) ||
        !bus.registerService(QStringLiteral(BUS_NAME))) {
        fprintf(stderr, "Cannot take the name " BUS_NAME ": %s\n", qPrintable(bus.lastError().message()));
        return 1;
    }
    NiriCast::stopLeftovers(bus);  // only now: before that, they may belong to one that is still running
    bus.connect({}, u"/org/freedesktop/DBus/Local"_s, u"org.freedesktop.DBus.Local"_s, u"Disconnected"_s, &app, SLOT(quit()));
    return app.exec();
}
