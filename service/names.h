// File names are bytes, not text: nothing here goes through QString.
#pragma once

#include <QByteArray>
#include <QByteArrayList>

namespace names {

QByteArray fromBus(QByteArray bytes);          // without the zero at the end
QByteArray encoded(const QByteArray& path);    // like in a URI, "/" stays
QByteArray toUri(const QByteArray& path);
QByteArray fromUri(const QByteArray& uri);     // empty: not a local file

bool isPlain(const QByteArray& name);          // a name, not a way to somewhere else
QByteArray numbered(const QByteArray& name, int n);  // "photo.png" -> "photo (1).png"

// Where each of `wanted` can be written in `folder` without touching what is
// there. Looks at the disk, so never on the main thread. Empty: no way found.
QByteArrayList freePaths(const QByteArray& folder, const QByteArrayList& wanted);

}  // namespace names
