// The real service on a bus of its own, with a script in place of Filer.
#include <signal.h>

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

#include "appinfo.h"
#include "bustypes.h"
#include "privatebus.h"

using namespace Qt::StringLiterals;

using Reply = QDBusPendingReply<uint, QVariantMap>;

class TestFileChooser : public QObject {
    Q_OBJECT
    PrivateBus bus_;
    std::unique_ptr<QTemporaryDir> tmp_;
    std::unique_ptr<QProcess> service_;
    QDBusConnection me_{QString()};
    int handles_ = 0;

    QDBusPendingCall call(const QString& method, const QString& title, const QVariantMap& options, QString* handle = nullptr,
                          const QDBusConnection* from = nullptr) {
        const QString path = u"/org/freedesktop/portal/desktop/request/1_1/t%1"_s.arg(++handles_);
        if (handle) *handle = path;
        QDBusMessage m = QDBusMessage::createMethodCall(QStringLiteral(BUS_NAME), u"/org/freedesktop/portal/desktop"_s,
                                                        u"org.freedesktop.impl.portal.FileChooser"_s, method);
        m << QVariant::fromValue(QDBusObjectPath(path)) << u"org.example.App"_s << QString() << title << options;
        return (from ? *from : me_).asyncCall(m, 8000);
    }
    QDBusPendingCall close(const QString& handle) {
        return me_.asyncCall(QDBusMessage::createMethodCall(QStringLiteral(BUS_NAME), handle, u"org.freedesktop.impl.portal.Request"_s, u"Close"_s));
    }
    void answerWith(QByteArray json) {  // with ' for ": moc loses its way in raw strings
        json.replace('\'', '"');
        QFile f(tmp_->filePath(u"answer"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(json);
    }
    QStringList logged(const QString& kind = u"*.json"_s) const { return QDir(tmp_->path()).entryList({kind}); }
    QJsonObject request() const {
        const QStringList all = logged();
        if (all.size() != 1) return {};
        QFile f(tmp_->filePath(all[0]));
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    }
    pid_t onlyPid() const { return logged().value(0).section(u'.', 0, 0).toInt(); }
    static bool gone(pid_t pid) { return ::kill(pid, 0) != 0; }
    void startService(const QString& path) {
        service_ = std::make_unique<QProcess>();
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(u"DBUS_SESSION_BUS_ADDRESS"_s, bus_.address());
        env.insert(u"FAKE_LOG"_s, tmp_->path());
        env.insert(u"XDG_RUNTIME_DIR"_s, tmp_->path());
        env.insert(u"PATH"_s, path);
        service_->setProcessEnvironment(env);
        service_->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        service_->start(QStringLiteral(SERVICE_BINARY), QStringList());
        QTRY_VERIFY(me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
    }
    static QString withFake() { return QStringLiteral(FAKE_DIR) + u":/usr/bin:/bin"_s; }

private slots:
    void initTestCase() {
        registerBusTypes();
        QVERIFY(bus_.start());
        me_ = QDBusConnection::connectToBus(bus_.address(), u"me"_s);
        QVERIFY(me_.isConnected());
    }
    void init() {
        tmp_ = std::make_unique<QTemporaryDir>();
        startService(withFake());
    }
    void cleanup() {
        QCOMPARE(service_->state(), QProcess::Running);  // nothing brought it down
        service_->terminate();
        QVERIFY(service_->waitForFinished());
        QTRY_VERIFY(!me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
        for (const QString& f : logged()) ::kill(f.section(u'.', 0, 0).toInt(), SIGKILL);
    }

    void open() {
        answerWith("{'filter':1,'uris':['file:///tmp/a.png','file:///tmp/caf%E9.png']}");
        const Filter all{u"All"_s, {{0, u"*"_s}}}, images{u"Images"_s, {{0, u"*.png"_s}, {1, u"image/*"_s}}};
        const Choice box{u"ro"_s, u"Read-only"_s, {}, u"true"_s}, quiet{u"q"_s, u"Quiet"_s, {}, {}};
        const Choice combo{u"enc"_s, u"Encoding"_s, {{u"utf8"_s, u"UTF-8"_s}, {u"koi8"_s, u"KOI8"_s}}, u"koi8"_s};
        const Choice unset{u"end"_s, u"Lines"_s, {{u"lf"_s, u"LF"_s}, {u"crlf"_s, u"CRLF"_s}}, {}};
        Reply r = call(u"OpenFile"_s, u"Upload"_s,
                       {{u"multiple"_s, true},
                        {u"accept_label"_s, u"_Open"_s},
                        {u"current_folder"_s, QByteArray("/home/me/caf\xe9 1\0", 16)},
                        {u"filters"_s, QVariant::fromValue(QList<Filter>{all, images})},
                        {u"current_filter"_s, QVariant::fromValue(images)},
                        {u"choices"_s, QVariant::fromValue(QList<Choice>{box, quiet, combo, unset})}});
        r.waitForFinished();
        QVERIFY2(!r.isError(), qPrintable(r.error().message()));
        QCOMPARE(r.argumentAt<0>(), 0u);
        const QVariantMap results = r.argumentAt<1>();
        QCOMPARE(results[u"uris"_s].toStringList(), (QStringList{u"file:///tmp/a.png"_s, u"file:///tmp/caf%E9.png"_s}));
        QCOMPARE(results[u"writable"_s], QVariant(true));
        QVERIFY(option<Filter>(results, u"current_filter"_s) == images);
        const QList<StringPair> kept{{u"ro"_s, u"true"_s}, {u"q"_s, u"false"_s}, {u"enc"_s, u"koi8"_s}, {u"end"_s, u"lf"_s}};
        QVERIFY(option<QList<StringPair>>(results, u"choices"_s) == kept);

        const QJsonObject q = request();
        QCOMPARE(q[u"mode"_s].toString(), u"open"_s);
        QCOMPARE(q[u"multiple"_s].toBool(), true);
        QCOMPARE(q[u"accept"_s].toString(), u"_Open"_s);
        QCOMPARE(q[u"folder"_s].toString(), u"/home/me/caf%E9%201"_s);
        QCOMPARE(q[u"filter"_s].toInt(), 1);
        QCOMPARE(q[u"filters"_s][1][u"mimes"_s][0].toString(), u"image/*"_s);
        QCOMPARE(q[u"filters"_s][1][u"globs"_s][0].toString(), u"*.png"_s);
        QFile args(tmp_->filePath(logged(u"*.args"_s).value(0)));
        QVERIFY(args.open(QIODevice::ReadOnly));
        QCOMPARE(args.readAll(), "--choose -\n");
    }

    void folder() {
        answerWith("{'uris':['file:///tmp']}");
        Reply r = call(u"OpenFile"_s, u"Folder"_s, {{u"directory"_s, true}});
        r.waitForFinished();
        QCOMPARE(r.argumentAt<0>(), 0u);
        QCOMPARE(request()[u"mode"_s].toString(), u"folder"_s);
        QVERIFY(!r.argumentAt<1>().contains(u"current_filter"_s));
        QVERIFY(!r.argumentAt<1>().contains(u"choices"_s));
    }

    void lonelyFilter() {
        answerWith("{'filter':0,'uris':['file:///tmp/a']}");
        const Filter text{u"Text"_s, {{1, u"text/plain"_s}}};
        Reply r = call(u"OpenFile"_s, u"x"_s, {{u"current_filter"_s, QVariant::fromValue(text)}});
        r.waitForFinished();
        QCOMPARE(request()[u"filters"_s].toArray().size(), 1);
        QVERIFY(option<Filter>(r.argumentAt<1>(), u"current_filter"_s) == text);
    }

    void save() {
        answerWith("{'uris':['file:///tmp/new.txt']}");
        Reply r = call(u"SaveFile"_s, u"Save"_s, {{u"current_name"_s, u"письмо.txt"_s}, {u"current_folder"_s, QByteArray("/tmp\0", 5)}});
        r.waitForFinished();
        QCOMPARE(r.argumentAt<0>(), 0u);
        QCOMPARE(r.argumentAt<1>()[u"uris"_s].toStringList(), QStringList{u"file:///tmp/new.txt"_s});
        QCOMPARE(request()[u"mode"_s].toString(), u"save"_s);
        QCOMPARE(request()[u"name"_s].toString(), u"письмо.txt"_s);
    }

    void saveExisting_data() {
        QTest::addColumn<QByteArray>("file");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("encoded");
        QTest::newRow("text") << QByteArray("/tmp/old one.txt\0", 17) << u"old one.txt"_s << u"/tmp/old%20one.txt"_s;
        QTest::newRow("not utf-8") << QByteArray("/tmp/caf\xe9\0", 10) << QString() << u"/tmp/caf%E9"_s;
    }
    void saveExisting() {
        QFETCH(const QByteArray, file);
        answerWith("{'uris':['file:///tmp/new.txt']}");
        Reply r = call(u"SaveFile"_s, u"Save"_s, {{u"current_file"_s, file}});
        r.waitForFinished();
        QTEST(request()[u"name"_s].toString(), "name");
        QTEST(request()[u"file"_s].toString(), "encoded");
    }

    void saveFiles() {
        QTemporaryDir target;
        QFile taken(target.filePath(u"a.txt"_s));
        QVERIFY(taken.open(QIODevice::WriteOnly));
        const QString uri = u"file://"_s + target.path();
        answerWith("{'uris':['" + uri.toUtf8() + "']}");
        const QByteArrayList files{QByteArray("a.txt\0", 6), QByteArray("caf\xe9\0", 5)};
        Reply r = call(u"SaveFiles"_s, u"Save"_s, {{u"files"_s, QVariant::fromValue(files)}});
        r.waitForFinished();
        QCOMPARE(r.argumentAt<0>(), 0u);
        QCOMPARE(r.argumentAt<1>()[u"uris"_s].toStringList(), (QStringList{uri + u"/a%20%281%29.txt"_s, uri + u"/caf%E9"_s}));
        QCOMPARE(request()[u"mode"_s].toString(), u"folder"_s);
    }

    void saveFilesOutside() {
        for (const QByteArrayList& files : {QByteArrayList{"../evil"}, QByteArrayList{"/etc/passwd"}, QByteArrayList{}}) {
            Reply r = call(u"SaveFiles"_s, u"Save"_s, {{u"files"_s, QVariant::fromValue(files)}});
            r.waitForFinished();
            QCOMPARE(r.argumentAt<0>(), 2u);
        }
        QVERIFY(logged().isEmpty());  // nobody was asked
    }

    void noAnswer_data() {
        QTest::addColumn<uint>("response");
        QTest::newRow("cancel") << 1u;
        for (const char* bad : {"refuse", "crash", "garbage", "foreign", "noscope"}) QTest::newRow(bad) << 2u;
    }
    void noAnswer() {
        QFETCH(const uint, response);
        for (const QString& method : {u"OpenFile"_s, u"SaveFile"_s}) {
            Reply r = call(method, QString::fromLatin1(QTest::currentDataTag()), {});
            r.waitForFinished();
            QVERIFY(!r.isError());
            QCOMPARE(r.argumentAt<0>(), response);
            QVERIFY(r.argumentAt<1>().isEmpty());
        }
    }

    void notInstalled() {
        service_->terminate();
        QVERIFY(service_->waitForFinished());
        startService(u"/nowhere"_s);
        Reply r = call(u"OpenFile"_s, u"x"_s, {});
        r.waitForFinished();
        QVERIFY(!r.isError());
        QCOMPARE(r.argumentAt<0>(), 2u);
    }

    void withdrawn_data() {
        QTest::addColumn<int>("limit");
        QTest::newRow("wait") << 2000;
        QTest::newRow("stubborn") << 6000;  // killed in the end
    }
    void withdrawn() {
        QFETCH(const int, limit);
        QString handle;
        Reply r = call(u"OpenFile"_s, QString::fromLatin1(QTest::currentDataTag()), {}, &handle);
        QTRY_COMPARE(logged().size(), 1);
        const pid_t pid = onlyPid();
        QVERIFY(!gone(pid));
        QDBusPendingReply<> closed = close(handle);
        closed.waitForFinished();
        QVERIFY(!closed.isError());
        r.waitForFinished();
        QCOMPARE(r.argumentAt<0>(), 2u);
        QTRY_VERIFY_WITH_TIMEOUT(gone(pid), limit);
        QDBusPendingReply<> again = close(handle);  // the object is gone as well
        again.waitForFinished();
        QVERIFY(again.isError());
    }

    void withdrawnAtOnce() {
        QString handle;
        Reply r = call(u"OpenFile"_s, u"wait"_s, {}, &handle);
        close(handle).waitForFinished();
        r.waitForFinished();
        QCOMPARE(r.argumentAt<0>(), 2u);
        QTest::qWait(300);  // for a Filer that would still come up
        for (const QString& f : logged()) QTRY_VERIFY(gone(f.section(u'.', 0, 0).toInt()));
    }

    void twoAtOnce() {
        answerWith("{'uris':['file:///tmp/a']}");
        QString handle;
        QDBusPendingCallWatcher first(call(u"OpenFile"_s, u"wait"_s, {}, &handle));
        QTRY_COMPARE(logged().size(), 1);
        const pid_t pid = onlyPid();
        Reply second = call(u"SaveFile"_s, u"x"_s, {});
        second.waitForFinished();
        QCOMPARE(second.argumentAt<0>(), 0u);
        QCoreApplication::processEvents();
        QVERIFY(!first.isFinished());
        QVERIFY(!gone(pid));
        close(handle).waitForFinished();
        QTRY_VERIFY(first.isFinished());
    }

    void callerVanished() {
        {
            const QDBusConnection other = QDBusConnection::connectToBus(bus_.address(), u"other"_s);
            call(u"OpenFile"_s, u"wait"_s, {}, nullptr, &other);
            QTRY_COMPARE(logged().size(), 1);
        }
        const pid_t pid = onlyPid();
        QVERIFY(!gone(pid));
        QDBusConnection::disconnectFromBus(u"other"_s);
        QTRY_VERIFY(gone(pid));
    }

    void sameHandleTwice() {
        QString handle;
        const QDBusPendingCall first = call(u"OpenFile"_s, u"wait"_s, {}, &handle);
        QTRY_COMPARE(logged().size(), 1);
        --handles_;
        Reply second = call(u"OpenFile"_s, u"wait"_s, {});
        second.waitForFinished();
        QVERIFY(second.isError());
        QVERIFY(!close(handle).isError());  // still the first one's
    }

    // Options of a wrong type are as good as none.
    void nonsense() {
        answerWith("{'uris':['file:///tmp/a']}");
        Reply r = call(u"OpenFile"_s, u"x"_s,
                       {{u"filters"_s, u"*.png"_s},
                        {u"current_filter"_s, QVariant::fromValue(QList<StringPair>{{u"a"_s, u"b"_s}})},
                        {u"choices"_s, 5},
                        {u"multiple"_s, u"yes"_s},
                        {u"current_folder"_s, QByteArray("relative\0", 9)}});
        r.waitForFinished();
        QCOMPARE(r.argumentAt<0>(), 0u);
        QVERIFY(!request().contains(u"filters"_s));
        QVERIFY(!request().contains(u"folder"_s));
        QCOMPARE(request()[u"multiple"_s].toBool(), false);
    }
};

QTEST_GUILESS_MAIN(TestFileChooser)
#include "tst_filechooser.moc"
