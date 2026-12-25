// Capturing by niri, through the interfaces it shares with GNOME: org.gnome.Mutter.ScreenCast
// and what is needed to find a window or a monitor again.
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QPoint>
#include <QSize>
#include <QVariantMap>
#include <functional>
#include <optional>

// One window or one monitor.
struct Source {
    quint64 window = 0;
    QString app, title;  // of the window
    QString monitor;     // connector; empty for a window
    bool isWindow() const { return monitor.isEmpty(); }
};

class NiriCast : public QObject {
    Q_OBJECT

public:
    enum Cursor : uint { Hidden = 0, Embedded = 1, Metadata = 2 };  // as niri counts them
    struct Stream {
        uint node = 0;
        std::optional<QPoint> position;  // of monitors
        std::optional<QSize> size;
    };

    NiriCast(const QDBusConnection& bus, QObject* parent);
    void start(const Source& source, Cursor cursor);
    void stop();  // from any state; no more signals, deletes this when niri knows

    // Ends what an earlier run of this service began and did not end: niri would go on.
    static void stopLeftovers(QDBusConnection bus);

signals:
    void started(const NiriCast::Stream& stream);
    void ended();  // could not start, or niri stopped it: the window was closed, the monitor is gone. Deletes this later

private slots:
    void onStream(uint node);
    void onClosed();

private:
    using Then = std::function<void(const QDBusMessage& reply)>;
    void call(const QString& path, const QString& interface, const QString& method, const QVariantList& args, Then then);
    void fail(const QString& why);
    void finish();

    QDBusConnection bus_;
    QDBusServiceWatcher watcher_;
    QString session_, stream_;
    Stream found_;
    bool waiting_ = true;   // for the session of niri
    bool done_ = false;
};

namespace niri {
// The window with this program and title. Zero if there is none, or more than one: never a guess.
void findWindow(const QDBusConnection& bus, QObject* context, const QString& app, const QString& title, std::function<void(quint64 id)> then);
// What a monitor is besides its connector: maker, model, serial. Empty if it is not there.
void findMonitor(const QDBusConnection& bus, QObject* context, const QString& connector, std::function<void(const QStringList& identity)> then);
}  // namespace niri
