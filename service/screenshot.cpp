#include "screenshot.h"

#include <QDBusPendingCallWatcher>
#include <QDebug>
#include <limits>

#include "bustypes.h"
#include "request.h"

using namespace Qt::StringLiterals;

uint ScreenshotPortal::Screenshot(const QDBusObjectPath& handle, const QString&, const QString&, const QVariantMap&, const QDBusMessage& call, QVariantMap&) {
    if (Request* request = requests_.open(call, handle)) {
        qWarning("A program asked for a picture of the screen, which this portal does not make");
        request->answer(Request::Failed);
    }
    return 0;
}

uint ScreenshotPortal::PickColor(const QDBusObjectPath& handle, const QString&, const QString&, const QVariantMap&, const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    const QString service = u"org.gnome.Shell.Screenshot"_s;
    const QDBusMessage m = QDBusMessage::createMethodCall(service, u"/org/gnome/Shell/Screenshot"_s, service, u"PickColor"_s);
    // People may take as long as they like. If the request is withdrawn, niri cannot be
    // told: its pointer stays until the next click, and nobody gets that colour.
    auto* watcher = new QDBusPendingCallWatcher(bus_.asyncCall(m, std::numeric_limits<int>::max()), request);
    connect(watcher, &QDBusPendingCallWatcher::finished, request, [request, watcher] {
        const QDBusMessage reply = watcher->reply();
        if (reply.type() == QDBusMessage::ErrorMessage) {
            // Escape comes back as a plain failure of niri; anything else means that it is not there.
            const bool refused = reply.errorName() == "org.freedesktop.DBus.Error.Failed"_L1;
            if (!refused) qWarning().noquote() << "niri picks no colour:" << reply.errorMessage();
            return request->answer(refused ? Request::Cancelled : Request::Failed);
        }
        const auto color = option<Color>(qdbus_cast<QVariantMap>(reply.arguments().value(0)), u"color"_s);
        if (!color) return request->answer(Request::Failed);
        request->answer(Request::Success, {{u"color"_s, QVariant::fromValue(*color)}});
    });
    return 0;
}
