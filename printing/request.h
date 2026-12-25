// The window that asks how a document is to be made:
//   xdg-desktop-portal-sause-print < request
//   {"app":"zen","pid":0,"document":"Invoice","format":"pdf","current":false,"selection":false,
//    "settings":{"orientation":"portrait"},"setup":{"Name":"iso_a4","Width":210,"Height":297}}
//   -> {"settings":{...},"setup":{...}}
// Exit code: 0 agreed, 1 refused, 2 not a request.
//
// settings, setup   as in org.freedesktop.portal.Print; what is not known here comes back unchanged
// current, selection   whether the program can print just the page that is seen, or what is selected
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

struct PrintRequest {
    QString app, document, format;
    qint64 pid = 0;
    bool current = false, selection = false;
    QJsonObject settings, setup;
    static bool parse(const QByteArray& json, PrintRequest& out);
};
