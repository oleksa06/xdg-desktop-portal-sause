#include "picker.h"

#include <QFileInfo>
#include <QIcon>
#include <QJsonDocument>
#include <QRectF>
#include <QSize>
#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

constexpr QLatin1StringView kWindow("window:");
constexpr QLatin1StringView kMonitor("monitor:");

int Picker::wakeAfter = 600;
PickRequest Picker::request;
QByteArray Picker::answer;

bool PickRequest::parse(const QByteArray& json, PickRequest& out) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) return false;
    out.app = doc[u"app"_s].toString();
    out.pid = doc[u"pid"_s].toInteger();
    out.windows = doc[u"windows"_s].toBool();
    out.monitors = doc[u"monitors"_s].toBool();
    out.remember = doc[u"remember"_s].toBool();
    return out.windows || out.monitors;
}

Picker::Picker(QObject* parent) : QObject(parent), asker_(request.app) {
    found_.setSourceModel(&windows_);
    connect(&found_, &QAbstractItemModel::rowsRemoved, this, &Picker::check);
    connect(&niri_, &Niri::event, this, [this](const QString& name, const QJsonObject& body) {
        windows_.apply(name, body);
        if (name == "WindowsChanged"_L1) {
            findAsker();
            setState(Ready);
        }
    });
    connect(&niri_, &Niri::outputs, this, &Picker::takeOutputs);
    connect(&niri_, &Niri::lost, this, [this] { setState(Lost); });
    niri_.start();
}

// The socket closes while the members are taken apart, and says so: nobody may listen then.
Picker::~Picker() { niri_.disconnect(this); }

QString Picker::question() const {
    const Programs::Entry program = programs_.find(asker_);
    const QString name = program.name.isEmpty() ? harmless(asker_) : program.name;
    if (name.isEmpty() && request.pid > 0 && state_ == Waiting) return {};  // known in a moment
    return name.isEmpty() ? tr("An unknown program wants to share your screen") : tr("%1 wants to share your screen").arg(name);
}

QString Picker::askerIcon() const { return programs_.find(asker_).icon; }

// Programs outside of a sandbox are told apart by the group of systemd they run in, and
// a launcher may put all of them into its own.
void Picker::findAsker() {
    if (!asker_.isEmpty() || request.pid <= 0) return;
    asker_ = windows_.appOf(request.pid);
    if (asker_.isEmpty()) asker_ = QFileInfo(QFileInfo(u"/proc/%1/exe"_s.arg(request.pid)).symLinkTarget()).fileName();
}

void Picker::takeOutputs(const QJsonObject& all) {
    QVariantList next;
    for (const QJsonValue& o : all) {
        const QJsonValue at = o[u"logical"_s];
        if (!at.isObject()) continue;  // switched off
        const QJsonValue mode = o[u"modes"_s][o[u"current_mode"_s].toInt(-1)];
        const QSize size(mode[u"width"_s].toInt(at[u"width"_s].toInt()), mode[u"height"_s].toInt(at[u"height"_s].toInt()));
        QString detail = u"%1 × %2"_s.arg(size.width()).arg(size.height());
        if (const double rate = mode[u"refresh_rate"_s].toDouble() / 1000; rate > 0) detail += u", %1 Hz"_s.arg(std::lround(rate));
        next << QVariantMap{{u"key"_s, kMonitor + o[u"name"_s].toString()},
                            {u"name"_s, harmless(o[u"name"_s].toString())},
                            {u"model"_s, harmless(o[u"model"_s].toString())},
                            {u"detail"_s, detail},
                            {u"area"_s, QRectF(at[u"x"_s].toDouble(), at[u"y"_s].toDouble(), at[u"width"_s].toDouble(), at[u"height"_s].toDouble())}};
    }
    // As they stand, for the arrow keys.
    std::ranges::sort(next, {}, [](const QVariant& m) {
        const QRectF r = m.toMap()[u"area"_s].toRectF();
        return std::pair(r.x(), r.y());
    });
    if (next == monitors_) return;
    monitors_ = next;
    emit monitorsChanged();
    check();
}

void Picker::setState(State state) {
    if (state == state_) return;
    state_ = state;
    if (state == Lost) findAsker();
    emit stateChanged();
    emit askerChanged();
    if (state == Lost) setChosen({});  // the list may be old
}

void Picker::setSearch(const QString& text) {
    if (text == search_) return;
    search_ = text;
    found_.look(text);
    check();
    emit searchChanged();
}

bool Picker::visible(const QString& key) const {
    if (key.startsWith(kWindow)) return request.windows && rowOf(key) >= 0;
    return request.monitors && std::ranges::any_of(monitors_, [&](const QVariant& m) { return m.toMap()[u"key"_s] == key; });
}

void Picker::setChosen(const QString& key) {
    const QString next = state_ != Lost && visible(key) ? key : QString();
    if (next == chosen_) return;
    chosen_ = next;
    emit chosenChanged();
}

void Picker::check() {
    if (!chosen_.isEmpty() && !visible(chosen_)) setChosen({});
}

QString Picker::iconSource(const QString& name) {
    const bool there = name.startsWith(u'/') ? QFileInfo(name).isFile() : !name.isEmpty() && !name.contains(u'/') && QIcon::hasThemeIcon(name);
    return there ? u"image://icon/"_s + QString::fromLatin1(name.toUtf8().toHex()) : QString();
}

int Picker::rowOf(const QString& key) const {
    if (!key.startsWith(kWindow)) return -1;
    for (int i = 0; i < found_.rowCount(); ++i)
        if (windowAt(i) == key) return i;
    return -1;
}

QString Picker::windowAt(int row) const {
    const QModelIndex i = found_.index(row, 0);
    return i.isValid() ? kWindow + i.data(Windows::IdRole).toString() : QString();
}

bool Picker::share(bool remember) {
    check();
    if (chosen_.isEmpty()) return false;
    QJsonObject source;
    if (chosen_.startsWith(kWindow)) {
        const Windows::Window* w = windows_.find(chosen_.sliced(kWindow.size()).toULongLong());
        if (!w) return false;
        source = {{u"window"_s, qint64(w->id)}, {u"app"_s, w->app}, {u"title"_s, w->rawTitle}};
    } else source = {{u"monitor"_s, chosen_.sliced(kMonitor.size())}};
    answer = QJsonDocument(QJsonObject{{u"source"_s, source}, {u"remember"_s, remember && request.remember}}).toJson(QJsonDocument::Compact) + '\n';
    return true;
}
