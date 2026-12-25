// The real service, with scripts in place of our window and of Filer.
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusUnixFileDescriptor>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include "appinfo.h"
#include "bustypes.h"
#include "privatebus.h"

using namespace Qt::StringLiterals;

static const QString kDesktop = u"/org/freedesktop/portal/desktop"_s;

class TestPrinting : public QObject {
    Q_OBJECT
    PrivateBus bus_;
    std::unique_ptr<QTemporaryDir> tmp_;
    std::unique_ptr<QProcess> service_;
    QDBusConnection me_{QString()};
    int count_ = 0;

    struct Answer {
        uint response = 99;
        QVariantMap results;
    };
    using Pending = std::unique_ptr<QDBusPendingCallWatcher>;
    QString request() { return kDesktop + u"/request/%1/t%2"_s.arg(me_.baseService().sliced(1).replace(u'.', u'_')).arg(++count_); }
    Pending send(const QString& path, const QString& interface, const QString& method, const QVariantList& args) {
        QDBusMessage m = QDBusMessage::createMethodCall(QStringLiteral(BUS_NAME), path, interface, method);
        m.setArguments(args);
        return std::make_unique<QDBusPendingCallWatcher>(me_.asyncCall(m, 8000));
    }
    static Answer wait(const Pending& p) {
        if (!QTest::qWaitFor([&] { return p->isFinished(); }, 9000) || p->reply().type() == QDBusMessage::ErrorMessage) return {98, {}};
        return {p->reply().arguments().value(0).toUInt(), qdbus_cast<QVariantMap>(p->reply().arguments().value(1))};
    }
    Pending prepare(const QVariantMap& options = {}, const QString& title = u"Invoice"_s, const QString& app = u"org.example.App"_s, QString* handle = nullptr) {
        const QString r = request();
        if (handle) *handle = r;
        const QVariantMap settings{{u"resolution"_s, u"300"_s}}, setup{{u"Width"_s, 210.0}, {u"Height"_s, 297.0}};
        return send(kDesktop, u"org.freedesktop.impl.portal.Print"_s, u"PreparePrint"_s,
                    {QVariant::fromValue(QDBusObjectPath(r)), app, QString(), title, settings, setup, options});
    }
    Pending print(int fd, const QVariantMap& options = {}, const QString& app = u"org.example.App"_s, QString* handle = nullptr, const QString& title = u"Invoice"_s) {
        const QString r = request();
        if (handle) *handle = r;
        return send(kDesktop, u"org.freedesktop.impl.portal.Print"_s, u"Print"_s,
                    {QVariant::fromValue(QDBusObjectPath(r)), app, QString(), title, QVariant::fromValue(QDBusUnixFileDescriptor(fd)), options});
    }
    void put(const QString& name, QByteArray text) {  // with ' for "
        QFile f(tmp_->filePath(name));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text.replace('\'', '"'));
    }
    QString target(const QString& name = u"out.pdf"_s) const { return tmp_->filePath(u"docs/"_s + name); }
    void saveTo(const QString& path) { put(u"answer"_s, "{'filter':0,'uris':['file://" + path.toUtf8().toPercentEncoding("/") + "']}"); }
    int document(const QByteArray& body) {  // written and still standing at its end, as programs do
        QFile f(tmp_->filePath(u"document"_s));
        if (!f.open(QIODevice::ReadWrite | QIODevice::Truncate)) return -1;
        f.write(body);
        f.flush();
        return dup(f.handle());
    }
    QByteArray read(const QString& path) const {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("none");
    }
    QList<QJsonObject> asked(const QString& kind) const {
        QList<QJsonObject> out;
        for (const QFileInfo& i : QDir(tmp_->path()).entryInfoList({u"*."_s + kind}, QDir::Files, QDir::Time | QDir::Reversed)) out << QJsonDocument::fromJson(read(i.filePath())).object();
        return out;
    }
    static constexpr const char* kAgreed = "{'settings':{'orientation':'landscape','resolution':'300'},'setup':{'Width':210,'Height':297.5,'Name':'iso_a4'}}\n";

private slots:
    void initTestCase() {
        registerBusTypes();
        QVERIFY(bus_.start());
        me_ = QDBusConnection::connectToBus(bus_.address(), u"me"_s);
    }
    void init() {
        tmp_ = std::make_unique<QTemporaryDir>();
        QVERIFY(QDir(tmp_->path()).mkdir(u"docs"_s));
        service_ = std::make_unique<QProcess>();
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(u"DBUS_SESSION_BUS_ADDRESS"_s, bus_.address());
        env.insert(u"XDG_RUNTIME_DIR"_s, tmp_->path());
        env.insert(u"FAKE_LOG"_s, tmp_->path());
        env.insert(u"SAUSE_PORTAL_PRINT"_s, QStringLiteral(FAKE_DIR) + u"/print"_s);
        env.insert(u"PATH"_s, QStringLiteral(FAKE_DIR) + u":/usr/bin:/bin"_s);
        service_->setProcessEnvironment(env);
        service_->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        service_->start(QStringLiteral(SERVICE_BINARY), QStringList());
        QTRY_VERIFY(me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
        saveTo(target());
    }
    void cleanup() {
        QCOMPARE(service_->state(), QProcess::Running);
        service_->terminate();
        QVERIFY(service_->waitForFinished());
        QTRY_VERIFY(!me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
        for (const QString& f : QDir(tmp_->path()).entryList({u"*.asked"_s, u"*.json"_s})) ::kill(f.section(u'.', 0, 0).toInt(), SIGKILL);
        QCOMPARE(QDir(tmp_->filePath(u"docs"_s)).entryList({u".sause*"_s}, QDir::Files | QDir::Hidden), QStringList());  // nothing half done
    }

    void wholeWay() {
        put(u"window"_s, kAgreed);
        const Answer a = wait(prepare({{u"has_current_page"_s, true}}));
        QCOMPARE(a.response, 0u);
        const QJsonObject q = asked(u"asked"_s).value(0);
        QCOMPARE(q[u"document"_s].toString(), u"Invoice"_s);
        QCOMPARE(q[u"format"_s].toString(), u"pdf"_s);
        QCOMPARE(q[u"current"_s].toBool(), true);
        QCOMPARE(q[u"selection"_s].toBool(), false);
        QCOMPARE(q[u"settings"_s][u"resolution"_s].toString(), u"300"_s);
        QCOMPARE(q[u"setup"_s][u"Height"_s].toDouble(), 297.0);
        const QJsonObject f = asked(u"json"_s).value(0);
        QCOMPARE(f[u"mode"_s].toString(), u"save"_s);
        QCOMPARE(f[u"name"_s].toString(), u"Invoice.pdf"_s);
        const QVariantMap settings = *option<QVariantMap>(a.results, u"settings"_s), setup = *option<QVariantMap>(a.results, u"page-setup"_s);
        QCOMPARE(settings[u"orientation"_s], QVariant(u"landscape"_s));
        QCOMPARE(setup[u"Width"_s].metaType(), QMetaType::fromType<double>());  // GTK takes nothing else
        QCOMPARE(setup[u"Width"_s].toDouble(), 210.0);
        QVERIFY(!QFile::exists(target()));  // nothing is there before the document is

        const QVariant token = a.results[u"token"_s];
        QVERIFY(token.toUInt() != 0);
        QCOMPARE(wait(print(document("%PDF-1.7 first"), {{u"token"_s, token}})).response, 0u);
        QCOMPARE(read(target()), "%PDF-1.7 first");
        QCOMPARE(asked(u"json"_s).size(), 1);  // no second question
        struct stat st;
        QCOMPARE(stat(QFile::encodeName(target()).constData(), &st), 0);
        QVERIFY(st.st_mode & S_IRUSR && !(st.st_mode & S_IXUSR));

        put(u"answer"_s, "garbage");
        QCOMPARE(wait(print(document("%PDF again"), {{u"token"_s, token}})).response, 2u);  // it was good for one
        QCOMPARE(read(target()), "%PDF-1.7 first");
    }

    void titleThatSaysNothing() {
        put(u"window"_s, kAgreed);
        QCOMPARE(wait(prepare({}, u"Print"_s)).response, 0u);
        QCOMPARE(asked(u"asked"_s)[0][u"document"_s].toString(), QString());
        QCOMPARE(asked(u"json"_s)[0][u"name"_s].toString(), u"Document.pdf"_s);
    }

    void tokenOfAnother() {
        put(u"window"_s, kAgreed);
        const QVariant token = wait(prepare()).results[u"token"_s];
        put(u"answer"_s, "garbage");  // so a question ends in a failure
        QCOMPARE(wait(print(document("%PDF"), {{u"token"_s, token}}, u"org.example.Thief"_s)).response, 2u);
        QCOMPARE(asked(u"json"_s).size(), 2);
        QVERIFY(!QFile::exists(target()));
        QCOMPARE(wait(print(document("%PDF mine"), {{u"token"_s, token}})).response, 0u);
        QCOMPARE(read(target()), "%PDF mine");
    }

    void withoutPreparing_data() {
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("name");
        QTest::newRow("pdf") << QByteArray("%PDF-1.4") << u"a/b"_s << u"a_b.pdf"_s;
        QTest::newRow("postscript") << QByteArray("%!PS-Adobe") << u"x"_s << u"x.ps"_s;
        QTest::newRow("no name") << QByteArray("%PDF-1.4") << u" .. "_s << u"Document.pdf"_s;
        QTest::newRow("has its ending") << QByteArray("%PDF-1.4") << u"Счёт.PDF"_s << u"Счёт.PDF"_s;
    }
    void withoutPreparing() {
        QFETCH(const QByteArray, body);
        QFETCH(const QString, title);
        QCOMPARE(wait(print(document(body), {}, u"a"_s, nullptr, title)).response, 0u);
        QTEST(asked(u"json"_s).value(0)[u"name"_s].toString(), "name");
        QVERIFY(asked(u"asked"_s).isEmpty());  // there is nothing to set any more
        QCOMPARE(read(target()), body);
    }

    void replacesKeepingRights() {
        put(u"docs/out.pdf"_s, "old");
        QVERIFY(QFile::setPermissions(target(), QFile::ReadOwner | QFile::WriteOwner));
        QCOMPARE(wait(print(document("%PDF new"))).response, 0u);
        QCOMPARE(read(target()), "%PDF new");
        QCOMPARE(QFile::permissions(target()) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
    }

    void refused() {
        put(u"window"_s, "refuse\n");
        QCOMPARE(wait(prepare()).response, 1u);
        QVERIFY(asked(u"json"_s).isEmpty());
        put(u"window"_s, "crash\n");
        QCOMPARE(wait(prepare()).response, 2u);
        put(u"window"_s, "{'settings':5}\n");
        QCOMPARE(wait(prepare()).response, 2u);
        QCOMPARE(wait(prepare({{u"supported_output_file_formats"_s, QStringList{u"ps"_s}}}, u"cancel"_s)).response, 1u);
        QCOMPARE(asked(u"asked"_s).last()[u"format"_s].toString(), u"ps"_s);
    }

    // Cancel in Filer leads back to our window, which still knows everything.
    void backFromFiler() {
        put(u"window"_s, QByteArray(kAgreed) + "refuse\n");
        // The script of Filer cancels only for this name of a file.
        QFile script(tmp_->filePath(u"filer"_s));
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write("#!/bin/sh\ncat > \"$FAKE_LOG/$$.json\"\nexit 1\n");
        script.close();
        QVERIFY(script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        service_->terminate();
        QVERIFY(service_->waitForFinished());
        QTRY_VERIFY(!me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
        QProcessEnvironment env = service_->processEnvironment();
        env.insert(u"PATH"_s, tmp_->path() + u":/usr/bin:/bin"_s);
        service_->setProcessEnvironment(env);
        service_->start();
        QTRY_VERIFY(me_.interface()->isServiceRegistered(QStringLiteral(BUS_NAME)));
        QCOMPARE(wait(prepare()).response, 1u);
        const QList<QJsonObject> all = asked(u"asked"_s);
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[1][u"settings"_s][u"orientation"_s].toString(), u"landscape"_s);
        QCOMPARE(all[1][u"setup"_s][u"Height"_s].toDouble(), 297.5);
        QCOMPARE(all[1][u"document"_s], all[0][u"document"_s]);
    }

    void withdrawn() {
        put(u"window"_s, "wait\n");
        QString handle;
        const Pending p = prepare({}, u"x"_s, {}, &handle);
        QTRY_COMPARE(asked(u"asked"_s).size(), 1);
        QCOMPARE(asked(u"asked"_s)[0][u"pid"_s].toInteger(), QCoreApplication::applicationPid());  // the portal gave no name
        const pid_t pid = QDir(tmp_->path()).entryList({u"*.asked"_s})[0].section(u'.', 0, 0).toInt();
        const Pending c = send(handle, u"org.freedesktop.impl.portal.Request"_s, u"Close"_s, {});
        QCOMPARE(wait(p).response, 2u);
        QTRY_VERIFY(::kill(pid, 0) != 0);
    }

    // A document that never ends, and then is not wanted any more.
    void withdrawnWhileWriting() {
        put(u"docs/out.pdf"_s, "old");
        int ends[2];
        QCOMPARE(pipe(ends), 0);
        QCOMPARE(::write(ends[1], "%PDF half", 9), 9);
        QString handle;
        const Pending p = print(ends[0], {}, u"a"_s, &handle);
        QTRY_COMPARE(QDir(tmp_->filePath(u"docs"_s)).entryList({u".sause*"_s}, QDir::Files | QDir::Hidden).size(), 1);
        const Pending other = print(document("%PDF other"));  // is not held up
        QCOMPARE(wait(other).response, 0u);
        const Pending c = send(handle, u"org.freedesktop.impl.portal.Request"_s, u"Close"_s, {});
        QCOMPARE(wait(p).response, 2u);
        ::close(ends[0]);
        ::close(ends[1]);
        QTRY_COMPARE(QDir(tmp_->filePath(u"docs"_s)).entryList({u".sause*"_s}, QDir::Files | QDir::Hidden).size(), 0);
        QCOMPARE(read(target()), "%PDF other");
    }

    void nowhereToWrite() {
        saveTo(tmp_->filePath(u"missing/out.pdf"_s));
        QCOMPARE(wait(print(document("%PDF"))).response, 2u);
        saveTo(u"/proc/out.pdf"_s);
        QCOMPARE(wait(print(document("%PDF"))).response, 2u);
    }
};

QTEST_GUILESS_MAIN(TestPrinting)
#include "tst_printing.moc"
