#include "icons.h"

#include <QFileInfo>
#include <QIcon>

using namespace Qt::StringLiterals;

QString Icons::source(const QString& name) {
    const bool there = name.startsWith(u'/') ? QFileInfo(name).isFile() : !name.isEmpty() && !name.contains(u'/') && QIcon::hasThemeIcon(name);
    return there ? u"image://icon/"_s + QString::fromLatin1(name.toUtf8().toHex()) : QString();
}
