#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <cstdio>

#include "job.h"
#include "setup.h"

using namespace Qt::StringLiterals;

constexpr qint64 kRequestMost = 1 << 18;

int main(int argc, char** argv) {
    QFile in;
    if (!in.open(stdin, QIODevice::ReadOnly) || !PrintRequest::parse(in.read(kRequestMost), Job::request)) {
        fputs("This is not a request, see printing/request.h\n", stderr);
        return 2;
    }
    setupSurface();
    QGuiApplication app(argc, argv);
    setupApplication();
    QQmlApplicationEngine engine;
    setupEngine(engine);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(2); }, Qt::QueuedConnection);
    engine.loadFromModule("Sause.Printing", "Main");
    if (const int code = app.exec()) return code;
    fputs(Job::answer.constData(), stdout);
    return Job::answer.isEmpty() ? 1 : 0;
}
