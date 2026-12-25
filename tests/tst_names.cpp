#include <limits.h>
#include <unistd.h>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "names.h"

using namespace Qt::StringLiterals;

class TestNames : public QObject {
    Q_OBJECT

private slots:
    void bytes() {
        QCOMPARE(names::fromBus(QByteArray("/a\0", 3)), "/a");
        QCOMPARE(names::fromBus("/a"), "/a");
        QCOMPARE(names::fromBus(""), "");
        const QByteArray odd = "/caf\xe9 100%/#?.txt";
        QCOMPARE(names::toUri(odd), "file:///caf%E9%20100%25/%23%3F.txt");
        QCOMPARE(names::fromUri(names::toUri(odd)), odd);
        QCOMPARE(names::fromUri("https://a/b"), "");
        QCOMPARE(names::fromUri("file://host/b"), "");
        QCOMPARE(names::fromUri("file:///a%00b"), "");
    }

    void plain() {
        QVERIFY(names::isPlain("a.txt") && names::isPlain("\xe9") && names::isPlain("..."));
        for (const QByteArray& bad : {QByteArray(), QByteArray("."), QByteArray(".."), QByteArray("../a"), QByteArray("/a"), QByteArray("a\0b", 3)})
            QVERIFY(!names::isPlain(bad));
    }

    void numbered() {
        QCOMPARE(names::numbered("photo.png", 1), "photo (1).png");
        QCOMPARE(names::numbered("a.tar.gz", 2), "a (2).tar.gz");
        QCOMPARE(names::numbered("README", 1), "README (1)");
        QCOMPARE(names::numbered(".bashrc", 1), ".bashrc (1)");
        const QByteArray longest = QByteArray("\xd1\x8f").repeated(125) + ".png";
        const QByteArray cut = names::numbered(longest, 12);
        QVERIFY(cut.size() <= NAME_MAX);
        QVERIFY(cut.endsWith("\xd1\x8f (12).png"));
    }

    void freePaths() {
        QTemporaryDir tmp;
        const QByteArray dir = QFile::encodeName(tmp.path());
        for (const char* n : {"a.txt", "a (1).txt"}) {
            QFile f(tmp.filePath(QLatin1String(n)));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QCOMPARE(symlink("/nowhere", (dir + "/link").constData()), 0);
        QCOMPARE(names::freePaths(dir, {"a.txt", "b", "b", "link", "\xe9"}),
                 (QByteArrayList{dir + "/a (2).txt", dir + "/b", dir + "/b (1)", dir + "/link (1)", dir + "/\xe9"}));
        QCOMPARE(names::freePaths("/", {"surely-not-there"}), QByteArrayList{"/surely-not-there"});
    }
};

QTEST_GUILESS_MAIN(TestNames)
#include "tst_names.moc"
