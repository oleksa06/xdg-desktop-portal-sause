// The real print window, offscreen.
#include <QGuiApplication>
#include <QJsonDocument>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>

#include "job.h"
#include "pages.h"
#include "palette.h"
#include "setup.h"

using namespace Qt::StringLiterals;

class TestPrintWindow : public QObject {
    Q_OBJECT
    std::unique_ptr<QQmlApplicationEngine> engine_;
    QQuickWindow* win_ = nullptr;
    Job* job_ = nullptr;
    static inline QStringList warnings_;

    void open(const QJsonObject& settings = {}, const QJsonObject& setup = {}, bool current = false) {
        engine_.reset();
        Job::request = {u"zen"_s, u"Invoice"_s, u"pdf"_s, 0, current, current, settings, setup};
        Job::answer.clear();
        engine_ = std::make_unique<QQmlApplicationEngine>();
        setupEngine(*engine_);
        engine_->loadFromModule("Sause.Printing", "Main");
        QVERIFY(!engine_->rootObjects().isEmpty());
        win_ = qobject_cast<QQuickWindow*>(engine_->rootObjects().first());
        job_ = engine_->singletonInstance<Job*>("Sause.Printing", "Job");
        QVERIFY(QTest::qWaitForWindowActive(win_));
    }
    static QQuickItem* holding(QQuickItem* in, const QString& text) {
        for (QQuickItem* i : in->childItems()) {
            if (i->isVisible() && i->property("text").toString() == text) return i;
            if (QQuickItem* found = holding(i, text)) return found;
        }
        return nullptr;
    }
    void click(const QString& text) {
        QQuickItem* i = nullptr;
        QTRY_VERIFY((i = holding(win_->contentItem(), text)));
        QTest::mouseClick(win_, Qt::LeftButton, {}, i->mapToScene(QPointF(i->width() / 2, i->height() / 2)).toPoint());
    }
    static QJsonObject settings() { return QJsonDocument::fromJson(Job::answer)[u"settings"_s].toObject(); }
    static QJsonObject setup() { return QJsonDocument::fromJson(Job::answer)[u"setup"_s].toObject(); }
    bool closed() const { return !win_->isVisible(); }

private slots:
    void initTestCase() {
        qInstallMessageHandler([](QtMsgType t, const QMessageLogContext&, const QString& m) {
            if (t != QtDebugMsg && t != QtInfoMsg) warnings_ << m;
        });
        Palette::setSource(u"/nowhere/palette.json"_s);
    }
    void init() { warnings_.clear(); }
    void cleanup() {
        engine_.reset();
        QVERIFY2(warnings_.isEmpty(), qPrintable(warnings_.join(u" | "_s)));
    }

    void ranges_data() {
        QTest::addColumn<QString>("typed");
        QTest::addColumn<QString>("portal");
        QTest::newRow("one") << u"1"_s << u"0"_s;
        QTest::newRow("some") << u"1-3, 5"_s << u"0-2,4"_s;
        QTest::newRow("spaces and a long dash") << u" 2 – 4 ;7"_s << u"1-3,6"_s;
        QTest::newRow("comma too many") << u"1,2,"_s << u"0,1"_s;
        for (const char* bad : {"", "0", "3-1", "a", "1-", "-3", "1-2-3", "1 2", "99999999999", ",", "0-4"}) QTest::newRow(qPrintable(u"bad "_s + QLatin1String(bad))) << QString::fromLatin1(bad) << QString();
    }
    void ranges() {
        QFETCH(const QString, typed);
        QTEST(pages::toPortal(typed), "portal");
        QCOMPARE(pages::toPeople(u"0-2,4"_s), u"1-3, 5"_s);
        QCOMPARE(pages::toPeople(u"x"_s), QString());
    }

    void asItIs() {
        open({{u"resolution"_s, u"300"_s}, {u"printer"_s, u"HP"_s}, {u"output-uri"_s, u"file:///secret"_s}});
        click(u"Save…"_s);
        QVERIFY(closed());
        QCOMPARE(settings()[u"print-pages"_s].toString(), u"all"_s);
        QCOMPARE(settings()[u"orientation"_s].toString(), u"portrait"_s);
        QCOMPARE(settings()[u"output-file-format"_s].toString(), u"pdf"_s);
        QCOMPARE(settings()[u"resolution"_s].toString(), u"300"_s);  // not known here, not touched
        QVERIFY(!settings().contains(u"printer"_s) && !settings().contains(u"output-uri"_s) && !settings().contains(u"page-ranges"_s));
        QCOMPARE(setup()[u"Name"_s].toString(), u"iso_a4"_s);
        QCOMPARE(setup()[u"Width"_s].toDouble(), 210.0);
        QCOMPARE(setup()[u"MarginTop"_s].toDouble(), 6.35);
    }

    void changed() {
        open();
        click(u"Range"_s);
        for (const char c : {'2', '-', '3'}) QTest::keyClick(win_, c);  // the field has the focus at once
        click(u"Landscape"_s);
        job_->setProperty("paper", int(job_->papers().indexOf(u"A5, 148 × 210 mm"_s)));
        job_->setProperty("perSheet", 2);
        QCOMPARE(job_->summary(), u"A5, landscape, 4 pages on a sheet"_s);
        click(u"Save…"_s);
        QCOMPARE(settings()[u"print-pages"_s].toString(), u"ranges"_s);
        QCOMPARE(settings()[u"page-ranges"_s].toString(), u"1-2"_s);
        QCOMPARE(settings()[u"number-up"_s].toString(), u"4"_s);
        QCOMPARE(settings()[u"orientation"_s].toString(), u"landscape"_s);
        QCOMPARE(setup()[u"Orientation"_s].toString(), u"landscape"_s);
        QCOMPARE(setup()[u"Width"_s].toDouble(), 148.0);  // the paper itself is not turned
        QCOMPARE(settings()[u"paper-format"_s].toString(), u"iso_a5"_s);

        const QJsonObject s = settings(), p = setup();  // and it comes back the same
        open(s, p);
        QCOMPARE(job_->property("range").toString(), u"2-3"_s);
        QCOMPARE(job_->summary(), u"A5, landscape, 4 pages on a sheet"_s);
    }

    void badRange() {
        open();
        click(u"Range"_s);
        QTest::keyClick(win_, Qt::Key_Return);
        QVERIFY(!closed());
        for (const char c : {'3', '-', '1'}) QTest::keyClick(win_, c);
        QTRY_VERIFY(holding(win_->contentItem(), u"Write pages like 1-3, 5"_s));
        click(u"Save…"_s);
        QVERIFY(!closed() && Job::answer.isEmpty());
        click(u"All"_s);
        click(u"Save…"_s);
        QVERIFY(closed());
    }

    void choices() {
        open();
        QVERIFY(!holding(win_->contentItem(), u"Current"_s));
        open({}, {}, true);
        click(u"Selection"_s);
        click(u"Save…"_s);
        QCOMPARE(settings()[u"print-pages"_s].toString(), u"selection"_s);
    }

    void paperOfTheProgram() {
        const QJsonObject own{{u"PPDName"_s, u"Env10"_s}, {u"Width"_s, 105.0}, {u"Height"_s, 241.0}, {u"DisplayName"_s, u"Envelope"_s}, {u"MarginTop"_s, 1.0}, {u"Orientation"_s, u"reverse-landscape"_s}};
        open({}, own);
        click(u"Save…"_s);
        for (const QString& key : own.keys()) QCOMPARE(setup()[key], own[key]);
        open({}, own);
        job_->setProperty("paper", 2);  // behind the own one and A3
        click(u"Portrait"_s);
        click(u"Save…"_s);
        QVERIFY(!setup().contains(u"PPDName"_s));
        QCOMPARE(setup()[u"Name"_s].toString(), u"iso_a4"_s);
        QCOMPARE(setup()[u"Orientation"_s].toString(), u"portrait"_s);
    }

    void chooseByMouseAndKeys() {
        open();
        click(u"A4, 210 × 297 mm"_s);
        click(u"A3, 297 × 420 mm"_s);
        QTRY_COMPARE(job_->property("paper").toInt(), 0);
        QTest::keyClick(win_, Qt::Key_Down);
        QCOMPARE(job_->property("paper").toInt(), 1);
    }

    void refuse() {
        open();
        QTest::keyClick(win_, Qt::Key_Escape);
        QVERIFY(closed() && Job::answer.isEmpty());
        open();
        click(u"Cancel"_s);
        QVERIFY(closed() && Job::answer.isEmpty());
        QProcess p;
        p.start(QStringLiteral(PRINT_BINARY), QStringList());
        p.write("{}");
        p.closeWriteChannel();
        QVERIFY(p.waitForFinished());
        QCOMPARE(p.exitCode(), 2);
    }
};

int main(int argc, char** argv) {
    setupSurface();
    QGuiApplication app(argc, argv);
    setupApplication();
    QGuiApplication::setQuitOnLastWindowClosed(false);
    TestPrintWindow test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_printwindow.moc"
