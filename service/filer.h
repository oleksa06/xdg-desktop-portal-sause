// One `filer --choose -`. The request and the answer are described in
// app/chooser.h of Filer.
#pragma once

#include <QByteArrayList>
#include <QJsonObject>
#include <QObject>

#include "helper.h"

class Filer : public QObject {
    Q_OBJECT

public:
    enum Outcome { Chosen, Cancelled, Failed };
    struct Answer {
        Outcome outcome = Failed;
        QByteArrayList uris;  // file:// only
        int filter = -1;      // -1: there were none
    };

    explicit Filer(QObject* parent) : QObject(parent) {}
    void start(const QJsonObject& request);
    void stop();  // closes the window; there will be no answer

signals:
    void finished(const Filer::Answer& answer);  // once, never from within start(); deletes this later

private:
    static Answer read(const Helper::Result& result);
    Helper* helper_ = nullptr;
};
