#include "printing.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QRandomGenerator>
#include <QTimer>
#include <chrono>
#include <cstring>

#include "appinfo.h"
#include "bustypes.h"
#include "filer.h"
#include "helper.h"
#include "names.h"
#include "program.h"
#include "request.h"
#include "writer.h"

using namespace Qt::StringLiterals;

constexpr auto kTokenLives = std::chrono::hours(1);  // a program may take its time to draw a book
constexpr int kNameMost = 120;

static QString window() {
    if (const QString other = qEnvironmentVariable("SAUSE_PORTAL_PRINT"); !other.isEmpty()) return other;  // of the tests
    return QStringLiteral(PRINT_PATH);
}

// Settings are all text, the page setup has numbers. Anything else means nothing to anybody.
static QJsonObject plain(const QVariantMap& map) {
    QJsonObject out;
    for (auto it = map.begin(); it != map.end(); ++it) {
        if (it->metaType() == QMetaType::fromType<QString>()) out[it.key()] = it->toString();
        else if (it->metaType() == QMetaType::fromType<double>()) out[it.key()] = it->toDouble();
    }
    return out;
}
static QVariantMap typed(const QJsonObject& json) {
    QVariantMap out;
    for (auto it = json.begin(); it != json.end(); ++it) {
        if (it->isString()) out[it.key()] = it->toString();
        else if (it->isDouble()) out[it.key()] = it->toDouble();
    }
    return out;
}

// What this program can make, PDF if possible.
static QString formatOf(const QVariantMap& options) {
    const auto all = option<QStringList>(options, u"supported_output_file_formats"_s);
    if (!all || all->isEmpty()) return u"pdf"_s;
    for (const QString& f : {u"pdf"_s, u"ps"_s, u"svg"_s})
        if (all->contains(f, Qt::CaseInsensitive)) return f;
    return {};
}

uint Printing::PreparePrint(const QDBusObjectPath& handle, const QString& app, const QString&, const QString& title, const QVariantMap& settings,
                            const QVariantMap& pageSetup, const QVariantMap& options, const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    const QString format = formatOf(options);
    if (format.isEmpty()) {
        request->answer(Request::Failed);
        return 0;
    }
    QString document = option<QString>(settings, u"output-basename"_s).value_or(QString());
    // Many programs send the title of a window instead of a name.
    static const QStringList nothing{u"print"_s, u"print…"_s, u"print..."_s, u"печать"_s, u"drucken"_s, u"друк"_s};
    if (document.isEmpty() && !nothing.contains(title.trimmed().toLower())) document = title;
    const QJsonObject question{{u"app"_s, app}, {u"document"_s, document}, {u"format"_s, format},
                               {u"current"_s, option<bool>(options, u"has_current_page"_s).value_or(false)},
                               {u"selection"_s, option<bool>(options, u"has_selected_pages"_s).value_or(false)},
                               {u"settings"_s, plain(settings)}, {u"setup"_s, plain(pageSetup)}};
    if (!app.isEmpty()) openWindow(request, app, question);
    else program::findProcess(bus_, request, handle.path(), [this, request, app, question](qint64 pid) {
        QJsonObject known = question;
        known[u"pid"_s] = pid;
        openWindow(request, app, known);
    });
    return 0;
}

void Printing::openWindow(Request* request, const QString& app, const QJsonObject& question) {
    auto* helper = new Helper(this);
    connect(request, &Request::withdrawn, helper, &Helper::stop);
    connect(helper, &Helper::finished, request, [this, request, app, question](const Helper::Result& result) {
        if (result.code != 0) return request->answer(result.code == 1 ? Request::Cancelled : Request::Failed);
        const QJsonDocument doc = QJsonDocument::fromJson(result.out);
        const QJsonObject settings = doc[u"settings"_s].toObject(), setup = doc[u"setup"_s].toObject();
        if (settings.isEmpty() || setup.isEmpty()) {
            qWarning("The window gave no usable answer");
            return request->answer(Request::Failed);
        }
        choosePlace(request, question[u"document"_s].toString(), question[u"format"_s].toString(), [this, request, app, settings, setup](const QByteArray& path) {
            uint token = 0;
            while (!token || places_.contains(token)) token = QRandomGenerator::system()->generate();
            places_.insert(token, {app, path});
            QTimer::singleShot(kTokenLives, this, [this, token] { places_.remove(token); });
            request->answer(Request::Success, {{u"settings"_s, typed(settings)}, {u"page-setup"_s, typed(setup)}, {u"token"_s, token}});
        }, [this, request, app, question, settings, setup] {
            // Back to our window, with everything as it was set.
            QJsonObject again = question;
            again[u"settings"_s] = settings;
            again[u"setup"_s] = setup;
            openWindow(request, app, again);
        });
    });
    helper->start(window(), {}, QJsonDocument(question).toJson(QJsonDocument::Compact));
}

void Printing::choosePlace(Request* request, const QString& name, const QString& format, std::function<void(const QByteArray&)> chosen, std::function<void()> refused) {
    QString file = name.simplified().left(kNameMost);
    file.replace(u'/', u'_');
    while (file.startsWith(u'.')) file.removeFirst();  // not a hidden file
    const QString end = u'.' + format;
    if (file.isEmpty()) file = u"Document"_s;
    if (!file.endsWith(end, Qt::CaseInsensitive)) file += end;

    auto* filer = new Filer(this);
    connect(request, &Request::withdrawn, filer, &Filer::stop);
    connect(filer, &Filer::finished, request, [request, chosen = std::move(chosen), refused = std::move(refused)](const Filer::Answer& answer) {
        if (answer.outcome == Filer::Cancelled) return refused();
        const QByteArray path = answer.uris.size() == 1 ? names::fromUri(answer.uris[0]) : QByteArray();
        if (answer.outcome != Filer::Chosen || path.isEmpty() || path.endsWith('/')) return request->answer(Request::Failed);
        chosen(path);
    });
    const QJsonObject filter{{u"name"_s, format.toUpper()}, {u"globs"_s, QJsonArray{u'*' + end}}};
    filer->start({{u"mode"_s, u"save"_s}, {u"title"_s, u"Save as %1"_s.arg(format.toUpper())}, {u"accept"_s, u"Save"_s}, {u"name"_s, file}, {u"filters"_s, QJsonArray{filter}}});
}

uint Printing::Print(const QDBusObjectPath& handle, const QString& app, const QString&, const QString& title, const QDBusUnixFileDescriptor& fd,
                     const QVariantMap& options, const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    const uint token = option<uint>(options, u"token"_s).value_or(0);
    if (const auto it = places_.constFind(token); token && it != places_.cend() && it->app == app) {
        const QByteArray path = it->path;
        places_.erase(it);  // good for one document
        write(request, fd, path);
        return 0;
    }
    // The document is made already, so there is nothing to set, only a place to find.
    const QByteArray kind = writer::kindOf(fd);
    choosePlace(request, title, kind.isEmpty() ? u"pdf"_s : QString::fromLatin1(kind), [this, request, fd](const QByteArray& path) { write(request, fd, path); },
                [request] { request->answer(Request::Cancelled); });
    return 0;
}

void Printing::write(Request* request, const QDBusUnixFileDescriptor& fd, const QByteArray& path) {
    auto stop = std::make_shared<std::atomic_bool>(false);
    connect(request, &Request::withdrawn, request, [stop] { *stop = true; });
    writer::save(fd, path, stop, [request = QPointer(request)](int error) {
        if (error) qWarning("A document could not be saved: %s", std::strerror(error));
        if (request) request->answer(error ? Request::Failed : Request::Success);
    });
}
