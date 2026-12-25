// "1-3, 5" as people write it, and "0-2,4" as the portal wants it.
#pragma once

#include <QString>

namespace pages {
QString toPortal(const QString& typed);   // empty: cannot be understood
QString toPeople(const QString& ranges);  // empty as well
}  // namespace pages
