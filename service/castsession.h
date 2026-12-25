// One session of a program that wants to see something.
#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include <optional>

#include "bustypes.h"
#include "helper.h"
#include "niricast.h"
#include "request.h"
#include "session.h"

class CastSession : public QObject {
    Q_OBJECT

public:
    CastSession(const QDBusConnection& bus, Session* session);  // lives as long as the session

    bool select(const QVariantMap& options);  // false: cannot be done
    void start(Request* request, const QString& app);

private:
    void restore(const QString& app);
    void ask(const QString& app);
    void openWindow(const QString& app, qint64 pid);
    void capture(const Source& source, bool remember);
    void answer(const NiriCast::Stream& stream, std::optional<quint64> serial);
    void release();  // everything that is running
    void giveUp(Request::Response response);

    QDBusConnection bus_;
    Session* session_;
    QPointer<Request> request_;
    QPointer<Helper> window_;
    QPointer<NiriCast> cast_;
    enum { New, Selected, Starting, Running } state_ = New;

    uint types_ = 0, persist_ = 0;
    NiriCast::Cursor cursor_ = NiriCast::Hidden;
    std::optional<RestoreData> before_;
    Source source_;
    bool remember_ = false;
    QStringList identity_;  // of the monitor, to know it again
};
