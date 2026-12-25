#include "windows.h"

#include <QJsonArray>
#include <algorithm>

#include "appinfo.h"
#include "layout.h"

using namespace Qt::StringLiterals;

constexpr QLatin1StringView kSelf(PICKER_APP_ID);

static quint64 idOf(const QJsonValue& v) { return quint64(v.toInteger()); }

Windows::Window Windows::read(const QJsonObject& w) const {
    Window out;
    out.id = idOf(w[u"id"_s]);
    out.pid = w[u"pid"_s].toInteger();
    out.app = w[u"app_id"_s].toString();
    out.rawTitle = w[u"title"_s].toString();
    const Programs::Entry program = programs_.find(out.app);
    out.program = program.name.isEmpty() ? harmless(out.app) : program.name;
    out.iconName = program.icon.isEmpty() ? out.app : program.icon;
    out.title = harmless(out.rawTitle);
    if (out.title.isEmpty()) out.title = out.program.isEmpty() ? tr("Window without a title") : out.program;
    return out;
}

void Windows::apply(const QString& event, const QJsonObject& body) {
    if (event == "WindowOpenedOrChanged"_L1) return put(body[u"window"_s].toObject());
    if (event == "WindowClosed"_L1) return drop(idOf(body[u"id"_s]));
    if (event != "WindowsChanged"_L1) return;
    QList<QJsonObject> now;
    for (const QJsonValue& w : body[u"windows"_s].toArray()) now << w.toObject();
    // Last used first: what one wants to show is mostly what one just looked at.
    const auto used = [](const QJsonObject& w) {
        const QJsonValue t = w[u"focus_timestamp"_s];
        return std::pair(t[u"secs"_s].toInteger(-1), t[u"nanos"_s].toInteger(-1));
    };
    std::ranges::stable_sort(now, [&](const QJsonObject& a, const QJsonObject& b) { return used(a) > used(b); });
    for (qsizetype i = all_.size() - 1; i >= 0; --i)
        if (std::ranges::none_of(now, [&](const QJsonObject& w) { return idOf(w[u"id"_s]) == all_[i].id; })) drop(all_[i].id);
    for (const QJsonObject& w : now) put(w);
}

void Windows::put(const QJsonObject& window) {
    if (window[u"app_id"_s].toString() == kSelf) return;
    const Window w = read(window);
    if (const qsizetype row = rowOf(w.id); row >= 0) {
        Window& old = all_[row];
        const bool seen = old.title != w.title || old.program != w.program || old.iconName != w.iconName;
        old = w;
        if (seen) emit dataChanged(index(int(row)), index(int(row)));
        return;
    }
    beginInsertRows({}, int(all_.size()), int(all_.size()));
    all_ << w;
    endInsertRows();
}

void Windows::drop(quint64 id) {
    const qsizetype row = rowOf(id);
    if (row < 0) return;
    beginRemoveRows({}, int(row), int(row));
    all_.removeAt(row);
    endRemoveRows();
}

qsizetype Windows::rowOf(quint64 id) const {
    const auto it = std::ranges::find(all_, id, &Window::id);
    return it == all_.end() ? -1 : it - all_.begin();
}

const Windows::Window* Windows::find(quint64 id) const {
    const qsizetype row = rowOf(id);
    return row < 0 ? nullptr : &all_[row];
}

QString Windows::appOf(qint64 pid) const {
    const auto it = std::ranges::find_if(all_, [pid](const Window& w) { return pid > 0 && w.pid == pid && !w.app.isEmpty(); });
    return it == all_.end() ? QString() : it->app;
}

QVariant Windows::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
    const Window& w = all_[index.row()];
    switch (role) {
        case IdRole: return QString::number(w.id);  // numbers of QML are too small for all of them
        case TitleRole: return w.title;
        case ProgramRole: return w.program;
        case IconRole: return w.iconName;
    }
    return {};
}

QHash<int, QByteArray> Windows::roleNames() const {
    return {{IdRole, "windowId"}, {TitleRole, "title"}, {ProgramRole, "program"}, {IconRole, "iconName"}};
}

void FoundWindows::look(const QString& typed) {
    beginFilterChange();
    ways_.clear();
    for (const QString& way : QStringList(typed) + layout::otherLayouts(typed))
        if (const QStringList words = way.split(u' ', Qt::SkipEmptyParts); !words.isEmpty()) ways_ << words;
    endFilterChange(Direction::Rows);
}

bool FoundWindows::filterAcceptsRow(int row, const QModelIndex& parent) const {
    if (ways_.isEmpty()) return true;
    const QModelIndex i = sourceModel()->index(row, 0, parent);
    const QString text = i.data(Windows::ProgramRole).toString() + u'\n' + i.data(Windows::TitleRole).toString();
    return std::ranges::any_of(ways_, [&](const QStringList& words) {
        return std::ranges::all_of(words, [&](const QString& word) { return text.contains(word, Qt::CaseInsensitive); });
    });
}
