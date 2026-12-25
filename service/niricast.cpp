#include "niricast.h"

#include <QDBusArgument>
#include <QDBusError>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

using namespace Qt::StringLiterals;

static const QString kService = u"org.gnome.Mutter.ScreenCast"_s;
static const QString kRoot = u"/org/gnome/Mutter/ScreenCast"_s;
constexpr int kStartMs = 10000;

// ---- What we have begun, on disk: niri does not notice when we are gone.

static QString listFile() { return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/xdg-desktop-portal-sause.json"_s; }
// Another niri counts its sessions from the start again.
static QString thisNiri() { return QFileInfo(qEnvironmentVariable("NIRI_SOCKET")).fileName(); }

static QStringList readList() {
    QFile f(listFile());
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (doc[u"niri"_s].toString() != thisNiri()) return {};
    QStringList out;
    for (const QJsonValue& v : doc[u"sessions"_s].toArray())
        if (const QString path = v.toString(); path.startsWith(kRoot + u"/Session/"_s)) out << path;
    return out;
}

static void writeList(const QStringList& sessions) {
    if (sessions.isEmpty()) return void(QFile::remove(listFile()));
    QSaveFile f(listFile());
    const QByteArray json = QJsonDocument(QJsonObject{{u"niri"_s, thisNiri()}, {u"sessions"_s, QJsonArray::fromStringList(sessions)}}).toJson(QJsonDocument::Compact);
    if (!f.open(QIODevice::WriteOnly) || f.write(json) < 0 || !f.commit()) qWarning() << "Cannot write" << f.fileName() << f.errorString();
}

static void remember(const QString& session) { writeList(readList() << session); }
static void forget(const QString& session) {
    QStringList all = readList();
    if (all.removeAll(session)) writeList(all);
}

static QDBusMessage stopMessage(const QString& session) {
    return QDBusMessage::createMethodCall(kService, session, kService + u".Session"_s, u"Stop"_s);
}

void NiriCast::stopLeftovers(QDBusConnection bus) {
    const QStringList all = readList();
    for (const QString& session : all) {
        const QDBusMessage reply = bus.call(stopMessage(session), QDBus::Block, 3000);
        if (reply.type() != QDBusMessage::ErrorMessage) qWarning("Stopped a capture that was left over");
    }
    if (!all.isEmpty()) writeList({});
}

// ---- One capture

NiriCast::NiriCast(const QDBusConnection& bus, QObject* parent)
    : QObject(parent), bus_(bus), watcher_(kService, bus, QDBusServiceWatcher::WatchForUnregistration) {
    connect(&watcher_, &QDBusServiceWatcher::serviceUnregistered, this, &NiriCast::onClosed);
}

void NiriCast::call(const QString& path, const QString& interface, const QString& method, const QVariantList& args, Then then) {
    QDBusMessage m = QDBusMessage::createMethodCall(kService, path, interface, method);
    m.setArguments(args);
    auto* watcher = new QDBusPendingCallWatcher(bus_.asyncCall(m), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, then = std::move(then)] {
        watcher->deleteLater();
        then(watcher->reply());
    });
}

static QString pathIn(const QDBusMessage& reply) {
    return reply.type() == QDBusMessage::ReplyMessage ? reply.arguments().value(0).value<QDBusObjectPath>().path() : QString();
}

void NiriCast::start(const Source& source, Cursor cursor) {
    QTimer::singleShot(kStartMs, this, [this] {
        if (!found_.node) fail(u"niri takes too long"_s);
    });
    call(kRoot, kService, u"CreateSession"_s, {QVariantMap()}, [this, source, cursor](const QDBusMessage& reply) {
        waiting_ = false;
        session_ = pathIn(reply);
        if (!session_.isEmpty()) remember(session_);  // before anything can be captured
        if (done_) return finish();
        if (session_.isEmpty()) return fail(reply.errorMessage());
        const QString interface = kService + u".Session"_s;
        bus_.connect(kService, session_, interface, u"Closed"_s, this, SLOT(onClosed()));

        const QVariantMap how{{u"cursor-mode"_s, uint(cursor)}};
        QVariantMap window = how;
        window.insert(u"window-id"_s, source.window);
        call(session_, interface, source.isWindow() ? u"RecordWindow"_s : u"RecordMonitor"_s,
             source.isWindow() ? QVariantList{window} : QVariantList{source.monitor, how}, [this, interface, source](const QDBusMessage& recorded) {
            if (done_) return;
            stream_ = pathIn(recorded);
            if (stream_.isEmpty()) return fail(recorded.errorMessage());
            bus_.connect(kService, stream_, kService + u".Stream"_s, u"PipeWireStreamAdded"_s, this, SLOT(onStream(uint)));
            const auto begin = [this, interface] {
                call(session_, interface, u"Start"_s, {}, [this](const QDBusMessage& r) {
                    if (!done_ && r.type() == QDBusMessage::ErrorMessage) fail(r.errorMessage());
                });
            };
            if (source.isWindow()) return begin();  // niri knows no place for windows
            call(stream_, u"org.freedesktop.DBus.Properties"_s, u"Get"_s, {QString(kService + u".Stream"_s), u"Parameters"_s}, [this, begin](const QDBusMessage& r) {
                if (done_) return;
                const QVariant value = r.arguments().value(0).value<QDBusVariant>().variant();
                const QVariantMap all = value.metaType() == QMetaType::fromType<QDBusArgument>() ? qdbus_cast<QVariantMap>(value) : value.toMap();
                const auto pair = [&all](const QString& key) -> std::optional<QPoint> {
                    const QVariant v = all.value(key);
                    if (v.metaType() != QMetaType::fromType<QDBusArgument>()) return {};
                    const auto arg = v.value<QDBusArgument>();
                    return arg.currentSignature() == "(ii)"_L1 ? std::optional(qdbus_cast<QPoint>(arg)) : std::nullopt;
                };
                found_.position = pair(u"position"_s);
                if (const auto size = pair(u"size"_s)) found_.size = QSize(size->x(), size->y());
                begin();
            });
        });
    });
}

void NiriCast::onStream(uint node) {
    if (done_ || found_.node || !node) return;
    found_.node = node;
    emit started(found_);
}

void NiriCast::onClosed() {
    forget(session_);
    session_.clear();
    if (std::exchange(done_, true)) return;
    emit ended();
    finish();
}

void NiriCast::fail(const QString& why) {
    if (std::exchange(done_, true)) return;
    qWarning().noquote() << "niri does not capture:" << why;
    emit ended();
    finish();
}

void NiriCast::stop() {
    if (std::exchange(done_, true)) return;
    finish();
}

void NiriCast::finish() {
    if (waiting_) return;  // the session comes yet, and is stopped then
    if (session_.isEmpty()) return deleteLater();
    call(session_, kService + u".Session"_s, u"Stop"_s, {}, [this, session = session_](const QDBusMessage&) {
        forget(session);  // an error says that it is gone already
        deleteLater();
    });
}

// ---- Finding things again

template <class F>
static void ask(const QDBusConnection& bus, QObject* context, const QString& service, const QString& path, const QString& method, F then) {
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(QDBusMessage::createMethodCall(service, path, service, method)), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [watcher, then] {
        watcher->deleteLater();
        then(watcher->reply());
    });
}

// The answer, if it is what the interface says. QDBusArgument must not be read as anything else.
static std::optional<QDBusArgument> argument(const QDBusMessage& reply, int index, QLatin1StringView signature) {
    const QVariant v = reply.arguments().value(index);
    if (reply.type() != QDBusMessage::ReplyMessage || v.metaType() != QMetaType::fromType<QDBusArgument>()) return {};
    const auto arg = v.value<QDBusArgument>();
    return arg.currentSignature() == signature ? std::optional(arg) : std::nullopt;
}

void niri::findWindow(const QDBusConnection& bus, QObject* context, const QString& app, const QString& title, std::function<void(quint64)> then) {
    ask(bus, context, u"org.gnome.Shell.Introspect"_s, u"/org/gnome/Shell/Introspect"_s, u"GetWindows"_s, [app, title, then](const QDBusMessage& reply) {
        quint64 found = 0;
        int count = 0;
        if (const auto arg = argument(reply, 0, "a{ta{sv}}"_L1); arg && !app.isEmpty() && !title.isEmpty()) {
            arg->beginMap();
            while (!arg->atEnd()) {
                quint64 id = 0;
                QVariantMap window;
                arg->beginMapEntry();
                *arg >> id >> window;
                arg->endMapEntry();
                if (window[u"app-id"_s].toString() != app + u".desktop"_s || window[u"title"_s].toString() != title) continue;
                found = id;
                ++count;
            }
            arg->endMap();
        }
        then(count == 1 ? found : 0);
    });
}

void niri::findMonitor(const QDBusConnection& bus, QObject* context, const QString& connector, std::function<void(const QStringList&)> then) {
    ask(bus, context, u"org.gnome.Mutter.DisplayConfig"_s, u"/org/gnome/Mutter/DisplayConfig"_s, u"GetCurrentState"_s, [connector, then](const QDBusMessage& reply) {
        QStringList found;
        if (const auto arg = argument(reply, 1, "a((ssss)a(siiddada{sv})a{sv})"_L1)) {
            arg->beginArray();
            while (!arg->atEnd()) {
                QString name, maker, model, serial;
                arg->beginStructure();
                arg->beginStructure();
                *arg >> name >> maker >> model >> serial;
                arg->endStructure();
                arg->endStructure();  // the modes are skipped
                if (name == connector) found = {maker, model, serial};
            }
            arg->endArray();
        }
        then(found);
    });
}
