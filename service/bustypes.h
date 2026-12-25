// The structures of the portal interfaces, and a careful way to take them out
// of the options of a request.
#pragma once

#include <QDBusArgument>
#include <QDBusMetaType>
#include <QDBusVariant>
#include <QList>
#include <QString>
#include <QVariantMap>
#include <optional>

struct FilterRule {  // (us)
    enum Kind : uint { Glob = 0, Mime = 1 };
    uint kind = Glob;
    QString pattern;
    bool operator==(const FilterRule&) const = default;
};
struct Filter {  // (sa(us))
    QString name;
    QList<FilterRule> rules;
    bool operator==(const Filter&) const = default;
};
struct StringPair {  // (ss)
    QString first, second;
    bool operator==(const StringPair&) const = default;
};
struct Choice {  // (ssa(ss)s)
    QString id, label;
    QList<StringPair> options;  // none: a check box
    QString initial;
};
struct PortalStream {  // (ua{sv})
    uint node = 0;
    QVariantMap about;
};
struct Color {  // (ddd), from 0 to 1
    double red = 0, green = 0, blue = 0;
    bool operator==(const Color&) const = default;
};
struct RestoreData {  // (suv)
    QString vendor;
    uint version = 0;
    QDBusVariant data;
};
Q_DECLARE_METATYPE(PortalStream)
Q_DECLARE_METATYPE(Color)
Q_DECLARE_METATYPE(RestoreData)
Q_DECLARE_METATYPE(FilterRule)
Q_DECLARE_METATYPE(Filter)
Q_DECLARE_METATYPE(StringPair)
Q_DECLARE_METATYPE(Choice)

QDBusArgument& operator<<(QDBusArgument& a, const FilterRule& v);
const QDBusArgument& operator>>(const QDBusArgument& a, FilterRule& v);
QDBusArgument& operator<<(QDBusArgument& a, const Filter& v);
const QDBusArgument& operator>>(const QDBusArgument& a, Filter& v);
QDBusArgument& operator<<(QDBusArgument& a, const StringPair& v);
const QDBusArgument& operator>>(const QDBusArgument& a, StringPair& v);
QDBusArgument& operator<<(QDBusArgument& a, const Choice& v);
const QDBusArgument& operator>>(const QDBusArgument& a, Choice& v);

QDBusArgument& operator<<(QDBusArgument& a, const PortalStream& v);
const QDBusArgument& operator>>(const QDBusArgument& a, PortalStream& v);
QDBusArgument& operator<<(QDBusArgument& a, const Color& v);
const QDBusArgument& operator>>(const QDBusArgument& a, Color& v);
QDBusArgument& operator<<(QDBusArgument& a, const RestoreData& v);
const QDBusArgument& operator>>(const QDBusArgument& a, RestoreData& v);

void registerBusTypes();  // once, before anything is sent or received

// Nothing if the option is missing or of another type: programs send all kinds
// of things, and QDBusArgument must not be read as something it is not.
template <class T>
std::optional<T> option(const QVariantMap& options, const QString& key) {
    const QVariant v = options.value(key);
    if (v.metaType() == QMetaType::fromType<T>()) return v.value<T>();
    if (v.metaType() != QMetaType::fromType<QDBusArgument>()) return {};
    const auto arg = v.value<QDBusArgument>();
    if (arg.currentSignature() != QLatin1String(QDBusMetaType::typeToSignature(QMetaType::fromType<T>()))) return {};
    return qdbus_cast<T>(arg);
}
