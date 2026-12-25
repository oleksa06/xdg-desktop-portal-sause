#include "castsession.h"

#include <QCoreApplication>
#include <QDBusPendingCallWatcher>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

#include "appinfo.h"
#include "screencast.h"

using namespace Qt::StringLiterals;

constexpr uint kFormat = 1;  // of what is remembered
constexpr uint kPersistMost = 2;

CastSession::CastSession(const QDBusConnection& bus, Session* session) : QObject(session), bus_(bus), session_(session) {
    connect(session, &Session::ended, this, [this] {
        if (request_) request_->answer(Request::Failed);
        release();
    });
}

void CastSession::release() {
    if (window_) window_->stop();
    if (cast_) {
        disconnect(cast_, nullptr, this, nullptr);
        cast_->setParent(qApp);  // it may still have to tell niri
        cast_->stop();
    }
    window_ = nullptr;
    cast_ = nullptr;
}

void CastSession::giveUp(Request::Response response) {
    release();
    state_ = Selected;
    if (request_) request_->answer(response);
}

bool CastSession::select(const QVariantMap& options) {
    if (state_ == Starting || state_ == Running) return false;
    types_ = option<uint>(options, u"types"_s).value_or(ScreenCast::Monitor) & (ScreenCast::Monitor | ScreenCast::Window);
    if (!types_) return false;
    switch (option<uint>(options, u"cursor_mode"_s).value_or(1)) {
        case 1: cursor_ = NiriCast::Hidden; break;
        case 2: cursor_ = NiriCast::Embedded; break;
        case 4: cursor_ = NiriCast::Metadata; break;
        default: return false;
    }
    persist_ = std::min(option<uint>(options, u"persist_mode"_s).value_or(0), kPersistMost);
    before_ = option<RestoreData>(options, u"restore_data"_s);
    state_ = Selected;
    return true;
}

void CastSession::start(Request* request, const QString& app) {
    if (state_ != Selected) return request->answer(Request::Failed);
    state_ = Starting;
    request_ = request;
    connect(request, &Request::withdrawn, this, [this] { giveUp(Request::Failed); });
    restore(app);
}

void CastSession::restore(const QString& app) {
    const auto still = [this, request = request_] { return state_ == Starting && request && request == request_; };
    QVariantMap data;
    if (persist_ && before_ && before_->vendor == "sause"_L1 && before_->version == kFormat) {
        const QVariant v = before_->data.variant();
        if (v.metaType() == QMetaType::fromType<QVariantMap>()) data = v.toMap();
        else if (v.metaType() == QMetaType::fromType<QDBusArgument>() && v.value<QDBusArgument>().currentSignature() == "a{sv}"_L1) data = qdbus_cast<QVariantMap>(v);
    }
    if (const QString monitor = option<QString>(data, u"monitor"_s).value_or(QString()); !monitor.isEmpty() && types_ & ScreenCast::Monitor) {
        niri::findMonitor(bus_, this, monitor, [this, app, monitor, data, still](const QStringList& identity) {
            if (!still()) return;
            // Another monitor at the same connector is not what was agreed to.
            if (identity.isEmpty() || identity != option<QStringList>(data, u"identity"_s)) return ask(app);
            Source source;
            source.monitor = monitor;
            capture(source, true);
        });
    } else if (const QString title = option<QString>(data, u"title"_s).value_or(QString()); !title.isEmpty() && types_ & ScreenCast::Window) {
        const QString program = option<QString>(data, u"app"_s).value_or(QString());
        niri::findWindow(bus_, this, program, title, [this, app, program, title, still](quint64 id) {
            if (!still()) return;
            if (!id) return ask(app);
            capture({id, program, title, {}}, true);
        });
    } else ask(app);
}

static QString picker() {
    if (const QString other = qEnvironmentVariable("SAUSE_PORTAL_PICKER"); !other.isEmpty()) return other;  // of the tests
    return QStringLiteral(PICKER_PATH);
}

void CastSession::ask(const QString& app) {
    const QString program = app.isEmpty() ? session_->program() : QString();
    if (program.isEmpty()) return openWindow(app, 0);
    QDBusMessage m = QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s, u"org.freedesktop.DBus"_s, u"GetConnectionUnixProcessID"_s);
    m << program;
    auto* watcher = new QDBusPendingCallWatcher(bus_.asyncCall(m), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, request = request_] {
        watcher->deleteLater();
        const QDBusMessage r = watcher->reply();
        if (state_ != Starting || !request || request != request_) return;
        openWindow({}, r.type() == QDBusMessage::ReplyMessage ? r.arguments().value(0).toUInt() : 0);
    });
}

void CastSession::openWindow(const QString& app, qint64 pid) {
    const QJsonObject json{{u"app"_s, app}, {u"pid"_s, pid}, {u"windows"_s, bool(types_ & ScreenCast::Window)}, {u"monitors"_s, bool(types_ & ScreenCast::Monitor)}, {u"remember"_s, persist_ > 0}};
    // It belongs to us and goes when we go: nobody would hear its answer.
    window_ = new Helper(this);
    connect(window_, &Helper::finished, this, [this](const Helper::Result& result) {
        window_ = nullptr;
        if (result.code != 0) return giveUp(result.code == 1 ? Request::Cancelled : Request::Failed);
        const QJsonDocument doc = QJsonDocument::fromJson(result.out);
        const QJsonValue chosen = doc[u"source"_s];
        Source source;
        source.window = quint64(chosen[u"window"_s].toInteger());
        source.app = chosen[u"app"_s].toString();
        source.title = chosen[u"title"_s].toString();
        source.monitor = chosen[u"monitor"_s].toString();
        const bool asked = source.isWindow() ? source.window && types_ & ScreenCast::Window : bool(types_ & ScreenCast::Monitor);
        if (!asked) {
            qWarning("The window gave no usable answer");
            return giveUp(Request::Failed);
        }
        capture(source, persist_ && doc[u"remember"_s].toBool());
    });
    window_->start(picker(), {}, QJsonDocument(json).toJson(QJsonDocument::Compact));
}

void CastSession::capture(const Source& source, bool remember) {
    source_ = source;
    remember_ = remember;
    identity_.clear();
    cast_ = new NiriCast(bus_, this);
    connect(cast_, &NiriCast::ended, this, [this] {
        cast_ = nullptr;
        if (state_ == Starting) return giveUp(Request::Failed);
        session_->end();
    });
    connect(cast_, &NiriCast::started, this, [this](const NiriCast::Stream& stream) {
        // The number of a node is given out again; its serial never is.
        auto* dump = new Helper(this);
        connect(dump, &Helper::finished, this, [this, stream](const Helper::Result& result) {
            std::optional<quint64> serial;
            for (const QJsonValue& v : QJsonDocument::fromJson(result.out).array())
                if (v[u"id"_s].toInteger() == stream.node)
                    if (const qint64 n = v[u"info"_s][u"props"_s][u"object.serial"_s].toInteger(-1); n >= 0) serial = quint64(n);
            if (state_ == Starting && cast_) answer(stream, serial);
        });
        dump->start(u"pw-dump"_s, {u"--no-colors"_s, QString::number(stream.node)}, {});
    });
    if (source.isWindow() || !remember) return cast_->start(source, cursor_);
    niri::findMonitor(bus_, cast_, source.monitor, [this](const QStringList& identity) {
        identity_ = identity;
        cast_->start(source_, cursor_);
    });
}

void CastSession::answer(const NiriCast::Stream& stream, std::optional<quint64> serial) {
    QVariantMap about{{u"source_type"_s, uint(source_.isWindow() ? ScreenCast::Window : ScreenCast::Monitor)}};
    if (stream.position) about[u"position"_s] = *stream.position;
    if (stream.size) about[u"size"_s] = *stream.size;
    if (serial) about[u"pipewire-serial"_s] = *serial;
    QVariantMap results{{u"streams"_s, QVariant::fromValue(QList<PortalStream>{{stream.node, about}})}};

    QVariantMap keep;
    if (remember_ && !source_.isWindow() && !identity_.isEmpty()) keep = {{u"monitor"_s, source_.monitor}, {u"identity"_s, identity_}};
    if (remember_ && source_.isWindow() && !source_.app.isEmpty() && !source_.title.isEmpty()) keep = {{u"app"_s, source_.app}, {u"title"_s, source_.title}};
    results[u"persist_mode"_s] = keep.isEmpty() ? 0u : persist_;
    if (!keep.isEmpty()) results[u"restore_data"_s] = QVariant::fromValue(RestoreData{u"sause"_s, kFormat, QDBusVariant(keep)});
    state_ = Running;
    request_->answer(Request::Success, results);
}
