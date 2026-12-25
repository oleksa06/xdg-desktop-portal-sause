// Behind the window: who asks, what there is to choose, and what was chosen.
// Nothing is ever chosen here by itself.
#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "niri.h"
#include "programs.h"
#include "request.h"
#include "windows.h"

class Picker : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString question READ question NOTIFY askerChanged)
    Q_PROPERTY(QString askerIcon READ askerIcon NOTIFY askerChanged)
    Q_PROPERTY(int wakeAfter MEMBER wakeAfter CONSTANT)
    Q_PROPERTY(bool wantsWindows READ wantsWindows CONSTANT)
    Q_PROPERTY(bool wantsMonitors READ wantsMonitors CONSTANT)
    Q_PROPERTY(bool canRemember READ canRemember CONSTANT)
    Q_PROPERTY(QAbstractItemModel* windows READ windows CONSTANT)
    Q_PROPERTY(QVariantList monitors READ monitors NOTIFY monitorsChanged)
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    // "window:39", "monitor:DP-2", or empty. Always something that can be seen.
    Q_PROPERTY(QString chosen READ chosen WRITE setChosen NOTIFY chosenChanged)

public:
    enum State { Waiting, Ready, Lost };
    Q_ENUM(State)

    static int wakeAfter;        // ms until Enter counts; tests change it
    static PickRequest request;  // set before the window is loaded
    static QByteArray answer;    // empty: refused

    explicit Picker(QObject* parent = nullptr);
    ~Picker() override;

    QString question() const;
    QString askerIcon() const;
    bool wantsWindows() const { return request.windows; }
    bool wantsMonitors() const { return request.monitors; }
    bool canRemember() const { return request.remember; }
    QAbstractItemModel* windows() { return &found_; }
    QVariantList monitors() const { return monitors_; }
    State state() const { return state_; }
    QString search() const { return search_; }
    void setSearch(const QString& text);
    QString chosen() const { return chosen_; }
    void setChosen(const QString& key);

    Q_INVOKABLE static QString iconSource(const QString& name);  // empty if there is no such icon
    Q_INVOKABLE static bool isTyping(const QString& text) { return !text.isEmpty() && text[0].isPrint() && !text[0].isSpace(); }
    Q_INVOKABLE bool share(bool remember);  // false: nothing is chosen
    Q_INVOKABLE int rowOf(const QString& key) const;       // among the windows found
    Q_INVOKABLE QString windowAt(int row) const;           // "window:..." of a row, or empty

signals:
    void askerChanged();
    void monitorsChanged();
    void stateChanged();
    void searchChanged();
    void chosenChanged();

private:
    bool visible(const QString& key) const;
    void findAsker();
    void check();  // gives up a choice that is gone
    void setState(State state);
    void takeOutputs(const QJsonObject& all);

    Programs programs_;
    Windows windows_{programs_, this};
    FoundWindows found_;
    Niri niri_;
    QVariantList monitors_;
    QString search_, chosen_;
    QString asker_;  // an id, or what is known instead
    State state_ = Waiting;
};
