#include "job.h"

#include <QJsonDocument>
#include <cmath>

#include "pages.h"

using namespace Qt::StringLiterals;

constexpr int kPerSheet[] = {1, 2, 4, 6, 9, 16};
constexpr double kMargin = 6.35;  // a quarter of an inch, like GTK

PrintRequest Job::request;
QByteArray Job::answer;

bool PrintRequest::parse(const QByteArray& json, PrintRequest& out) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) return false;
    out.app = doc[u"app"_s].toString();
    out.pid = doc[u"pid"_s].toInteger();
    out.document = doc[u"document"_s].toString();
    out.format = doc[u"format"_s].toString();
    out.current = doc[u"current"_s].toBool();
    out.selection = doc[u"selection"_s].toBool();
    out.settings = doc[u"settings"_s].toObject();
    out.setup = doc[u"setup"_s].toObject();
    return out.format == "pdf"_L1 || out.format == "ps"_L1 || out.format == "svg"_L1;
}

Job::Job(QObject* parent) : QObject(parent) {
    connect(&asker_, &Asker::found, this, &Job::askerChanged);

    papers_ = {{u"iso_a3"_s, u"A3"_s, {297, 420}},           {u"iso_a4"_s, u"A4"_s, {210, 297}},
               {u"iso_a5"_s, u"A5"_s, {148, 210}},           {u"iso_a6"_s, u"A6"_s, {105, 148}},
               {u"na_letter"_s, tr("Letter"), {215.9, 279.4}}, {u"na_legal"_s, tr("Legal"), {215.9, 355.6}}};
    paper_ = 1;
    // By size: every program has its own names.
    const QSizeF size(request.setup[u"Width"_s].toDouble(), request.setup[u"Height"_s].toDouble());
    if (size.width() > 1 && size.height() > 1 && size.width() < 5000 && size.height() < 5000) {
        paper_ = -1;
        for (int i = 0; i < papers_.size(); ++i)
            if (std::abs(papers_[i].size.width() - size.width()) < 1 && std::abs(papers_[i].size.height() - size.height()) < 1) paper_ = i;
        if (paper_ < 0) {
            const QString title = harmless(request.setup[u"DisplayName"_s].toString());
            papers_.prepend({{}, title.isEmpty() ? tr("Custom") : title, size});
            foreignPaper_ = true;
            paper_ = 0;
        }
    }
    QString turned = request.setup[u"Orientation"_s].toString();
    if (turned.isEmpty()) turned = request.settings[u"orientation"_s].toString();
    wide_ = turned.contains("landscape"_L1);

    modes_ = {u"all"_s, u"ranges"_s};
    if (request.current) modes_ << u"current"_s;
    if (request.selection) modes_ << u"selection"_s;
    pages_ = std::max<int>(0, int(modes_.indexOf(request.settings[u"print-pages"_s].toString())));
    range_ = pages::toPeople(request.settings[u"page-ranges"_s].toString());

    const int up = request.settings[u"number-up"_s].toString().toInt();
    for (int i = 0; i < int(std::size(kPerSheet)); ++i)
        if (kPerSheet[i] == up) perSheet_ = i;
}

QString Job::question() const {
    if (!asker_.known()) return {};  // in a moment
    return asker_.name().isEmpty() ? tr("An unknown program wants to print") : tr("%1 wants to print").arg(asker_.name());
}

QString Job::document() const { return harmless(request.document); }

QStringList Job::pageChoices() const {
    QStringList out;
    for (const QString& m : modes_) out << (m == "all"_L1 ? tr("All") : m == "ranges"_L1 ? tr("Range") : m == "current"_L1 ? tr("Current") : tr("Selection"));
    return out;
}

bool Job::rangeFits() const { return !rangeWanted() || !pages::toPortal(range_).isEmpty(); }

QStringList Job::papers() const {
    QStringList out;
    for (const Paper& p : papers_) out << tr("%1, %2 × %3 mm").arg(p.title).arg(std::lround(p.size.width())).arg(std::lround(p.size.height()));
    return out;
}

QStringList Job::perSheetChoices() const {
    QStringList out;
    for (const int n : kPerSheet) out << QString::number(n);
    return out;
}

QString Job::summary() const {
    QString out = tr("%1, %2").arg(papers_.value(paper_).title, wide_ ? tr("landscape") : tr("portrait"));
    if (const int n = kPerSheet[perSheet_]; n > 1) out += tr(", %1 pages on a sheet").arg(n);
    return out;
}

bool Job::agree() {
    if (!rangeFits() || paper_ < 0 || paper_ >= papers_.size()) return false;
    const Paper& paper = papers_[paper_];
    const bool kept = foreignPaper_ && paper_ == 0;  // a paper only the program knows
    const auto turn = [this](const QString& before, const QString& between) {
        // "reverse_landscape" stays if it was landscape and still is.
        if (before.contains("landscape"_L1) == wide_ && before.startsWith("reverse"_L1)) return QString(u"reverse"_s + between + (wide_ ? u"landscape"_s : u"portrait"_s));
        return wide_ ? u"landscape"_s : u"portrait"_s;
    };

    QJsonObject settings = request.settings, setup = request.setup;
    settings[u"print-pages"_s] = modes_[pages_];
    settings.remove(u"page-ranges"_s);
    if (rangeWanted()) settings[u"page-ranges"_s] = pages::toPortal(range_);
    settings[u"orientation"_s] = turn(settings[u"orientation"_s].toString(), u"_"_s);
    settings[u"number-up"_s] = QString::number(kPerSheet[perSheet_]);
    settings[u"n-copies"_s] = u"1"_s;
    settings[u"output-file-format"_s] = request.format;
    settings.remove(u"printer"_s);     // of another time
    settings.remove(u"output-uri"_s);  // the program need not know where it goes

    setup[u"Orientation"_s] = turn(setup[u"Orientation"_s].toString(), u"-"_s);
    setup[u"Width"_s] = paper.size.width();
    setup[u"Height"_s] = paper.size.height();
    settings[u"paper-width"_s] = QString::number(paper.size.width());
    settings[u"paper-height"_s] = QString::number(paper.size.height());
    if (!kept) {
        setup.remove(u"PPDName"_s);
        setup[u"Name"_s] = paper.name;
        setup[u"DisplayName"_s] = paper.title;
        settings[u"paper-format"_s] = paper.name;
    }
    for (const QString& side : {u"MarginTop"_s, u"MarginBottom"_s, u"MarginLeft"_s, u"MarginRight"_s})
        if (!setup.contains(side)) setup[side] = kMargin;

    answer = QJsonDocument(QJsonObject{{u"settings"_s, settings}, {u"setup"_s, setup}}).toJson(QJsonDocument::Compact) + '\n';
    return true;
}
