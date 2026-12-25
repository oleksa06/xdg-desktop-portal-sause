#include "filechooser.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QPointer>
#include <algorithm>
#include <thread>

#include "bustypes.h"
#include "names.h"
#include "request.h"

using namespace Qt::StringLiterals;

namespace {

struct Filters {
    QList<Filter> list;
    int first = 0;
};

Filters filtersOf(const QVariantMap& options) {
    Filters out{option<QList<Filter>>(options, u"filters"_s).value_or(QList<Filter>()), 0};
    if (const auto current = option<Filter>(options, u"current_filter"_s)) {
        // Alone it is valid as well, and then the only one.
        if (out.list.isEmpty()) out.list << *current;
        out.first = std::max<int>(0, int(out.list.indexOf(*current)));
    }
    return out;
}

QJsonArray toJson(const QList<Filter>& filters) {
    QJsonArray out;
    for (const Filter& f : filters) {
        QJsonArray globs, mimes;
        for (const FilterRule& r : f.rules) {
            if (r.kind == FilterRule::Glob) globs.append(r.pattern);
            else if (r.kind == FilterRule::Mime) mimes.append(r.pattern);
        }
        out.append(QJsonObject{{u"name"_s, f.name}, {u"globs"_s, globs}, {u"mimes"_s, mimes}});
    }
    return out;
}

QByteArray pathOf(const QVariantMap& options, const QString& key) {
    const QByteArray path = names::fromBus(option<QByteArray>(options, key).value_or(QByteArray()));
    return path.startsWith('/') ? path : QByteArray();
}

// What all three have in common.
QJsonObject begin(const QString& mode, const QString& title, const QVariantMap& options) {
    QJsonObject json{{u"mode"_s, mode}, {u"title"_s, title}};
    if (const auto accept = option<QString>(options, u"accept_label"_s)) json[u"accept"_s] = *accept;
    if (const QByteArray folder = pathOf(options, u"current_folder"_s); !folder.isEmpty())
        json[u"folder"_s] = QString::fromLatin1(names::encoded(folder));
    return json;
}

void addFilters(QJsonObject& json, const Filters& filters) {
    if (filters.list.isEmpty()) return;
    json[u"filters"_s] = toJson(filters.list);
    json[u"filter"_s] = filters.first;
}

// Filer does not show extra choices, so each keeps the value it came with.
void addChoices(QVariantMap& results, const QVariantMap& options) {
    const auto choices = option<QList<Choice>>(options, u"choices"_s);
    if (!choices) return;
    QList<StringPair> out;
    for (const Choice& c : *choices) {
        QString value = c.initial;
        if (c.options.isEmpty()) {
            if (value.isEmpty()) value = u"false"_s;
        } else if (std::ranges::none_of(c.options, [&](const StringPair& o) { return o.first == value; })) value = c.options[0].first;
        out.append({c.id, value});
    }
    results[u"choices"_s] = QVariant::fromValue(out);
}

QStringList toStrings(const QByteArrayList& uris) {
    QStringList out;
    for (const QByteArray& u : uris) out << QString::fromLatin1(u);
    return out;
}

QVariantMap resultsOf(const Filer::Answer& answer, const Filters& filters, const QVariantMap& options) {
    QVariantMap out{{u"uris"_s, toStrings(answer.uris)}};
    if (answer.filter >= 0 && answer.filter < filters.list.size())
        out[u"current_filter"_s] = QVariant::fromValue(filters.list[answer.filter]);
    addChoices(out, options);
    return out;
}

}  // namespace

void FileChooser::ask(Request* request, const QJsonObject& json, Done chosen) {
    auto* filer = new Filer(this);
    connect(request, &Request::withdrawn, filer, &Filer::stop);
    connect(filer, &Filer::finished, request, [request, chosen = std::move(chosen)](const Filer::Answer& answer) {
        if (answer.outcome == Filer::Chosen) chosen(request, answer);
        else request->answer(answer.outcome == Filer::Cancelled ? Request::Cancelled : Request::Failed);
    });
    filer->start(json);
}

uint FileChooser::OpenFile(const QDBusObjectPath& handle, const QString&, const QString&, const QString& title,
                           const QVariantMap& options, const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    const bool folder = option<bool>(options, u"directory"_s).value_or(false);
    const Filters filters = folder ? Filters() : filtersOf(options);
    QJsonObject json = begin(folder ? u"folder"_s : u"open"_s, title, options);
    json[u"multiple"_s] = option<bool>(options, u"multiple"_s).value_or(false);
    addFilters(json, filters);
    ask(request, json, [filters, options](Request* r, const Filer::Answer& answer) {
        QVariantMap results = resultsOf(answer, filters, options);
        // Without this programs in a sandbox could read the file but never save it again.
        results[u"writable"_s] = true;
        r->answer(Request::Success, results);
    });
    return 0;
}

uint FileChooser::SaveFile(const QDBusObjectPath& handle, const QString&, const QString&, const QString& title,
                           const QVariantMap& options, const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    const Filters filters = filtersOf(options);
    QJsonObject json = begin(u"save"_s, title, options);
    QString name = option<QString>(options, u"current_name"_s).value_or(QString());
    if (const QByteArray file = pathOf(options, u"current_file"_s); !file.isEmpty()) {
        json[u"file"_s] = QString::fromLatin1(names::encoded(file));
        const QByteArray raw = file.sliced(file.lastIndexOf('/') + 1);
        const QString text = QString::fromUtf8(raw);
        if (name.isEmpty() && text.toUtf8() == raw) name = text;  // a name that is not text cannot be typed either
    }
    if (!name.isEmpty()) json[u"name"_s] = name;
    addFilters(json, filters);
    ask(request, json, [filters, options](Request* r, const Filer::Answer& answer) {
        if (answer.uris.size() != 1) return r->answer(Request::Failed);
        r->answer(Request::Success, resultsOf(answer, filters, options));
    });
    return 0;
}

uint FileChooser::SaveFiles(const QDBusObjectPath& handle, const QString&, const QString&, const QString& title,
                            const QVariantMap& options, const QDBusMessage& call, QVariantMap&) {
    Request* request = requests_.open(call, handle);
    if (!request) return 0;
    QByteArrayList files;
    for (const QByteArray& f : option<QByteArrayList>(options, u"files"_s).value_or(QByteArrayList())) files << names::fromBus(f);
    if (files.isEmpty() || !std::ranges::all_of(files, names::isPlain)) {
        qWarning("SaveFiles without usable names");
        request->answer(Request::Failed);
        return 0;
    }
    ask(request, begin(u"folder"_s, title, options), [files, options](Request* r, const Filer::Answer& answer) {
        const QByteArray folder = answer.uris.size() == 1 ? names::fromUri(answer.uris[0]) : QByteArray();
        if (folder.isEmpty()) return r->answer(Request::Failed);
        // A thread nobody waits for: a dead network folder can hold it forever.
        std::thread([folder, files, options, r = QPointer(r)] {
            const QByteArrayList paths = names::freePaths(folder, files);
            QMetaObject::invokeMethod(qApp, [paths, options, r] {
                if (!r) return;  // withdrawn meanwhile
                if (paths.isEmpty()) return r->answer(Request::Failed);
                QByteArrayList uris;
                for (const QByteArray& p : paths) uris << names::toUri(p);
                QVariantMap results{{u"uris"_s, toStrings(uris)}};
                addChoices(results, options);
                r->answer(Request::Success, results);
            });
        }).detach();
    });
    return 0;
}
