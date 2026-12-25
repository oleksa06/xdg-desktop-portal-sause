// Which program stands behind a request, for people: name and icon.
#pragma once

#include <QObject>

#include "programs.h"

class Asker : public QObject {
    Q_OBJECT

public:
    // `app` as the portal knows it. If it is empty, the process is looked for among the
    // windows of niri: a launcher may start everything in one group of systemd, and then
    // the portal cannot tell programs apart.
    Asker(const Programs& programs, const QString& app, qint64 pid, QObject* parent);

    bool known() const { return done_; }                         // false: wait for found()
    QString name() const;                                        // empty if nobody knows
    QString icon() const { return programs_.find(id_).icon; }

signals:
    void found();

private:
    void finish(const QString& id);
    const Programs& programs_;
    QString id_;
    qint64 pid_;
    bool done_ = false;
};
