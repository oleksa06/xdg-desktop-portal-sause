#include "helper.h"

#include <QDebug>
#include <QTimer>

constexpr int kKillMs = 3000;

void Helper::start(const QString& program, const QStringList& args, const QByteArray& input) {
    connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        Result r{status == QProcess::NormalExit ? code : -1, process_.readAllStandardOutput(), process_.readAllStandardError()};
        if (!done_ && !r.errors.isEmpty()) fputs(r.errors.constData(), stderr);
        finish(r);
    });
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;  // the others end in finished()
        qWarning().noquote() << process_.program() << "did not start:" << process_.errorString();
        finish({});
    }, Qt::QueuedConnection);
    process_.start(program, args);
    process_.write(input);
    process_.closeWriteChannel();
}

void Helper::stop() {
    if (std::exchange(done_, true)) return;
    if (process_.state() == QProcess::NotRunning) return deleteLater();
    connect(&process_, &QProcess::finished, this, &QObject::deleteLater);
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) deleteLater();
    });
    process_.terminate();
    QTimer::singleShot(kKillMs, &process_, &QProcess::kill);
}

void Helper::finish(const Result& result) {
    if (std::exchange(done_, true)) return;
    emit finished(result);
    deleteLater();
}
