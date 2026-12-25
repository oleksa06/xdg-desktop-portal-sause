#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

class Icons : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;
    Q_INVOKABLE static QString source(const QString& name);  // address of an icon of a program; empty if there is none
};
