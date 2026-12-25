// The process behind a request of the portal, for programs the portal has no name for.
#pragma once

#include <QDBusConnection>
#include <functional>

class QObject;

namespace program {
// `path` is the handle of a request or a session: the bus name of the program is written in
// it, ":1.23" as "1_23". Answers 0 if there is none.
void findProcess(const QDBusConnection& bus, QObject* context, const QString& path, std::function<void(qint64 pid)> then);
}  // namespace program
