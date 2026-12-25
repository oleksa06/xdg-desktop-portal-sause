#include "screencast.h"

#include "castsession.h"
#include "request.h"
#include "session.h"

using namespace Qt::StringLiterals;

CastSession* ScreenCast::find(const QDBusObjectPath& session) const { return casts_.value(sessions_.find(session)); }

uint ScreenCast::CreateSession(const QDBusObjectPath& handle, const QDBusObjectPath& path, const QString&, const QVariantMap&,
                               const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    Session* session = sessions_.open(path, call.service());
    if (!session) {
        request->answer(Request::Failed);
        return 0;
    }
    casts_.insert(session, new CastSession(bus_, session));
    connect(session, &Session::ended, this, [this, session] { casts_.remove(session); });
    request->answer(Request::Success, {{u"session_id"_s, path.path().section(u'/', -1)}});
    return 0;
}

uint ScreenCast::SelectSources(const QDBusObjectPath& handle, const QDBusObjectPath& path, const QString&, const QVariantMap& options,
                               const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    CastSession* cast = find(path);
    const bool ok = cast && cast->select(options);
    request->answer(ok ? Request::Success : Request::Failed);
    if (cast && !ok) sessions_.find(path)->end();  // the interface asks for that
    return 0;
}

uint ScreenCast::Start(const QDBusObjectPath& handle, const QDBusObjectPath& path, const QString& app, const QString&, const QVariantMap&,
                       const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    if (CastSession* cast = find(path)) cast->start(request, app);
    else request->answer(Request::Failed);
    return 0;
}
