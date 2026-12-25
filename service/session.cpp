#include "session.h"

#include <QDBusVariant>
#include <QRegularExpression>
#include <QVariantMap>

using namespace Qt::StringLiterals;

constexpr QLatin1StringView kPath("/org/freedesktop/portal/desktop/session");
constexpr QLatin1StringView kInterface("org.freedesktop.impl.portal.Session");
constexpr uint kVersion = 1;

Session::Session(Sessions* all, const QDBusConnection& bus, const QString& path, const QString& caller)
    : QObject(all), all_(all), bus_(bus), path_(path), watcher_(caller, bus, QDBusServiceWatcher::WatchForUnregistration) {
    connect(&watcher_, &QDBusServiceWatcher::serviceUnregistered, this, &Session::finish);
}

Session::~Session() {
    if (all_) all_->open_.remove(path_);
}

QString Session::program() const {
    static const QRegularExpression name(u"^1_[0-9]+$"_s);
    const QString sender = path_.section(u'/', -2, -2);  // ":1.23" is written as "1_23"
    return name.match(sender).hasMatch() ? u':' + QString(sender).replace(u'_', u'.') : QString();
}

void Session::end() {
    if (all_) bus_.send(QDBusMessage::createSignal(path_, kInterface, u"Closed"_s));
    finish();
}

void Session::finish() {
    if (!all_) return;
    std::exchange(all_, nullptr)->open_.remove(path_);
    emit ended();
    deleteLater();
}

bool Sessions::registerOnBus() { return bus_.registerVirtualObject(kPath, this, QDBusConnection::SubPath); }

Session* Sessions::open(const QDBusObjectPath& handle, const QString& caller) {
    const QString path = handle.path();
    if (!path.startsWith(kPath + u'/') || open_.contains(path)) return nullptr;
    return *open_.insert(path, new Session(this, bus_, path, caller));
}

QString Sessions::introspect(const QString& path) const {
    if (!open_.contains(path)) return {};
    return u"<interface name=\"%1\"><method name=\"Close\"/><signal name=\"Closed\"/>"
           "<property name=\"version\" type=\"u\" access=\"read\"/></interface>"_s.arg(kInterface);
}

bool Sessions::handleMessage(const QDBusMessage& message, const QDBusConnection&) {
    Session* session = open_.value(message.path());
    if (!session) return false;
    const QString interface = message.interface(), member = message.member();
    const QVariantList args = message.arguments();
    if (interface == "org.freedesktop.DBus.Properties"_L1 && args.value(0) == kInterface) {
        if (member == "Get"_L1 && args.value(1) == "version"_L1)
            return bus_.send(message.createReply(QVariant::fromValue(QDBusVariant(kVersion))));
        if (member == "GetAll"_L1) return bus_.send(message.createReply(QVariantMap{{u"version"_s, kVersion}}));
        return false;
    }
    if (member != "Close"_L1 || (!interface.isEmpty() && interface != kInterface)) return false;
    bus_.send(message.createReply());
    session->finish();
    return true;
}
