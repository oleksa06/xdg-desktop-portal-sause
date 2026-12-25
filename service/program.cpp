#include "program.h"

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

void program::findProcess(const QDBusConnection& bus, QObject* context, const QString& path, std::function<void(qint64)> then) {
    static const QRegularExpression name(u"^1_[0-9]+$"_s);
    const QString sender = path.section(u'/', -2, -2);
    QDBusMessage m = QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s, u"org.freedesktop.DBus"_s, u"GetConnectionUnixProcessID"_s);
    m << (name.match(sender).hasMatch() ? u':' + QString(sender).replace(u'_', u'.') : u":0.0"_s);  // nobody has that one
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(m), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [watcher, then = std::move(then)] {
        watcher->deleteLater();
        const QDBusMessage r = watcher->reply();
        then(r.type() == QDBusMessage::ReplyMessage ? r.arguments().value(0).toUInt() : 0);
    });
}
