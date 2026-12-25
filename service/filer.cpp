#include "filer.h"

#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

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
        QMetaObject::invokeMethod(this, [this] {
            emit finished({});
            deleteLater();
        }, Qt::QueuedConnection);
        return;
    }
    QString program = filer;
    QStringList args{u"--choose"_s, u"-"_s};
    if (const QString run = isService() ? QStandardPaths::findExecutable(u"systemd-run"_s) : QString(); !run.isEmpty()) {
        program = run;  // becomes Filer itself once the scope is there, so the process stays the same
        args = QStringList{u"--user"_s, u"--scope"_s, u"--collect"_s, u"--quiet"_s, u"--"_s, filer} + args;
    }
    helper_ = new Helper(this);
    connect(helper_, &Helper::finished, this, [this](const Helper::Result& result) {
        const Answer answer = read(result);
        if (answer.outcome == Failed) qWarning("Filer gave no answer");
        emit finished(answer);
        deleteLater();
    });
    helper_->start(program, args, QJsonDocument(request).toJson(QJsonDocument::Compact));
}

void Filer::stop() {
    disconnect(this, &Filer::finished, nullptr, nullptr);
    if (!helper_) return;
    // Only Filer, not its scope: what it has connected stays.
    connect(helper_, &QObject::destroyed, this, &QObject::deleteLater);
    helper_->stop();
}

Filer::Answer Filer::read(const Helper::Result& result) {
    // systemd-run also ends with 1 when it cannot make a scope. That is not an answer of the user.
    if (result.code == 1 && !result.errors.startsWith("Failed to ")) return {Cancelled, {}, -1};
    if (result.code != 0) return {};

    const QJsonDocument doc = QJsonDocument::fromJson(result.out);
    Answer out;
    for (const QJsonValue& v : doc[u"uris"_s].toArray())
        if (const QByteArray uri = v.toString().toUtf8(); uri.startsWith("file:///")) out.uris << uri;
    if (out.uris.isEmpty()) return {};
    out.filter = doc[u"filter"_s].toInt(-1);
    out.outcome = Chosen;
    return out;
}
