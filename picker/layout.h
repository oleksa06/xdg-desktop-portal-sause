// The same keys in another keyboard layout: "вщс" is "doc" typed in Russian.
#pragma once

#include <QStringList>

namespace layout {

QChar latinKey(QChar c);  // of a Russian or Ukrainian key; anything else comes back as it is
// What else the typed text could have meant, without the text itself.
QStringList otherLayouts(const QString& typed);

}  // namespace layout
