// The window in which a person chooses what a program gets to see:
//   xdg-desktop-portal-sause-picker < request
//   {"app":"zen","windows":true,"monitors":true,"remember":true}
//   -> {"source":{"window":39,"app":"zen","title":"..."},"remember":false}
//      {"source":{"monitor":"DP-2"},"remember":false}
// Exit code: 0 chosen, 1 refused, 2 not a request.
//
// app        who asks, as the portal knows it; empty if it does not
// pid        then: the process that asks, to know it by its window or its file
// windows, monitors   what it asks for, at least one of them
// remember   whether the choice can be kept for the next time
#pragma once

#include <QByteArray>
#include <QString>

struct PickRequest {
    QString app;
    qint64 pid = 0;
    bool windows = false, monitors = false, remember = false;
    static bool parse(const QByteArray& json, PickRequest& out);
};
