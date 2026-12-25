#include "writer.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <QCoreApplication>
#include <QMetaObject>
#include <cerrno>
#include <thread>

static int copy(int from, int to, const std::atomic_bool& stop) {
    char room[1 << 16];
    for (;;) {
        if (stop) return ECANCELED;
        const ssize_t got = read(from, room, sizeof room);
        if (got == 0) return 0;
        if (got < 0) {
            if (errno == EINTR) continue;
            return errno;
        }
        for (ssize_t done = 0; done < got;) {
            const ssize_t put = write(to, room + done, size_t(got - done));
            if (put < 0 && errno != EINTR) return errno;
            if (put > 0) done += put;
        }
    }
}

static int write(int from, const QByteArray& path, const std::atomic_bool& stop) {
    // Programs may hand over the file they have just written, still standing at its end.
    if (lseek(from, 0, SEEK_CUR) > 0) lseek(from, 0, SEEK_SET);
    QByteArray temp = path.first(path.lastIndexOf('/') + 1) + ".sause-print-XXXXXX";
    const int to = mkostemp(temp.data(), O_CLOEXEC);
    if (to < 0) return errno;
    int error = copy(from, to, stop);
    struct stat old;
    const mode_t mask = umask(0);  // cannot be asked for without setting it
    umask(mask);
    if (!error && fchmod(to, stat(path.constData(), &old) == 0 ? old.st_mode & 0777 : 0666 & ~mask) != 0 && errno != EPERM && errno != ENOTSUP) error = errno;
    if (!error && fsync(to) != 0 && errno != EINVAL) error = errno;
    if (close(to) != 0 && !error) error = errno;
    if (!error && stop) error = ECANCELED;
    if (!error && rename(temp.constData(), path.constData()) != 0) error = errno;
    if (error) unlink(temp.constData());
    return error;
}

void writer::save(const QDBusUnixFileDescriptor& from, const QByteArray& path, std::shared_ptr<std::atomic_bool> stop, std::function<void(int)> then) {
    std::thread([from, path, stop = std::move(stop), then = std::move(then)] {
        const int error = from.isValid() ? write(from.fileDescriptor(), path, *stop) : EBADF;
        QMetaObject::invokeMethod(qApp, [then, error] { then(error); });
    }).detach();
}

QByteArray writer::kindOf(const QDBusUnixFileDescriptor& file) {
    struct stat s;
    // Only of real files: anything else could keep us waiting.
    if (!file.isValid() || fstat(file.fileDescriptor(), &s) != 0 || !S_ISREG(s.st_mode)) return {};
    char head[5] = {};
    if (pread(file.fileDescriptor(), head, 4, 0) != 4) return {};
    return qstrncmp(head, "%PDF", 4) == 0 ? "pdf" : qstrncmp(head, "%!PS", 4) == 0 ? "ps" : "";
}
