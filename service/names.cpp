#include "names.h"

#include <limits.h>
#include <sys/stat.h>

#include <QSet>
#include <algorithm>
#include <cerrno>

namespace names {

constexpr int kTries = 10000;

QByteArray fromBus(QByteArray bytes) {
    if (const qsizetype zero = bytes.indexOf('\0'); zero >= 0) bytes.truncate(zero);
    return bytes;
}

QByteArray encoded(const QByteArray& path) { return path.toPercentEncoding("/"); }
QByteArray toUri(const QByteArray& path) { return "file://" + encoded(path); }

QByteArray fromUri(const QByteArray& uri) {
    if (!uri.startsWith("file:///")) return {};
    const QByteArray path = QByteArray::fromPercentEncoding(uri.sliced(7));
    return path.contains('\0') ? QByteArray() : path;
}

bool isPlain(const QByteArray& name) {
    return !name.isEmpty() && name != "." && name != ".." && !name.contains('/') && !name.contains('\0');
}

QByteArray numbered(const QByteArray& name, int n) {
    qsizetype dot = name.lastIndexOf('.');
    if (dot > 0 && name.first(dot).endsWith(".tar")) dot -= 4;
    if (dot <= 0) dot = name.size();  // no ending, or a hidden file
    const QByteArray end = name.sliced(dot), mark = " (" + QByteArray::number(n) + ')';
    QByteArray stem = name.first(dot);
    if (const qsizetype room = NAME_MAX - mark.size() - end.size(); room > 0 && stem.size() > room) {
        qsizetype cut = room;
        while (cut > 0 && (uchar(stem[cut]) & 0xC0) == 0x80) --cut;  // not in the middle of a letter
        stem.truncate(cut > 0 ? cut : room);
    }
    return stem + mark + end;
}

QByteArrayList freePaths(const QByteArray& folder, const QByteArrayList& wanted) {
    const QByteArray base = folder.endsWith('/') ? folder : folder + '/';
    QByteArrayList out;
    QSet<QByteArray> given;  // a program may ask for the same name twice
    for (const QByteArray& name : wanted) {
        QByteArray path = base + name;
        const auto taken = [&] {
            struct stat st;
            // lstat: a dangling link is taken too, writing would follow it.
            return given.contains(path) || lstat(path.constData(), &st) == 0;
        };
        int n = 1;
        for (; taken(); ++n) {
            if (n > kTries) return {};
            path = base + numbered(name, n);
        }
        given.insert(path);
        out << path;
    }
    return out;
}

}  // namespace names
