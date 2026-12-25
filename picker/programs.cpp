#include "programs.h"

#include <QDirIterator>
#include <QFile>
#include <QStandardPaths>
#include <algorithm>

using namespace Qt::StringLiterals;

constexpr qint64 kMost = 1 << 18;

Programs::Programs() {
    // The first folder wins, like everywhere else.
    for (const QString& root : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        QDirIterator it(root, {u"*.desktop"_s}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile f(it.next());
            if (!f.open(QIODevice::ReadOnly)) continue;
            Entry e;
            QString windowClass;
            bool inside = false;
            for (const QByteArray& line : f.read(kMost).split('\n')) {
                if (line.startsWith('[')) {
                    if (inside) break;
                    inside = line.trimmed() == "[Desktop Entry]";
                } else if (inside && line.startsWith("Name=")) e.name = harmless(QString::fromUtf8(line.sliced(5)));
                else if (inside && line.startsWith("Icon=")) e.icon = QString::fromUtf8(line.sliced(5)).trimmed();
                else if (inside && line.startsWith("StartupWMClass=")) windowClass = QString::fromUtf8(line.sliced(15)).trimmed().toLower();
            }
            if (e.name.isEmpty()) continue;
            const QString id = it.fileName().chopped(8).toLower();
            if (byId_.contains(id)) continue;
            byId_.insert(id, e);
            if (!windowClass.isEmpty() && !byClass_.contains(windowClass)) byClass_.insert(windowClass, e);
            if (const QString last = id.section(u'.', -1); last != id && !byLast_.contains(last)) byLast_.insert(last, e);
        }
    }
}

Programs::Entry Programs::find(const QString& id) const {
    const QString key = id.toLower();
    if (key.isEmpty()) return {};
    for (const auto* map : {&byId_, &byClass_, &byLast_})
        if (const auto it = map->constFind(key); it != map->cend()) return *it;
    return {};
}

QString harmless(const QString& text) {
    QString out = text;
    out.removeIf([](QChar c) {
        const char16_t u = c.unicode();
        return u == 0x200e || u == 0x200f || u == 0x061c || (u >= 0x202a && u <= 0x202e) || (u >= 0x2066 && u <= 0x2069);
    });
    return out.simplified();
}
