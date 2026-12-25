// The real service with a made up niri and a script in place of our window.
#include <signal.h>

#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTest>

#include "appinfo.h"
#include "bustypes.h"
#include "fakemutter.h"
#include "privatebus.h"

using namespace Qt::StringLiterals;

static const QString kDesktop = u"/org/freedesktop/portal/desktop"_s;
static const QString kCast = u"org.freedesktop.impl.portal.ScreenCast"_s;
static const QString kSessionInterface = u"org.freedesktop.impl.portal.Session"_s;

class TestScreenCast : public QObject {
    Q_OBJECT
    PrivateBus bus_;
    std::unique_ptr<QTemporaryDir> tmp_;
    std::unique_ptr<QProcess> service_;
    std::unique_ptr<FakeMutter> niri_;
    QDBusConnection me_{QString()}, compositor_{QString()};
    int count_ = 0;
    QStringList closed_;  // sessions the service has ended

    struct Answer {
        uint response = 99;
        QVariantMap results;
        QString error;
    };
    using Pending = std::unique_ptr<QDBusPendingCallWatcher>;

    static QVariant object(const QString& path) { return QVariant::fromValue(QDBusObjectPath(path)); }
    Pending send(const QString& path, const QString& interface, const QString& method, const QVariantList& args, const QDBusConnection* from = nullptr) {
        QDBusMessage m = QDBusMessage::createMethodCall(QStringLiteral(BUS_NAME), path, interface, method);
        m.setArguments(args);
        return std::make_unique<QDBusPendingCallWatcher>((from ? *from : me_).asyncCall(m, 15000));
    }
    static Answer wait(const Pending& p) {
        if (!QTest::qWaitFor([&] { return p->isFinished(); }, 14000)) return {98, {}, u"no answer"_s};
        const QDBusMessage r = p->reply();
        if (r.type() == QDBusMessage::ErrorMessage) return {97, {}, r.errorMessage()};
        return {r.arguments().value(0).toUInt(), qdbus_cast<QVariantMap>(r.arguments().value(1)), {}};
    }
    QString request() { return kDesktop + u"/request/1_1/t%1"_s.arg(++count_); }
    QString newSession(const QDBusConnection* from = nullptr) {
        const QString path = kDesktop + u"/session/1_1/s%1"_s.arg(++count_);
        const Answer a = wait(send(kDesktop, kCast, u"CreateSession"_s, {object(request()), object(path), u"org.example.App"_s, QVariantMap()}, from));
        me_.connect(QStringLiteral(BUS_NAME), path, kSessionInterface, u"Closed"_s, this, SLOT(onClosed(QDBusMessage)));
        return a.response == 0 ? path : QString();
    }
    Answer select(const QString& session, const QVariantMap& options) {
        return wait(send(kDesktop, kCast, u"SelectSources"_s, {object(request()), object(session), u"org.example.App"_s, options}));
    }
    Pending start(const QString& session, QString* handle = nullptr, const QDBusConnection* from = nullptr) {
        const QString r = request();
        if (handle) *handle = r;
        return send(kDesktop, kCast, u"Start"_s, {object(r), object(session), u"org.example.App"_s, QString(), QVariantMap()}, from);
    }
    // All three steps at once.
    Answer share(const QVariantMap& options, QString* session = nullptr) {
        const QString s = newSession();
        if (session) *session = s;
        if (const Answer a = select(s, options); a.response) return a;
        return wait(start(s));
    }
    void pick(QByteArray what) {  // with ' for "
        QFile f(tmp_->filePath(u"pick"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(what.replace('\'', '"') + '\n');
    }
    QStringList asked() const { return QDir(tmp_->path()).entryList({u"*.asked"_s}); }
    QJsonObject question() const {
        QFile f(tmp_->filePath(asked().value(0)));
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    }
    void forgetQuestions() {
        for (const QString& f : asked()) QFile::remove(tmp_->filePath(f));
    }
    static PortalStream stream(const Answer& a) { return option<QList<PortalStream>>(a.results, u"streams"_s).value_or(QList<PortalStream>()).value(0); }
    static bool gone(pid_t pid) { return ::kill(pid, 0) != 0; }
    pid_t windowPid() const { return asked().value(0).section(u'.', 0, 0).toInt(); }
    void startService(const QStringList& args = {}) {
        service_ = std::make_unique<QProcess>();
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(u"DBUS_SESSION_BUS_ADDRESS"_s, bus_.address());
        env.insert(u"XDG_RUNTIME_DIR"_s, tmp_->path());
        env.insert(u"NIRI_SOCKET"_s, u"/run/niri.test.1.sock"_s);
        env.insert(u"FAKE_LOG"_s, tmp_->path());
        env.insert(u"SAUSE_PORTAL_PICKER"_s, QStringLiteral(FAKE_DIR) + u"/picker"_s);
        env.insert(u"PATH"_s, QStringLiteral(FAKE_DIR) + u":/usr/bin:/bin"_s);
        service_->setProcessEnvironment(env);
        service_->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        service_->start(QStringLiteral(SERVICE_BINARY), args);
        if (args.isEmpty()) QTRY_VERIFY(me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
    }
    bool listExists() const { return QFile::exists(tmp_->filePath(u"xdg-desktop-portal-sause.json"_s)); }
    static constexpr const char* kZen = "{'source':{'window':39,'app':'zen','title':'A page'},'remember':false}";
    static constexpr const char* kZenKept = "{'source':{'window':39,'app':'zen','title':'A page'},'remember':true}";
    static constexpr const char* kScreenKept = "{'source':{'monitor':'DP-2'},'remember':true}";

public slots:
    void onClosed(const QDBusMessage& m) { closed_ << m.path(); }

private slots:
    void initTestCase() {
        registerBusTypes();
        QVERIFY(bus_.start());
        me_ = QDBusConnection::connectToBus(bus_.address(), u"me"_s);
        compositor_ = QDBusConnection::connectToBus(bus_.address(), u"compositor"_s);
    }
    void init() {
        tmp_ = std::make_unique<QTemporaryDir>();
        closed_.clear();
        niri_ = std::make_unique<FakeMutter>(compositor_);
        niri_->windows = {{39, {{u"app-id"_s, u"zen.desktop"_s}, {u"title"_s, u"A page"_s}}}, {40, {{u"app-id"_s, u"kitty.desktop"_s}, {u"title"_s, u"A page"_s}}}};
        niri_->monitors = {{{u"DP-3"_s, u"BNQ"_s, u"GW"_s, u"1"_s}}, {{u"DP-2"_s, u"Lenovo"_s, u"R27"_s, u"2"_s}}};
        startService();
    }
    void cleanup() {
        QCOMPARE(service_->state(), QProcess::Running);
        service_->terminate();
        QVERIFY(service_->waitForFinished());
        QTRY_VERIFY(!me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
        for (const QString& f : asked()) ::kill(f.section(u'.', 0, 0).toInt(), SIGKILL);
        niri_.reset();
    }

    void properties() {
        const Pending p = send(kDesktop, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s, {kCast});
        QTRY_VERIFY(p->isFinished());
        const QVariantMap all = qdbus_cast<QVariantMap>(p->reply().arguments().value(0));
        QCOMPARE(all[u"AvailableSourceTypes"_s].toUInt(), 3u);  // no virtual screens
        QCOMPARE(all[u"AvailableCursorModes"_s].toUInt(), 7u);
        QCOMPARE(all[u"version"_s].toUInt(), 6u);
    }

    void window() {
        pick(kZen);
        QString session;
        const Answer a = share({{u"types"_s, 3u}, {u"cursor_mode"_s, 4u}}, &session);
        QCOMPARE(a.response, 0u);
        QCOMPARE(question(), (QJsonObject{{u"app"_s, u"org.example.App"_s}, {u"pid"_s, 0}, {u"windows"_s, true}, {u"monitors"_s, true}, {u"remember"_s, false}}));
        QCOMPARE(niri_->recorded.size(), 1);
        QCOMPARE(niri_->recorded[0][0].toString(), u"RecordWindow"_s);
        const QVariantMap how = qdbus_cast<QVariantMap>(niri_->recorded[0][1]);
        QCOMPARE(how[u"window-id"_s], QVariant(quint64(39)));
        QCOMPARE(how[u"cursor-mode"_s], QVariant(2u));
        const PortalStream s = stream(a);
        QCOMPARE(s.node, 71u);
        QCOMPARE(s.about[u"source_type"_s], QVariant(2u));
        QCOMPARE(s.about[u"pipewire-serial"_s], QVariant(quint64(5071)));
        QVERIFY(!s.about.contains(u"position"_s) && !s.about.contains(u"size"_s));
        QCOMPARE(a.results[u"persist_mode"_s].toUInt(), 0u);
        QVERIFY(!a.results.contains(u"restore_data"_s));
        QVERIFY(listExists());

        const Pending close = send(session, kSessionInterface, u"Close"_s, {});
        QTRY_COMPARE(niri_->stopped.size(), 1);
        QTRY_VERIFY(!listExists());
        QVERIFY(niri_->running.isEmpty());
        QCOMPARE(closed_, QStringList());  // the portal knows already
        QCOMPARE(wait(start(session)).response, 2u);
    }

    void monitor() {
        pick("{'source':{'monitor':'DP-2'},'remember':false}");
        const Answer a = share({});  // a monitor and a hidden pointer, if nothing is said
        QCOMPARE(a.response, 0u);
        QCOMPARE(question()[u"windows"_s].toBool(), false);
        QCOMPARE(niri_->recorded[0][0].toString(), u"RecordMonitor"_s);
        QCOMPARE(niri_->recorded[0][1].toString(), u"DP-2"_s);
        QCOMPARE(qdbus_cast<QVariantMap>(niri_->recorded[0][2])[u"cursor-mode"_s], QVariant(0u));
        const PortalStream s = stream(a);
        QCOMPARE(s.about[u"source_type"_s], QVariant(1u));
        QCOMPARE(qdbus_cast<QPoint>(s.about[u"position"_s]), QPoint(1920, 0));
        QCOMPARE(qdbus_cast<QSize>(s.about[u"size"_s]), QSize(2560, 1440));
    }

    void unknownProgram() {
        pick("refuse");
        const QString s = kDesktop + u"/session/%1/a"_s.arg(me_.baseService().sliced(1).replace(u'.', u'_'));
        QCOMPARE(wait(send(kDesktop, kCast, u"CreateSession"_s, {object(request()), object(s), QString(), QVariantMap()})).response, 0u);
        QCOMPARE(select(s, {}).response, 0u);
        QCOMPARE(wait(send(kDesktop, kCast, u"Start"_s, {object(request()), object(s), QString(), QString(), QVariantMap()})).response, 1u);
        QCOMPARE(question()[u"app"_s].toString(), QString());
        QCOMPARE(question()[u"pid"_s].toInteger(), QCoreApplication::applicationPid());
    }

    void withoutSerial() {
        QFile f(tmp_->filePath(u"noserial"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        pick(kZen);
        const Answer a = share({{u"types"_s, 2u}});
        QCOMPARE(a.response, 0u);
        QCOMPARE(stream(a).node, 71u);
        QVERIFY(!stream(a).about.contains(u"pipewire-serial"_s));
    }

    void refused_data() {
        QTest::addColumn<QByteArray>("answer");
        QTest::addColumn<uint>("response");
        QTest::newRow("refuse") << QByteArray("refuse") << 1u;
        QTest::newRow("crash") << QByteArray("crash") << 2u;
        QTest::newRow("garbage") << QByteArray("hello") << 2u;
        QTest::newRow("no window") << QByteArray("{'source':{'window':0}}") << 2u;
        QTest::newRow("not asked for") << QByteArray("{'source':{'monitor':'DP-2'}}") << 2u;
    }
    void refused() {
        QFETCH(const QByteArray, answer);
        QFETCH(const uint, response);
        pick(answer);
        const Answer a = share({{u"types"_s, 2u}});
        QCOMPARE(a.response, response);
        QVERIFY(a.results.isEmpty());
        QVERIFY(niri_->recorded.isEmpty());  // nothing was touched
        QCOMPARE(asked().size(), 1);
    }

    void badSources() {
        for (const QVariantMap& options : {QVariantMap{{u"types"_s, 4u}}, QVariantMap{{u"cursor_mode"_s, 8u}}, QVariantMap{{u"cursor_mode"_s, 3u}}}) {
            const QString session = newSession();
            QCOMPARE(select(session, options).response, 2u);
            QTRY_VERIFY(closed_.contains(session));
        }
        QCOMPARE(wait(start(kDesktop + u"/session/1_1/never"_s)).response, 2u);
        const QString session = newSession();
        QCOMPARE(wait(start(session)).response, 2u);  // nothing was selected
        QVERIFY(asked().isEmpty());
    }

    void keepWindow() {
        pick(kZenKept);
        const QVariantMap ask{{u"types"_s, 3u}, {u"persist_mode"_s, 2u}};
        const Answer first = share(ask);
        QCOMPARE(question()[u"remember"_s].toBool(), true);
        QCOMPARE(first.results[u"persist_mode"_s].toUInt(), 2u);
        const auto data = option<RestoreData>(first.results, u"restore_data"_s);
        QVERIFY(data);
        QCOMPARE(data->vendor, u"sause"_s);
        forgetQuestions();
        pick("refuse");
        QVariantMap again = ask;
        again[u"restore_data"_s] = QVariant::fromValue(*data);

        // The same window has another number after a restart.
        niri_->windows[77] = niri_->windows.take(39);
        const Answer second = share(again);
        QCOMPARE(second.response, 0u);
        QVERIFY(asked().isEmpty());
        QCOMPARE(qdbus_cast<QVariantMap>(niri_->recorded.last()[1])[u"window-id"_s], QVariant(quint64(77)));
        QVERIFY(second.results.contains(u"restore_data"_s));

        const auto asksAgain = [&](const QVariantMap& options) {
            forgetQuestions();
            const auto before = niri_->recorded.size();
            return share(options).response == 1 && asked().size() == 1 && niri_->recorded.size() == before;
        };
        niri_->windows[78] = niri_->windows[77];
        QVERIFY(asksAgain(again));  // two that look alike
        niri_->windows.remove(78);
        niri_->windows[77][u"title"_s] = u"Another page"_s;
        QVERIFY(asksAgain(again));
        niri_->windows[77][u"title"_s] = u"A page"_s;
        QVariantMap other = again;
        other[u"types"_s] = 1u;  // now it wants monitors
        QVERIFY(asksAgain(other));
        other = again;
        other.remove(u"persist_mode"_s);
        QVERIFY(asksAgain(other));
        for (const RestoreData& foreign : {RestoreData{u"GNOME"_s, 1, data->data}, RestoreData{u"sause"_s, 9, data->data}, RestoreData{u"sause"_s, 1, QDBusVariant(5)}}) {
            other = again;
            other[u"restore_data"_s] = QVariant::fromValue(foreign);
            QVERIFY(asksAgain(other));
        }
    }

    void keepMonitor() {
        pick(kScreenKept);
        const QVariantMap ask{{u"types"_s, 1u}, {u"persist_mode"_s, 1u}};
        const Answer first = share(ask);
        const auto data = option<RestoreData>(first.results, u"restore_data"_s);
        QVERIFY(data);
        QCOMPARE(first.results[u"persist_mode"_s].toUInt(), 1u);
        forgetQuestions();
        pick("refuse");
        QVariantMap again = ask;
        again[u"restore_data"_s] = QVariant::fromValue(*data);
        QCOMPARE(share(again).response, 0u);
        QVERIFY(asked().isEmpty());
        niri_->monitors[1].names[3] = u"another one at this plug"_s;
        QCOMPARE(share(again).response, 1u);
        QCOMPARE(asked().size(), 1);
        niri_->monitors.removeLast();
        QCOMPARE(share(again).response, 1u);
    }

    void niriEndsIt() {
        pick(kZen);
        QString session;
        QCOMPARE(share({{u"types"_s, 2u}}, &session).response, 0u);
        niri_->closeAll();
        QTRY_COMPARE(closed_, QStringList{session});
        QTRY_VERIFY(!listExists());
        QCOMPARE(select(session, {}).response, 2u);  // it is gone
    }

    void windowGoneBeforeStart() {
        niri_->silent = true;
        pick(kZen);
        const QString session = newSession();
        QCOMPARE(select(session, {{u"types"_s, 2u}}).response, 0u);
        const Pending p = start(session);
        QTRY_COMPARE(niri_->recorded.size(), 1);
        QTest::qWait(100);
        niri_->closeAll();
        QCOMPARE(wait(p).response, 2u);
    }

    void niriGoes() {
        pick(kZen);
        QString session;
        QCOMPARE(share({{u"types"_s, 2u}}, &session).response, 0u);
        niri_.reset();
        QTRY_COMPARE(closed_, QStringList{session});
        QCOMPARE(share({{u"types"_s, 2u}}).response, 2u);  // and now there is nobody
    }

    // Ten seconds of patience: runs beside the others, see CMakeLists.txt.
    void niriNeverStarts() {
        if (!qEnvironmentVariableIsSet("PORTAL_SLOW")) QSKIP("runs as tst_screencast_slow");
        niri_->silent = true;
        pick(kZen);
        QCOMPARE(share({{u"types"_s, 2u}}).response, 2u);
        QTRY_VERIFY(niri_->running.isEmpty());
    }

    void withdrawnWhileAsking_data() {
        QTest::addColumn<bool>("session");
        QTest::newRow("request") << false;
        QTest::newRow("session") << true;
    }
    void withdrawnWhileAsking() {
        QFETCH(const bool, session);
        pick("wait");
        const QString s = newSession();
        select(s, {{u"types"_s, 2u}});
        QString handle;
        const Pending p = start(s, &handle);
        QTRY_COMPARE(asked().size(), 1);
        const pid_t pid = windowPid();
        const Pending c = session ? send(s, kSessionInterface, u"Close"_s, {}) : send(handle, u"org.freedesktop.impl.portal.Request"_s, u"Close"_s, {});
        QCOMPARE(wait(p).response, 2u);
        QTRY_VERIFY(gone(pid));
        QVERIFY(niri_->recorded.isEmpty());
    }

    // The session is closed while niri is still making its own.
    void closedTooEarly() {
        niri_->mute = true;
        pick(kZen);
        const QString s = newSession();
        select(s, {{u"types"_s, 2u}});
        const Pending p = start(s);
        QTRY_COMPARE(asked().size(), 1);
        QTest::qWait(200);
        const Pending c = send(s, kSessionInterface, u"Close"_s, {});
        QCOMPARE(wait(p).response, 2u);
        niri_->answerLate();
        QTRY_COMPARE(niri_->stopped.size(), 1);
        QVERIFY(niri_->recorded.isEmpty());
        QTRY_VERIFY(!listExists());
    }

    void portalVanishes() {
        pick(kZen);
        {
            QDBusConnection other = QDBusConnection::connectToBus(bus_.address(), u"other"_s);
            const QString s = newSession(&other);
            select(s, {{u"types"_s, 2u}});
            QCOMPARE(wait(start(s, nullptr, &other)).response, 0u);
        }
        QCOMPARE(niri_->running.size(), 1);
        QDBusConnection::disconnectFromBus(u"other"_s);
        QTRY_VERIFY(niri_->running.isEmpty());
    }

    void twoAtOnce() {
        pick(kZen);
        QString first, second;
        QCOMPARE(share({{u"types"_s, 2u}}, &first).response, 0u);
        QCOMPARE(share({{u"types"_s, 2u}}, &second).response, 0u);
        QCOMPARE(niri_->running.size(), 2);
        const Pending c = send(first, kSessionInterface, u"Close"_s, {});
        QTRY_COMPARE(niri_->running.size(), 1);
        QTest::qWait(100);
        QCOMPARE(closed_, QStringList());
        QVERIFY(listExists());  // the second one is still in it
    }

    void crash_data() {
        QTest::addColumn<bool>("systemd");
        QTest::newRow("started again") << false;
        QTest::newRow("cleaned up by systemd") << true;
    }
    void crash() {
        QFETCH(const bool, systemd);
        pick(kZen);
        QCOMPARE(share({{u"types"_s, 2u}}).response, 0u);
        service_->kill();
        QVERIFY(service_->waitForFinished());
        QTRY_VERIFY(!me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
        QCOMPARE(niri_->running.size(), 1);  // niri has not noticed
        if (systemd) {
            startService({u"--stop-casts"_s});
            QTRY_COMPARE(service_->state(), QProcess::NotRunning);
            QVERIFY(niri_->running.isEmpty());
        }
        startService();
        QTRY_VERIFY(niri_->running.isEmpty());
        QCOMPARE(niri_->stopped.size(), 1);
        QVERIFY(!listExists());
    }

    void pickColor() {
        const QString interface = u"org.freedesktop.impl.portal.Screenshot"_s;
        const auto ask = [&](const QString& method, QString* handle = nullptr) {
            const QString r = request();
            if (handle) *handle = r;
            if (niri_) niri_->picks = false;
            return send(kDesktop, interface, method, {object(r), u"org.example.App"_s, QString(), QVariantMap()});
        };
        const Color blue{0.25, 0.5, 1.0};
        const Pending chosen = ask(u"PickColor"_s);
        QTRY_VERIFY(niri_->picks);
        niri_->answerPick(niri_->picking.createReply(QVariantMap{{u"color"_s, QVariant::fromValue(blue)}}));
        const Answer a = wait(chosen);
        QCOMPARE(a.response, 0u);
        QVERIFY(option<Color>(a.results, u"color"_s) == blue);

        const Pending escaped = ask(u"PickColor"_s);
        QTRY_VERIFY(niri_->picks);
        niri_->answerPick(niri_->picking.createErrorReply(QDBusError::Failed, u"no color picked"_s));
        QCOMPARE(wait(escaped).response, 1u);

        QString handle;
        const Pending withdrawn = ask(u"PickColor"_s, &handle);
        QTRY_VERIFY(niri_->picks);
        const Pending c = send(handle, u"org.freedesktop.impl.portal.Request"_s, u"Close"_s, {});
        QCOMPARE(wait(withdrawn).response, 2u);
        niri_->answerPick(niri_->picking.createReply(QVariantMap{{u"color"_s, QVariant::fromValue(blue)}}));  // too late

        QCOMPARE(wait(ask(u"Screenshot"_s)).response, 2u);
        niri_.reset();
        QCOMPARE(wait(ask(u"PickColor"_s)).response, 2u);
    }

    // What another niri has begun has the same numbers.
    void leftoversOfAnotherNiri() {
        service_->terminate();
        QVERIFY(service_->waitForFinished());
        QFile f(tmp_->filePath(u"xdg-desktop-portal-sause.json"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray("{'niri':'niri.old.sock','sessions':['/org/gnome/Mutter/ScreenCast/Session/u1']}").replace('\'', '"'));
        f.close();
        niri_->running << u"/org/gnome/Mutter/ScreenCast/Session/u1"_s;
        QTRY_VERIFY(!me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
        startService();
        QTest::qWait(100);
        QVERIFY(niri_->stopped.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestScreenCast)
#include "tst_screencast.moc"
