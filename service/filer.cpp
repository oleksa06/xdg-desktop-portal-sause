#include "filer.h"

#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QTimer>

using namespace Qt::StringLiterals;

constexpr int kKillMs = 3000;

// What a service of systemd starts dies with it. Filer gets a scope of its own,
// or a restart of the portal would close it and cut off the clouds connected in it.
static bool isService() {
    QFile group(u"/proc/self/cgroup"_s);
    return group.open(QIODevice::ReadOnly) && group.readAll().trimmed().endsWith(".service");
}

void Filer::start(const QJsonObject& request) {
    const QString filer = QStandardPaths::findExecutable(u"filer"_s);
    if (filer.isEmpty()) {
        qWarning("filer is not installed");
        QMetaObject::invokeMethod(this, [this] { finish({}); }, Qt::QueuedConnection);
        return;
    }
    QString program = filer;
    QStringList args{u"--choose"_s, u"-"_s};
    if (const QString run = isService() ? QStandardPaths::findExecutable(u"systemd-run"_s) : QString(); !run.isEmpty()) {
        program = run;  // becomes Filer itself once the scope is there, so the process stays the same
        args = QStringList{u"--user"_s, u"--scope"_s, u"--collect"_s, u"--quiet"_s, u"--"_s, filer} + args;
    }
    connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) { finish(read(code, status)); });
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;  // the others end in finished()
        qWarning().noquote() << "Filer did not start:" << process_.errorString();
        finish({});
    }, Qt::QueuedConnection);
    process_.start(program, args);
    process_.write(QJsonDocument(request).toJson(QJsonDocument::Compact));
    process_.closeWriteChannel();
}

void Filer::stop() {
    if (std::exchange(done_, true)) return;
    if (process_.state() == QProcess::NotRunning) return deleteLater();
    connect(&process_, &QProcess::finished, this, &QObject::deleteLater);
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) deleteLater();
    });
    // Only Filer, not its scope: what it has connected stays.
    process_.terminate();
    QTimer::singleShot(kKillMs, &process_, &QProcess::kill);
}

Filer::Answer Filer::read(int code, QProcess::ExitStatus status) {
    const QByteArray errors = process_.readAllStandardError();
    if (!done_ && !errors.isEmpty()) fputs(errors.constData(), stderr);
    if (status != QProcess::NormalExit) return {};
    // systemd-run also ends with 1 when it cannot make a scope. That is not an answer of the user.
    if (code == 1 && !errors.startsWith("Failed to ")) return {Cancelled, {}, -1};
    if (code != 0) return {};

    const QJsonDocument doc = QJsonDocument::fromJson(process_.readAllStandardOutput());
    Answer out;
    for (const QJsonValue& v : doc[u"uris"_s].toArray())
        if (const QByteArray uri = v.toString().toUtf8(); uri.startsWith("file:///")) out.uris << uri;
    if (out.uris.isEmpty()) return {};
    out.filter = doc[u"filter"_s].toInt(-1);
    out.outcome = Chosen;
    return out;
}

void Filer::finish(const Answer& answer) {
    if (std::exchange(done_, true)) return;
    if (answer.outcome == Failed) qWarning("Filer gave no answer");
    emit finished(answer);
    deleteLater();
}
