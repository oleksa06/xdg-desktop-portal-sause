// Behind the window: the settings the program came with, and what was changed.
#pragma once

#include <QObject>
#include <QSizeF>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include "asker.h"
#include "programs.h"
#include "request.h"

class Job : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString question READ question NOTIFY askerChanged)
    Q_PROPERTY(QString askerIcon READ askerIcon NOTIFY askerChanged)
    Q_PROPERTY(QString document READ document CONSTANT)
    Q_PROPERTY(QString destination READ destination CONSTANT)
    Q_PROPERTY(QStringList pageChoices READ pageChoices CONSTANT)
    Q_PROPERTY(int pages MEMBER pages_ NOTIFY changed)               // one of pageChoices
    Q_PROPERTY(QString range MEMBER range_ NOTIFY changed)           // as typed
    Q_PROPERTY(bool rangeWanted READ rangeWanted NOTIFY changed)
    Q_PROPERTY(bool rangeFits READ rangeFits NOTIFY changed)
    Q_PROPERTY(QStringList papers READ papers CONSTANT)
    Q_PROPERTY(int paper MEMBER paper_ NOTIFY changed)
    Q_PROPERTY(QSizeF paperSize READ paperSize NOTIFY changed)       // upright, in mm
    Q_PROPERTY(bool wide MEMBER wide_ NOTIFY changed)
    Q_PROPERTY(QStringList perSheetChoices READ perSheetChoices CONSTANT)
    Q_PROPERTY(int perSheet MEMBER perSheet_ NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)

public:
    static PrintRequest request;  // set before the window is loaded
    static QByteArray answer;     // empty: refused

    explicit Job(QObject* parent = nullptr);

    QString question() const;
    QString askerIcon() const { return asker_.icon(); }
    QString document() const;
    QString destination() const { return tr("Save as %1").arg(request.format.toUpper()); }
    QStringList pageChoices() const;
    bool rangeWanted() const { return modes_.value(pages_) == QLatin1String("ranges"); }
    bool rangeFits() const;
    QStringList papers() const;
    QSizeF paperSize() const { return papers_.value(paper_).size; }
    QStringList perSheetChoices() const;
    QString summary() const;

    Q_INVOKABLE bool agree();  // false: the range cannot be understood

signals:
    void askerChanged();
    void changed();

private:
    struct Paper {
        QString name, title;  // of GTK, for people
        QSizeF size;
    };
    Programs programs_;
    Asker asker_{programs_, request.app, request.pid, this};
    QList<Paper> papers_;
    QStringList modes_;  // of "print-pages"
    QString range_;
    int pages_ = 0, paper_ = 0, perSheet_ = 0;
    bool wide_ = false, foreignPaper_ = false;
};
