// A bus of our own with nothing on it, so tests never reach the session.
#pragma once

#include <QFile>
#include <QProcess>
#include <QTemporaryDir>

#include <signal.h>
#include <sys/prctl.h>

class PrivateBus {
public:
    bool start() {
        QFile conf(dir_.filePath(QStringLiteral("bus.conf")));
        if (!conf.open(QIODevice::WriteOnly)) return false;
        conf.write("<busconfig><type>session</type><listen>unix:dir=" + QFile::encodeName(dir_.path()) +
                   "</listen><policy context=\"default\"><allow send_destination=\"*\" eavesdrop=\"true\"/>"
                   "<allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>");
        conf.close();
        // Not left over when the test crashes: ctest would wait for it forever.
        daemon_.setChildProcessModifier([] { prctl(PR_SET_PDEATHSIG, SIGTERM); });
        daemon_.start(QStringLiteral("dbus-daemon"), {QStringLiteral("--nofork"), QStringLiteral("--print-address"), QStringLiteral("--config-file=") + conf.fileName()});
        if (!daemon_.waitForReadyRead(5000)) return false;
        address_ = QString::fromLatin1(daemon_.readLine().trimmed());
        return !address_.isEmpty();
    }
    ~PrivateBus() {
        daemon_.terminate();
        daemon_.waitForFinished(5000);
    }
    QString address() const { return address_; }

private:
    QTemporaryDir dir_;
    QProcess daemon_;
    QString address_;
};
