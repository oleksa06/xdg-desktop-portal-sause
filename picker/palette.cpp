#include "palette.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

double lum(const QColor& c) {
    auto ch = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * ch(c.redF()) + 0.7152 * ch(c.greenF()) + 0.0722 * ch(c.blueF());
}

double contrast(const QColor& a, const QColor& b) {
    double l1 = lum(a), l2 = lum(b);
    if (l1 < l2) std::swap(l1, l2);
    return (l1 + 0.05) / (l2 + 0.05);
}

QColor mix(const QColor& a, const QColor& b, double t) {
    const auto ch = [t](float x, float y) { return float(x + (y - x) * t); };
    return QColor::fromRgbF(ch(a.redF(), b.redF()), ch(a.greenF(), b.greenF()), ch(a.blueF(), b.blueF()));
}

// Move `fg` towards white (dark bg) or black (light bg) until it reaches `want`.
QColor lift(QColor fg, const QColor& bg, double want) {
    const QColor target = lum(bg) < 0.4 ? QColor(Qt::white) : QColor(Qt::black);
    for (int i = 0; i < 40 && contrast(fg, bg) < want; ++i) fg = mix(fg, target, 0.08);
    return fg;
}

QColor alpha(QColor c, float a) {
    c.setAlphaF(a);
    return c;
}

struct Source {
    QColor bg{u"#16171a"_s}, surface{u"#1f2125"_s}, text{u"#e8e9ec"_s}, muted{u"#8b8e96"_s}, accent{u"#4c8dff"_s},
        onAccent{u"#ffffff"_s}, danger{u"#ff6b61"_s};
};

QVariantMap derive(Source s) {
    const bool light = lum(s.bg) >= 0.4;
    const QColor ink = light ? QColor(Qt::black) : QColor(Qt::white);
    const QColor text = lift(s.text, s.bg, 11.0);
    const QColor muted = lift(s.muted, s.bg, 4.8);
    const QColor side = mix(s.bg, ink, light ? 0.035 : 0.03);
    QColor raised = s.surface;
    if (contrast(raised, s.bg) < 1.08) raised = light ? mix(s.bg, Qt::white, 0.7) : mix(s.bg, ink, 0.07);
    const QColor accent = lift(s.accent, s.bg, 3.0);
    QColor onAccent = s.onAccent;
    if (contrast(onAccent, accent) < 4.5)
        onAccent = contrast(QColor(17, 17, 17), accent) > contrast(Qt::white, accent) ? QColor(17, 17, 17)
                                                                                     : QColor(Qt::white);
    // A colourless "error" of a monochrome scheme still has to read as an error.
    QColor danger = s.danger.hsvSaturationF() < 0.25f ? QColor(light ? u"#d93b30"_s : u"#ff6b61"_s) : s.danger;
    danger = lift(danger, s.bg, 4.5);
    return {{u"light"_s, light},
            {u"bg"_s, s.bg},
            {u"side"_s, side},
            {u"raised"_s, raised},
            {u"text"_s, text},
            {u"muted"_s, muted},
            {u"accent"_s, accent},
            {u"accentInk"_s, onAccent},
            {u"selected"_s, alpha(accent, light ? 0.16f : 0.22f)},
            {u"danger"_s, danger},
            {u"hover"_s, alpha(ink, light ? 0.045f : 0.055f)},
            {u"pressed"_s, alpha(ink, light ? 0.09f : 0.10f)},
            {u"line"_s, alpha(ink, light ? 0.08f : 0.07f)},
            {u"thumb"_s, alpha(ink, light ? 0.28f : 0.26f)}};
}

}  // namespace

QString Palette::source_;

QString Palette::defaultSource() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/filer/palette.json"_s;
}

void Palette::setSource(const QString& file) { source_ = file; }

Palette::Palette(QObject* parent) : QObject(parent) {
    if (source_.isEmpty()) source_ = defaultSource();
    debounce_.setSingleShot(true);
    debounce_.setInterval(80);  // the file may be rewritten in several steps
    connect(&debounce_, &QTimer::timeout, this, [this] {
        reload();
        watch();
    });
    connect(&watcher_, &QFileSystemWatcher::fileChanged, &debounce_, qOverload<>(&QTimer::start));
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, &debounce_, qOverload<>(&QTimer::start));
    reload();
    watch();
}

void Palette::watch() {
    const QString dir = QFileInfo(source_).absolutePath();
    if (QFile::exists(dir) && !watcher_.directories().contains(dir)) watcher_.addPath(dir);
    if (QFile::exists(source_) && !watcher_.files().contains(source_)) watcher_.addPath(source_);
}

void Palette::reload() {
    Source s;
    QFile f(source_);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        // Caught in the middle of a rewrite: keep what we have, another event follows.
        if (o.isEmpty() && !colors_.isEmpty()) return;
        const auto take = [&o](QLatin1StringView key, QColor& into) {
            if (const QColor c = QColor::fromString(o.value(key).toString()); c.isValid()) into = c;
        };
        take("bg"_L1, s.bg);
        take("surface"_L1, s.surface);
        take("text"_L1, s.text);
        take("muted"_L1, s.muted);
        take("accent"_L1, s.accent);
        take("onAccent"_L1, s.onAccent);
        take("danger"_L1, s.danger);
    }
    const QVariantMap next = derive(s);
    if (next == colors_) return;
    colors_ = next;
    emit changed();
}
