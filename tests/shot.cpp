// Saves the real picker as PNG, with made up windows:
//   picker-shot OUT.png SCENE [WIDTH HEIGHT PALETTE.json]
// SCENE: few, chosen, many, scrolled, none, search, missing, long, screens, one, stacked, unknown, windowsonly, screensonly, lost
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>

#include "fakeniri.h"
#include "palette.h"
#include "picker.h"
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

    FakeNiri niri;
    auto w = [n = 0](const char* app, const QString& title) mutable { ++n; return FakeNiri::window(n, QLatin1String(app), title, 1000 - n); };
    if (scene != "none"_L1) {
        niri.windows = {w("zen", u"Niri: a scrollable tiling compositor — Zen Browser"_s), w("kitty", u"~/filer"_s), w("dev.sause.filer", u"Documents"_s),
                        w("com.obsproject.Studio", u"OBS 33.0.3 - Profile: Untitled"_s), w("obsidian", u"Заметки к проекту - Obsidian"_s), w("org.example.Nowhere", u"A program without an icon"_s)};
        if (scene == "long"_L1)
            niri.windows = {w("zen", u"Как настроить показ отдельного окна в звонке, если программа упорно предлагает только весь экран целиком — Zen Browser"_s),
                            w("kitty", u"averyveryverylongwordwithoutanyspaces/that/goes/on/and/on/until/nobody/reads/it"_s), w("kitty", QString()), w("", QString()),
                            w("zen", u"<b>Bold</b> <img src=x> & friends"_s), w("zen", u"\u202Egpj.exe turned around\nsecond line"_s)};
        if (scene == "many"_L1 || scene == "scrolled"_L1)
            for (int i = 0; i < 24; ++i) niri.windows.append(w(i % 3 ? "kitty" : "zen", i % 3 ? u"~/projects/number-%1"_s.arg(i) : u"Tab number %1 — Zen Browser"_s.arg(i)));
    }
    niri.outputs = {{u"DP-2"_s, FakeNiri::output(u"DP-2"_s, u"R27qe"_s, 1920, 0, 2560, 1440, 180)}, {u"DP-3"_s, FakeNiri::output(u"DP-3"_s, u"BenQ GW2780"_s, 0, 0, 1920, 1080, 60)}};
    if (scene == "one"_L1) niri.outputs = {{u"eDP-1"_s, FakeNiri::output(u"eDP-1"_s, u"Built-in Display"_s, 0, 0, 1920, 1200, 60)}};
    if (scene == "stacked"_L1) niri.outputs.insert(u"HDMI-A-1"_s, FakeNiri::output(u"HDMI-A-1"_s, u"A television with a very long name"_s, 1920, -2160, 3840, 2160, 60));
    if (scene == "lost"_L1) qputenv("NIRI_SOCKET", "/nowhere");

    Picker::request = {scene == "unknown"_L1 ? QString() : scene == "windowsonly"_L1 ? u"com.obsproject.Studio"_s : u"zen"_s, 0, scene != "screensonly"_L1, scene != "windowsonly"_L1, scene != "unknown"_L1};
    QQmlApplicationEngine engine;
    setupEngine(engine);
    engine.loadFromModule("Sause.Picker", "Main");
    if (engine.rootObjects().isEmpty()) return 1;
    auto* win = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (a.size() > 4) win->resize(a[3].toInt(), a[4].toInt());
    auto* picker = engine.singletonInstance<Picker*>("Sause.Picker", "Picker");
    QTimer::singleShot(400, win, [&] {
        const auto key = [win](Qt::Key k, const QString& text = {}) {
            QKeyEvent press(QEvent::KeyPress, k, Qt::NoModifier, text);
            QCoreApplication::sendEvent(win, &press);
        };
        if (scene == "chosen"_L1 || scene == "windowsonly"_L1) picker->setChosen(u"window:2"_s);
        if (scene == "scrolled"_L1)
            for (int i = 0; i < 5; ++i) key(Qt::Key_Down);
        if (scene == "search"_L1) for (const QChar c : u"яут"_s) key(Qt::Key_unknown, c);  // "zen" on a Russian keyboard
        if (scene == "missing"_L1) for (const QChar c : u"nothing like it"_s) key(Qt::Key_unknown, c);
        if (scene == "screens"_L1 || scene == "one"_L1 || scene == "stacked"_L1) QMetaObject::invokeMethod(win, "show", Q_ARG(QVariant, 1));
        if (scene == "screens"_L1 || scene == "screensonly"_L1) picker->setChosen(u"monitor:DP-2"_s);
        QTimer::singleShot(500, win, [&, win] { QCoreApplication::exit(win->grabWindow().save(a[1]) ? 0 : 1); });
    });
    return app.exec();
}
