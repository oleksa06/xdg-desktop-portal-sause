// Names and icons of programs, from their desktop files.
#pragma once

#include <QHash>
#include <QString>

class Programs {
public:
    struct Entry {
        QString name, icon;
    };
    Programs();
    // By the id of a desktop file or of a window; an empty entry if nothing is known.
    Entry find(const QString& id) const;

private:
    QHash<QString, Entry> byId_, byClass_, byLast_;  // keys in lower case
};

// Titles and names come from strangers: one line, nothing that turns the text around.
QString harmless(const QString& text);
