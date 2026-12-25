// A program that gets one text on its input and gives one answer: Filer and our
// own window work that way.
#pragma once

#include <QObject>
#include <QProcess>

class Helper : public QObject {
    Q_OBJECT

public:
    struct Result {
        int code = -1;  // -1: it did not start or crashed
        QByteArray out, errors;
    };

    explicit Helper(QObject* parent) : QObject(parent) {}
    void start(const QString& program, const QStringList& args, const QByteArray& input);
    void stop();  // ends the program; there will be no answer

signals:
    void finished(const Helper::Result& result);  // once, never from within start(); deletes this later

private:
    void finish(const Result& result);
    QProcess process_;
    bool done_ = false;
};
