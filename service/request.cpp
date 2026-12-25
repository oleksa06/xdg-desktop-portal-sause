#include "request.h"

using namespace Qt::StringLiterals;

constexpr QLatin1StringView kPath("/org/freedesktop/portal/desktop/request");
constexpr QLatin1StringView kInterface("org.freedesktop.impl.portal.Request");

Request::Request(Requests* all, const QDBusConnection& bus, const QDBusMessage& call, const QString& path)
    : QObject(all), all_(all), bus_(bus), call_(call), path_(path), watcher_(call.service(), bus, QDBusServiceWatcher::WatchForUnregistration) {
    connect(&watcher_, &QDBusServiceWatcher::serviceUnregistered, this, &Request::withdraw);
}

Request::~Request() { forget(); }

void Request::forget() {
    if (all_) all_->open_.remove(path_);
    all_ = nullptr;  // the handle may be used again from now on
}

void Request::answer(Response response, const QVariantMap& results) {
    if (answered_) return;
    answered_ = true;
    forget();
    bus_.send(call_.createReply({uint(response), results}));
    deleteLater();
}

void Request::withdraw() {
    if (answered_) return;
    answer(Failed);
    emit withdrawn();
}

bool Requests::registerOnBus() { return bus_.registerVirtualObject(kPath, this, QDBusConnection::SubPath); }

Request* Requests::open(const QDBusMessage& call, const QDBusObjectPath& handle) {
    call.setDelayedReply(true);
    const QString path = handle.path();
    if (!path.startsWith(kPath + u'/') || open_.contains(path)) {
        bus_.send(call.createErrorReply(QDBusError::InvalidArgs, u"The handle cannot be used"_s));
        return nullptr;
    }
    return *open_.insert(path, new Request(this, bus_, call, path));
}

QString Requests::introspect(const QString& path) const {
    if (!open_.contains(path)) return {};
    return u"<interface name=\"%1\"><method name=\"Close\"/></interface>"_s.arg(kInterface);
}

bool Requests::handleMessage(const QDBusMessage& message, const QDBusConnection&) {
    Request* request = open_.value(message.path());
    if (!request || message.member() != "Close"_L1 || (!message.interface().isEmpty() && message.interface() != kInterface)) return false;
    bus_.send(message.createReply());
    request->withdraw();
    return true;
}
