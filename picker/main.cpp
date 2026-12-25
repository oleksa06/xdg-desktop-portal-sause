#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <cstdio>

#include "picker.h"
#include "setup.h"

using namespace Qt::StringLiterals;

constexpr qint64 kRequestMost = 1 << 16;

int main(int argc, char** argv) {
    QFile in;
    if (!in.open(stdin, QIODevice::ReadOnly) || !PickRequest::parse(in.read(kRequestMost), Picker::request)) {
        fputs("This is not a request, see picker/request.h\n", stderr);
        return 2;
    }
    setupSurface();
    QGuiApplication app(argc, argv);
    setupApplication();
    QQmlApplicationEngine engine;
    setupEngine(engine);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(2); }, Qt::QueuedConnection);
    engine.loadFromModule("Sause.Picker", "Main");
    if (const int code = app.exec()) return code;
    fputs(Picker::answer.constData(), stdout);
    return Picker::answer.isEmpty() ? 1 : 0;
}
