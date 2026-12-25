#include "pages.h"

#include <QStringList>

using namespace Qt::StringLiterals;

// Every range with its numbers moved by `by`, which may not lead below `least`.
static QString moved(const QString& text, int by, int least, const QString& between) {
    QStringList out;
    QString plain = text;
    plain.replace(u'–', u'-').replace(u';', u',');
    for (const QString& part : plain.split(u',')) {
        const QStringList ends = part.split(u'-');
        if (part.trimmed().isEmpty() && plain.count(u',') > 0) continue;  // a comma too many while typing
        if (ends.size() > 2) return {};
        int numbers[2];
        for (int i = 0; i < 2; ++i) {
            bool ok = false;
            const qlonglong n = ends.value(i, ends[0]).trimmed().toUInt(&ok);
            if (!ok || n < least - by || n > 1000000) return {};
            numbers[i] = int(n) + by;
        }
        if (numbers[0] > numbers[1]) return {};
        out << (numbers[0] == numbers[1] ? QString::number(numbers[0]) : u"%1-%2"_s.arg(numbers[0]).arg(numbers[1]));
    }
    return out.join(between);
}

QString pages::toPortal(const QString& typed) { return moved(typed, -1, 0, u","_s); }
QString pages::toPeople(const QString& ranges) { return moved(ranges, 1, 1, u", "_s); }
