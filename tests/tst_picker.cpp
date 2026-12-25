// The real window of the picker, offscreen, with a made up niri.
#include <QGuiApplication>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>

#include "fakeniri.h"
#include "layout.h"
#include "palette.h"
#include "picker.h"
#include "setup.h"

using namespace Qt::StringLiterals;

class TestPicker : public QObject {
    Q_OBJECT
    std::unique_ptr<FakeNiri> niri_;
    std::unique_ptr<QQmlApplicationEngine> engine_;
    QQuickWindow* win_ = nullptr;
    Picker* picker_ = nullptr;
    static inline QStringList warnings_;

    static QJsonObject w(int id, const QString& app, const QString& title, int used = 0) { return FakeNiri::window(id, app, title, used); }
    static QJsonObject two() {
        return {{u"DP-2"_s, FakeNiri::output(u"DP-2"_s, u"Right"_s, 1920, 0, 2560, 1440, 180)}, {u"DP-3"_s, FakeNiri::output(u"DP-3"_s, u"Left"_s, 0, 0, 1920, 1080, 60)}};
    }
    void open(const PickRequest& request = {u"zen"_s, 0, true, true, true}, int wake = 0) {
        engine_.reset();
        Picker::request = request;
        Picker::answer.clear();
        Picker::wakeAfter = wake;
        engine_ = std::make_unique<QQmlApplicationEngine>();
        setupEngine(*engine_);
        engine_->loadFromModule("Sause.Picker", "Main");
        QVERIFY(!engine_->rootObjects().isEmpty());
        win_ = qobject_cast<QQuickWindow*>(engine_->rootObjects().first());
        picker_ = engine_->singletonInstance<Picker*>("Sause.Picker", "Picker");
        QVERIFY(QTest::qWaitForWindowActive(win_));
        QTRY_COMPARE(picker_->state(), Picker::Ready);
        QTRY_COMPARE(picker_->monitors().size(), niri_->outputs.size());
        if (!wake) QTRY_VERIFY(win_->property("awake").toBool());
    }
    QStringList titles() const {
        QStringList out;
        for (int i = 0; i < picker_->windows()->rowCount(); ++i) out << picker_->windows()->index(i, 0).data(Windows::TitleRole).toString();
        return out;
    }
    static QQuickItem* holding(QQuickItem* in, const QString& text) {
        for (QQuickItem* i : in->childItems()) {
            if (i->isVisible() && i->property("text").toString() == text) return i;
            if (QQuickItem* found = holding(i, text)) return found;
        }
        return nullptr;
    }
    QPoint at(const QString& text) const {
        QQuickItem* i = holding(win_->contentItem(), text);
        return i ? i->mapToScene(QPointF(i->width() / 2, i->height() / 2)).toPoint() : QPoint(-1, -1);
    }
    void click(const QString& text) {
        QTRY_VERIFY(at(text).x() >= 0);
        QTest::mouseClick(win_, Qt::LeftButton, {}, at(text));
    }
    void type(const QString& text) {
        for (const QChar c : text) {
            QKeyEvent press(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, c);
            QCoreApplication::sendEvent(win_, &press);
        }
    }
    void key(Qt::Key k) { QTest::keyClick(win_, k); }
    static QJsonObject answer() { return QJsonDocument::fromJson(Picker::answer).object(); }
    bool closed() const { return !win_->isVisible(); }

private slots:
    void initTestCase() {
        qInstallMessageHandler([](QtMsgType t, const QMessageLogContext&, const QString& m) {
            if (t != QtDebugMsg && t != QtInfoMsg) warnings_ << m;
        });
        Palette::setSource(u"/nowhere/palette.json"_s);
    }
    void init() {
        warnings_.clear();
        niri_ = std::make_unique<FakeNiri>();
        niri_->windows = {w(1, u"kitty"_s, u"old"_s, 1), w(2, u"zen"_s, u"newest"_s, 9), w(3, u"kitty"_s, u"middle"_s, 5)};
        niri_->outputs = two();
    }
    void cleanup() {
        engine_.reset();
        QVERIFY2(warnings_.isEmpty(), qPrintable(warnings_.join(u" | "_s)));
    }

    void startsWithoutChoice() {
        open();
        QCOMPARE(titles(), (QStringList{u"newest"_s, u"middle"_s, u"old"_s}));  // last used first
        QCOMPARE(picker_->chosen(), QString());
        QVERIFY(!picker_->share(true));
        key(Qt::Key_Return);
        key(Qt::Key_Return);
        QVERIFY(!closed());
        QVERIFY(Picker::answer.isEmpty());
        click(u"Share"_s);  // greyed out
        QVERIFY(!closed());
    }

    void chooseAndShare() {
        open();
        click(u"middle"_s);
        QCOMPARE(picker_->chosen(), u"window:3"_s);
        click(u"Share"_s);
        QVERIFY(closed());
        QCOMPARE(answer()[u"source"_s], (QJsonObject{{u"window"_s, 3}, {u"app"_s, u"kitty"_s}, {u"title"_s, u"middle"_s}}));
        QCOMPARE(answer()[u"remember"_s], false);
    }

    void remember() {
        open();
        click(u"Remember for this app"_s);
        click(u"old"_s);
        click(u"Share"_s);
        QCOMPARE(answer()[u"remember"_s], true);
        open({u"zen"_s, 0, true, true, false});
        QVERIFY(!holding(win_->contentItem(), u"Remember for this app"_s));
    }

    void doubleClick() {
        open();
        QTRY_VERIFY(at(u"old"_s).x() >= 0);
        QTest::mouseDClick(win_, Qt::LeftButton, {}, at(u"old"_s));
        QVERIFY(closed());
        QCOMPARE(answer()[u"source"_s][u"window"_s].toInt(), 1);
    }

    void refuse_data() {
        QTest::addColumn<int>("way");
        QTest::newRow("escape") << 0;
        QTest::newRow("button") << 1;
        QTest::newRow("window") << 2;
    }
    void refuse() {
        QFETCH(const int, way);
        open();
        click(u"old"_s);
        if (way == 0) key(Qt::Key_Escape);
        if (way == 1) click(u"Cancel"_s);
        if (way == 2) win_->close();
        QVERIFY(closed());
        QVERIFY(Picker::answer.isEmpty());
    }

    void keys() {
        open();
        key(Qt::Key_Right);
        QCOMPARE(picker_->chosen(), u"window:2"_s);
        key(Qt::Key_Right);
        QCOMPARE(picker_->chosen(), u"window:3"_s);
        key(Qt::Key_Left);
        key(Qt::Key_Left);  // stays at the first one
        QCOMPARE(picker_->chosen(), u"window:2"_s);
        key(Qt::Key_Return);
        QVERIFY(closed());
        QCOMPARE(answer()[u"source"_s][u"window"_s].toInt(), 2);
    }

    void downReachesTheLastLine() {
        niri_->windows = {};
        for (int i = 1; i <= 30; ++i) niri_->windows.append(w(i, u"kitty"_s, u"t%1"_s.arg(i), 100 - i));
        open();
        for (int i = 0; i < 12; ++i) key(Qt::Key_Down);
        QCOMPARE(picker_->rowOf(picker_->chosen()), 28);
        QTRY_VERIFY(at(u"t29"_s).y() > 0 && at(u"t29"_s).y() < win_->height() - 52);  // scrolled into sight
        key(Qt::Key_Up);
        for (int i = 0; i < 3; ++i) key(Qt::Key_Right);
        key(Qt::Key_Down);  // nothing is right below
        QCOMPARE(picker_->rowOf(picker_->chosen()), 29);
        for (int i = 0; i < 12; ++i) key(Qt::Key_Up);
        QVERIFY(picker_->rowOf(picker_->chosen()) < 4);
    }

    void tab() {
        open();
        QStringList seen;
        for (int i = 0; i < 12; ++i) {
            key(Qt::Key_Tab);
            QQuickItem* item = win_->activeFocusItem();
            while (item && item->objectName().isEmpty()) item = item->parentItem();  // a tile stands for its list
            if (item) seen << item->objectName();
            if (!seen.isEmpty() && seen.last() == "grid"_L1 && picker_->chosen().isEmpty()) {
                key(Qt::Key_Right);
                QCOMPARE(picker_->chosen(), u"window:2"_s);
            }
        }
        for (const QString& name : {u"grid"_s, u"kinds"_s, u"search"_s, u"remember"_s, u"cancel"_s, u"share"_s})
            QVERIFY2(seen.contains(name), qPrintable(name + u" is not among "_s + seen.join(u' ')));
    }

    // Somebody is typing when the window comes up, and hits Enter.
    void typingOnDoesNotAgree() {
        open({u"zen"_s, 0, true, true, true}, 400);
        type(u"newest"_s);
        key(Qt::Key_Return);
        key(Qt::Key_Return);
        QCOMPARE(picker_->chosen(), QString());
        QVERIFY(!closed());
        QTRY_VERIFY(win_->property("awake").toBool());
        key(Qt::Key_Return);  // the first one only chooses
        QCOMPARE(picker_->chosen(), u"window:2"_s);
        QVERIFY(!closed());
        key(Qt::Key_Return);
        QVERIFY(closed());
    }

    void listChanges() {
        open();
        click(u"middle"_s);
        niri_->open(w(4, u"kitty"_s, u"another"_s, 50));
        QTRY_COMPARE(titles().size(), 4);
        QCOMPARE(titles().last(), u"another"_s);  // others keep their places
        niri_->open(w(3, u"kitty"_s, u"middle, renamed"_s, 60));
        QTRY_COMPARE(titles()[1], u"middle, renamed"_s);
        niri_->close(2);
        QTRY_COMPARE(titles().size(), 3);
        QCOMPARE(picker_->chosen(), u"window:3"_s);
        niri_->close(3);
        QTRY_COMPARE(titles().size(), 2);
        QCOMPARE(picker_->chosen(), QString());  // and not its neighbour
        QVERIFY(!picker_->share(false));
    }

    void hidesItself() {
        open();
        niri_->open(w(8, u"dev.sause.portal"_s, u"Share Your Screen"_s));
        niri_->open(w(9, u"kitty"_s, u"later"_s));
        QTRY_VERIFY(titles().contains(u"later"_s));
        QCOMPARE(titles().size(), 4);
    }

    void search() {
        open();
        click(u"old"_s);
        type(u"ьшв"_s);  // "mid" on a Russian keyboard
        QCOMPARE(titles(), QStringList{u"middle"_s});
        QCOMPARE(picker_->chosen(), QString());  // it is out of sight now
        key(Qt::Key_Down);
        QCOMPARE(picker_->chosen(), u"window:3"_s);
        key(Qt::Key_Escape);  // first the search
        QVERIFY(!closed());
        QCOMPARE(titles().size(), 3);
        QCOMPARE(picker_->chosen(), u"window:3"_s);
        type(u"zen new"_s);  // the name of the program counts as well
        QCOMPARE(titles(), QStringList{u"newest"_s});
    }

    void screens() {
        open();
        click(u"old"_s);
        click(u"Screens"_s);
        QCOMPARE(picker_->chosen(), QString());
        key(Qt::Key_Right);
        QCOMPARE(picker_->chosen(), u"monitor:DP-3"_s);  // the left one, as they stand
        key(Qt::Key_Right);
        QCOMPARE(picker_->chosen(), u"monitor:DP-2"_s);
        niri_->moveMonitors({{u"DP-3"_s, two()[u"DP-3"_s]}});
        QTRY_COMPARE(picker_->monitors().size(), 1);
        QCOMPARE(picker_->chosen(), QString());
        click(u"DP-3"_s);
        key(Qt::Key_Return);
        QCOMPARE(answer()[u"source"_s], (QJsonObject{{u"monitor"_s, u"DP-3"_s}}));
    }

    void onlyWhatWasAskedFor() {
        open({u"zen"_s, 0, true, false, true});
        QVERIFY(!holding(win_->contentItem(), u"Newest"_s));
        QCOMPARE(at(u"DP-2"_s), QPoint(-1, -1));
        picker_->setChosen(u"monitor:DP-2"_s);
        QCOMPARE(picker_->chosen(), QString());
        open({u"zen"_s, 0, false, true, true});
        QCOMPARE(at(u"old"_s), QPoint(-1, -1));
        picker_->setChosen(u"window:1"_s);
        QCOMPARE(picker_->chosen(), QString());
    }

    void niriGoes() {
        open();
        click(u"old"_s);
        niri_->die();
        QTRY_COMPARE(picker_->state(), Picker::Lost);
        QCOMPARE(picker_->chosen(), QString());
        QTRY_VERIFY(at(u"niri does not answer"_s).x() >= 0);
        QCOMPARE(at(u"old"_s), QPoint(-1, -1));
    }

    void names() {
        QCOMPARE(harmless(u"a\nb\u202Ec  d"_s), u"a bc d"_s);
        open({QString(), 0, true, true, false});
        QTRY_COMPARE(picker_->question(), u"An unknown program wants to share your screen"_s);
        open({u"org.example.<b>Nowhere"_s, 0, true, true, false});
        QCOMPARE(picker_->question(), u"org.example.<b>Nowhere wants to share your screen"_s);
        QVERIFY(layout::otherLayouts(u"яут"_s).contains(u"zen"_s));
    }

    // The portal does not know who asks, only the process.
    void knownByProcess() {
        niri_->windows.append(FakeNiri::window(5, u"com.example.Asker"_s, u"x"_s, 0, 4242));
        open({QString(), 4242, true, true, false});
        QTRY_COMPARE(picker_->question(), u"com.example.Asker wants to share your screen"_s);
        QVERIFY(holding(win_->contentItem(), picker_->question()));
        open({QString(), QCoreApplication::applicationPid(), true, true, false});  // without a window
        QTRY_COMPARE(picker_->question(), u"tst_picker wants to share your screen"_s);
        open({QString(), 999999999, true, true, false});
        QTRY_COMPARE(picker_->question(), u"An unknown program wants to share your screen"_s);
        open({u"org.example.Real"_s, 4242, true, true, false});  // the portal is right
        QCOMPARE(picker_->question(), u"org.example.Real wants to share your screen"_s);
    }

    void program_data() {
        QTest::addColumn<QByteArray>("request");
        QTest::newRow("nothing") << QByteArray();
        QTest::newRow("no json") << QByteArray("hello");
        QTest::newRow("wants nothing") << QByteArray("{'app':'zen'}").replace('\'', '"');
    }
    void program() {
        QFETCH(const QByteArray, request);
        QProcess p;
        p.start(QStringLiteral(PICKER_BINARY), QStringList());
        p.write(request);
        p.closeWriteChannel();
        QVERIFY(p.waitForFinished());
        QCOMPARE(p.exitCode(), 2);
        QVERIFY(p.readAllStandardOutput().isEmpty());
    }
};

int main(int argc, char** argv) {
    setupSurface();
    QGuiApplication app(argc, argv);
    setupApplication();
    QGuiApplication::setQuitOnLastWindowClosed(false);
    TestPicker test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_picker.moc"
