// Saves the real print window as PNG: print-shot OUT.png SCENE [WIDTH HEIGHT PALETTE.json]
// SCENE: plain, range, wrong, wide, four, nine, choices, custom, unknown, menu
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

#include "job.h"
#include "palette.h"
#include "setup.h"

using namespace Qt::StringLiterals;

int main(int argc, char** argv) {
    setupSurface();
    QGuiApplication app(argc, argv);
    setupApplication();
    const QStringList a = app.arguments();
    if (a.size() < 3) return 2;
    const QString scene = a[2];
    if (a.size() > 5) Palette::setSource(a[5]);
    PrintRequest& r = Job::request;
    r = {scene == "unknown"_L1 ? QString() : u"zen"_s, u"Invoice 2026-117"_s, u"pdf"_s, 0, scene == "choices"_L1, scene == "choices"_L1, {}, {}};
    if (scene == "range"_L1) r.settings = {{u"print-pages"_s, u"ranges"_s}, {u"page-ranges"_s, u"0-2,4"_s}};
    if (scene == "wide"_L1) r.setup = {{u"Orientation"_s, u"landscape"_s}};
    if (scene == "four"_L1) r.settings = {{u"number-up"_s, u"4"_s}};
    if (scene == "nine"_L1) r.settings = {{u"number-up"_s, u"6"_s}, {u"orientation"_s, u"landscape"_s}};
    if (scene == "custom"_L1) r.setup = {{u"Width"_s, 100}, {u"Height"_s, 280}, {u"DisplayName"_s, u"Envelope of a very special size nobody has"_s}};
    if (scene == "unknown"_L1) r.document = u"A very long name of a document that goes on and on and on and on until it cannot be shown any more at all.pdf"_s;
    QQmlApplicationEngine engine;
    setupEngine(engine);
    engine.loadFromModule("Sause.Printing", "Main");
    if (engine.rootObjects().isEmpty()) return 1;
    auto* win = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (a.size() > 4) win->resize(a[3].toInt(), a[4].toInt());
    auto* job = engine.singletonInstance<Job*>("Sause.Printing", "Job");
    QTimer::singleShot(400, win, [&, win, job] {
        if (scene == "wrong"_L1) {
            job->setProperty("pages", 1);
            job->setProperty("range", u"3-1"_s);
        }
        if (scene == "menu"_L1)
            if (auto* paper = win->findChild<QObject*>(u"paper"_s)) paper->property("popup").value<QObject*>()->setProperty("visible", true);
        QTimer::singleShot(500, win, [&, win] { QCoreApplication::exit(win->grabWindow().save(a[1]) ? 0 : 1); });
    });
    return app.exec();
}
