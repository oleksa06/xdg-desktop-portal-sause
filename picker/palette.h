// Colours of the UI, the same as those of Filer: the JSON that Noctalia generates for it, or a
// built-in dark palette. Dim schemes are lifted to readable contrast.
#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class Palette : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(PaletteSource)  // QtQuick has a Palette of its own
    QML_SINGLETON
    Q_PROPERTY(QVariantMap colors READ colors NOTIFY changed)

public:
    explicit Palette(QObject* parent = nullptr);
    QVariantMap colors() const { return colors_; }

    static QString defaultSource();
    static void setSource(const QString& file);  // before the engine starts; used by tests

signals:
    void changed();

private:
    void reload();
    void watch();

    static QString source_;
    QFileSystemWatcher watcher_;
    QTimer debounce_;
    QVariantMap colors_;
};
