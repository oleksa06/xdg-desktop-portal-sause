// The windows to choose from. They keep their places while the list is open:
// new ones come last.
#pragma once

#include <QAbstractListModel>
#include <QJsonObject>
#include <QSortFilterProxyModel>

#include "programs.h"

class Windows : public QAbstractListModel {
    Q_OBJECT

public:
    struct Window {
        quint64 id = 0;
        qint64 pid = 0;
        QString app, rawTitle;                // as niri says, for remembering
        QString title, program, iconName;     // to show
    };
    enum Role { IdRole = Qt::UserRole, TitleRole, ProgramRole, IconRole };

    explicit Windows(const Programs& programs, QObject* parent) : QAbstractListModel(parent), programs_(programs) {}
    void apply(const QString& event, const QJsonObject& body);
    const Window* find(quint64 id) const;
    QString appOf(qint64 pid) const;  // empty if it has no window

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : int(all_.size()); }
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    Window read(const QJsonObject& window) const;
    void put(const QJsonObject& window);
    void drop(quint64 id);
    qsizetype rowOf(quint64 id) const;
    const Programs& programs_;
    QList<Window> all_;
};

// Those that have every typed word in their title or in the name of the program.
class FoundWindows : public QSortFilterProxyModel {
    Q_OBJECT

public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void look(const QString& typed);

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override;

private:
    QList<QStringList> ways_;  // the words, once for every keyboard layout
};
