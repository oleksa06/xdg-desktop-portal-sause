// Does niri let us capture a window and a monitor, and does it stop when it should?
//   portal-probe --check           touches neither the screen nor niri
//   portal-probe --run CONNECTOR   opens an empty window for some seconds and captures it,
//                                  then counts frames of that monitor without looking at them
// Frames are never saved. Of our own window the colour in the middle is read, of the monitor nothing.
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QProcess>
#include <QRasterWindow>
#include <QThread>
#include <QTimer>
#include <algorithm>
#include <memory>

#include "stream.h"

using namespace Qt::StringLiterals;
using Windows = QMap<quint64, QVariantMap>;
Q_DECLARE_METATYPE(Windows)

constexpr int kColours[] = {0x2060c0, 0xc06020};

class Empty : public QRasterWindow {
public:
    Empty() {
        setTitle(u"Empty window of the portal trial"_s);
        setMinimumSize({480, 320});
        setMaximumSize({480, 320});  // a fixed size floats on niri
        connect(&timer_, &QTimer::timeout, this, [this] {
            turn_ = !turn_;
            update();
        });
        timer_.start(100);
    }

protected:
    void paintEvent(QPaintEvent*) override { QPainter(this).fillRect(QRect(QPoint(), size()), QColor(QRgb(kColours[turn_]))); }

private:
    QTimer timer_;
    bool turn_ = false;
};

template <class F>
static bool until(F done, int ms) {
    QElapsedTimer t;
    t.start();
    while (!done()) {
        if (t.elapsed() > ms) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
    return true;
}
static void wait(int ms) { until([] { return false; }, ms); }

static int failures = 0;
static bool check(bool ok, const QString& what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", qPrintable(what));
    fflush(stdout);
    failures += !ok;
    return ok;
}

// One session of org.gnome.Mutter.ScreenCast on a connection of its own.
class Cast : public QObject {
    Q_OBJECT
public:
    explicit Cast(const QString& name) : name_(name), bus_(QDBusConnection::connectToBus(QDBusConnection::SessionBus, name)) {
        const QDBusReply<QDBusObjectPath> r = QDBusInterface(kService, u"/org/gnome/Mutter/ScreenCast"_s, kService, bus_).call(u"CreateSession"_s, QVariantMap());
        error = r.error().message();
        session = r.value().path();
        bus_.connect(kService, session, kService + u".Session"_s, u"Closed"_s, this, SLOT(onClosed()));
    }
    ~Cast() override {
        if (!closed && bus_.isConnected()) call(u"Stop"_s);
        drop();
    }
    bool record(const QString& method, const QVariantList& args) {
        const QDBusReply<QDBusObjectPath> r = QDBusInterface(kService, session, kService + u".Session"_s, bus_).callWithArgumentList(QDBus::Block, method, args);
        error = r.error().message();
        if (!r.isValid()) return false;
        bus_.connect(kService, r.value().path(), kService + u".Stream"_s, u"PipeWireStreamAdded"_s, this, SLOT(onStream(uint)));
        call(u"Start"_s);
        return true;
    }
    void call(const QString& method) { QDBusInterface(kService, session, kService + u".Session"_s, bus_).call(method); }
    void drop() { QDBusConnection::disconnectFromBus(name_); }  // as if this program had crashed

    QString session, error;
    uint node = 0;
    bool closed = false;

public slots:
    void onStream(uint id) { node = id; }
    void onClosed() { closed = true; }

private:
    static inline const QString kService = u"org.gnome.Mutter.ScreenCast"_s;
    QString name_;
    QDBusConnection bus_;
};

static QJsonArray casts() {
    QProcess p;
    p.start(u"niri"_s, {u"msg"_s, u"--json"_s, u"casts"_s});
    p.waitForFinished(3000);
    return QJsonDocument::fromJson(p.readAllStandardOutput()).array();
}
static int sessionId(const Cast& c) { return c.session.section(u'/', -1).mid(1).toInt(); }
static bool listed(const Cast& c) {
    return std::ranges::any_of(casts(), [id = sessionId(c)](const QJsonValue& v) { return v[u"session_id"_s].toInt() == id; });
}

static QString describe(const Stream::Seen& s) {
    QString out = u"%1 frames of %2x%3, state %4"_s.arg(s.frames).arg(s.width).arg(s.height).arg(QString::fromStdString(s.state));
    if (!s.error.empty()) out += u", "_s + QString::fromStdString(s.error);
    for (const auto& [c, n] : s.colours) out += u", %1 x%2"_s.arg(c < 0 ? u"unreadable"_s : u"#%1"_s.arg(c, 6, 16, QChar(u'0'))).arg(n);
    return out;
}
static bool ours(const Stream::Seen& s) {
    const auto near = [](int64_t c, int want) {
        for (int shift : {0, 8, 16})
            if (c < 0 || std::abs(int(c >> shift & 255) - (want >> shift & 255)) > 8) return false;
        return true;
    };
    int good = 0, both = 0;
    for (const int want : kColours) {
        int n = 0;
        for (const auto& [c, count] : s.colours) n += near(c, want) ? count : 0;
        good += n;
        both += n > 0;
    }
    return both == 2 && good >= s.frames - 1;  // the first one may still be empty
}

static quint64 idOfOurs() {
    const QDBusReply<Windows> r = QDBusInterface(u"org.gnome.Shell.Introspect"_s, u"/org/gnome/Shell/Introspect"_s, u"org.gnome.Shell.Introspect"_s).call(u"GetWindows"_s);
    const Windows all = r.value();
    for (auto it = all.begin(); it != all.end(); ++it)
        if (it.value()[u"app-id"_s].toString() == u"dev.sause.probe.desktop"_s) return it.key();
    return 0;
}

static QVariantMap window(quint64 id, uint cursor) { return {{u"window-id"_s, id}, {u"cursor-mode"_s, cursor}}; }

static int run(const QString& connector) {
    if (!check(casts().isEmpty(), u"nothing is being captured by others"_s)) return 1;
    auto empty = std::make_unique<Empty>();
    empty->show();
    quint64 id = 0;
    if (!check(until([&] { return (id = idOfOurs()) != 0; }, 3000), u"niri lists our window"_s)) return 1;
    wait(500);

    for (const uint cursor : {0u, 1u, 2u}) {
        Cast c(u"window%1"_s.arg(cursor));
        c.record(u"RecordWindow"_s, {window(id, cursor)});
        until([&] { return c.node != 0; }, 3000);
        if (!check(c.node, u"window, cursor mode %1: node %2 %3"_s.arg(cursor).arg(c.node).arg(c.error))) continue;
        Stream s(c.node, true);
        wait(1200);
        const Stream::Seen seen = s.seen();
        check(seen.frames > 3 && ours(seen), u"  its own content arrives: "_s + describe(seen));
        c.call(u"Stop"_s);
        check(until([&] { return c.closed && !listed(c); }, 2000), u"  Stop ends it"_s);
        const int last = s.seen().frames;
        wait(300);
        check(s.seen().frames == last, u"  and no frame comes after"_s);
    }
    {
        Cast c(u"missing"_s);
        const bool taken = c.record(u"RecordWindow"_s, {window(~quint64(0) >> 1, 0)});
        check(until([&] { return c.closed; }, 2000) && !c.node, u"a window that does not exist: RecordWindow %1, then Closed"_s.arg(taken ? u"accepts"_s : u"refuses"_s));
    }
    {
        Cast c(u"crash"_s);
        c.record(u"RecordWindow"_s, {window(id, 0)});
        until([&] { return c.node != 0; }, 3000);
        auto s = std::make_unique<Stream>(c.node, true);
        wait(500);
        c.drop();
        wait(800);
        const int before = s->seen().frames;
        wait(400);
        printf("note  whoever began it is gone: %s\n", s->seen().frames > before ? "niri goes on capturing" : "niri stops");
        if (listed(c)) {
            QProcess::execute(u"niri"_s, {u"msg"_s, u"action"_s, u"stop-cast"_s, u"--session-id"_s, QString::number(sessionId(c))});
            check(until([&] { return !listed(c); }, 2000), u"  StopCast of the IPC ends it"_s);
        }
        c.closed = true;
    }
    {
        Cast c(u"closing"_s);
        c.record(u"RecordWindow"_s, {window(id, 0)});
        until([&] { return c.node != 0; }, 3000);
        Stream s(c.node, true);
        wait(400);
        empty.reset();
        check(until([&] { return c.closed && !listed(c); }, 2000), u"closing the window ends it: "_s + describe(s.seen()));
    }
    {
        Cast c(u"monitor"_s);
        c.record(u"RecordMonitor"_s, {connector, QVariantMap{{u"cursor-mode"_s, 0u}}});
        until([&] { return c.node != 0; }, 3000);
        if (check(c.node, u"monitor %1: node %2 %3"_s.arg(connector).arg(c.node).arg(c.error))) {
            Stream s(c.node, false);
            wait(1000);
            const Stream::Seen seen = s.seen();
            check(seen.frames > 0, u"  frames arrive, nobody looks at them: "_s + describe(seen));
            c.call(u"Stop"_s);
            check(until([&] { return c.closed && !listed(c); }, 2000), u"  Stop ends it"_s);
        }
    }
    check(casts().isEmpty(), u"nothing is left behind"_s);
    printf("%d failures\n", failures);
    return failures ? 1 : 0;
}

int main(int argc, char** argv) {
    pw_init(&argc, &argv);
    const QByteArray mode = argc > 1 ? argv[1] : "";
    if (mode == "--check") {
        std::string why;
        const bool ok = Stream::available(why);
        printf("%s\n", why.c_str());
        if (!ok) return 1;
        Stream alone(PW_ID_ANY, true);
        QThread::msleep(500);
        const Stream::Seen seen = alone.seen();
        printf("a stream of nothing: %s %s\n", seen.state.c_str(), seen.error.c_str());
        return seen.state == "error" ? 1 : 0;
    }
    if (mode != "--run" || argc != 3) {
        fprintf(stderr, "portal-probe --check | --run CONNECTOR\n");
        return 2;
    }
    QGuiApplication app(argc, argv);
    QGuiApplication::setDesktopFileName(u"dev.sause.probe"_s);
    QGuiApplication::setQuitOnLastWindowClosed(false);
    qDBusRegisterMetaType<Windows>();
    std::string why;
    const bool ready = Stream::available(why);
    if (!check(ready, QString::fromStdString(why))) return 1;
    return run(QString::fromLocal8Bit(argv[2]));
}
#include "main.moc"
