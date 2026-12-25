#include "layout.h"

namespace layout {

static const QString kLatin = QStringLiteral("qwertyuiop[]asdfghjkl;'zxcvbnm,.`");
static const QString kRussian = QStringLiteral("йцукенгшщзхъфывапролджэячсмитьбюё");
static const QString kUkrainian = QStringLiteral("йцукенгшщзхїфівапролджєячсмитьбю'");

static QChar mapped(QChar c, const QString& from, const QString& to) {
    const auto i = from.indexOf(c.toLower());
    if (i < 0) return c;
    return c.isUpper() ? to[i].toUpper() : to[i];
}

QChar latinKey(QChar c) {
    if (c.unicode() < 0x400 || c.unicode() > 0x4ff) return c;
    const QChar ru = mapped(c, kRussian, kLatin);
    return ru != c ? ru : mapped(c, kUkrainian, kLatin);
}

QStringList otherLayouts(const QString& typed) {
    QString latin = typed, russian = typed, ukrainian = typed;
    for (QChar& c : latin) c = latinKey(c);
    for (QChar& c : russian) c = mapped(c, kLatin, kRussian);
    for (QChar& c : ukrainian) c = mapped(c, kLatin, kUkrainian);
    QStringList out{latin, russian, ukrainian};
    out.removeDuplicates();
    out.removeAll(typed);
    return out;
}

}  // namespace layout
