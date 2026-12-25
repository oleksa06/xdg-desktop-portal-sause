// Puts what a program printed where the person wanted it.
#pragma once

#include <QByteArray>
#include <QDBusUnixFileDescriptor>
#include <atomic>
#include <functional>
#include <memory>

namespace writer {
// Copies on a thread nobody waits for, under another name first: what was there stays whole
// until the new file is. Setting `stop` leaves everything as it was. `then` is called on the
// main thread with an errno, 0 if all went well.
void save(const QDBusUnixFileDescriptor& from, const QByteArray& path, std::shared_ptr<std::atomic_bool> stop, std::function<void(int error)> then);
// "pdf", "ps" or empty, from how it begins. For files that can be read twice.
QByteArray kindOf(const QDBusUnixFileDescriptor& file);
}  // namespace writer
