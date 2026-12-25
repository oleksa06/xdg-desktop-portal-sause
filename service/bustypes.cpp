#include "bustypes.h"

template <class... T>
static QDBusArgument& put(QDBusArgument& a, const T&... v) {
    a.beginStructure();
    (a << ... << v);
    a.endStructure();
    return a;
}

template <class... T>
static const QDBusArgument& get(const QDBusArgument& a, T&... v) {
    a.beginStructure();
    (a >> ... >> v);
    a.endStructure();
    return a;
}

QDBusArgument& operator<<(QDBusArgument& a, const FilterRule& v) { return put(a, v.kind, v.pattern); }
const QDBusArgument& operator>>(const QDBusArgument& a, FilterRule& v) { return get(a, v.kind, v.pattern); }
QDBusArgument& operator<<(QDBusArgument& a, const Filter& v) { return put(a, v.name, v.rules); }
const QDBusArgument& operator>>(const QDBusArgument& a, Filter& v) { return get(a, v.name, v.rules); }
QDBusArgument& operator<<(QDBusArgument& a, const StringPair& v) { return put(a, v.first, v.second); }
const QDBusArgument& operator>>(const QDBusArgument& a, StringPair& v) { return get(a, v.first, v.second); }
QDBusArgument& operator<<(QDBusArgument& a, const Choice& v) { return put(a, v.id, v.label, v.options, v.initial); }
const QDBusArgument& operator>>(const QDBusArgument& a, Choice& v) { return get(a, v.id, v.label, v.options, v.initial); }

QDBusArgument& operator<<(QDBusArgument& a, const PortalStream& v) { return put(a, v.node, v.about); }
const QDBusArgument& operator>>(const QDBusArgument& a, PortalStream& v) { return get(a, v.node, v.about); }
QDBusArgument& operator<<(QDBusArgument& a, const Color& v) { return put(a, v.red, v.green, v.blue); }
const QDBusArgument& operator>>(const QDBusArgument& a, Color& v) { return get(a, v.red, v.green, v.blue); }
QDBusArgument& operator<<(QDBusArgument& a, const RestoreData& v) { return put(a, v.vendor, v.version, v.data); }
const QDBusArgument& operator>>(const QDBusArgument& a, RestoreData& v) { return get(a, v.vendor, v.version, v.data); }

void registerBusTypes() {
    qDBusRegisterMetaType<QByteArrayList>();
    // From the inside out: a list is described by what it holds.
    qDBusRegisterMetaType<FilterRule>();
    qDBusRegisterMetaType<QList<FilterRule>>();
    qDBusRegisterMetaType<Filter>();
    qDBusRegisterMetaType<QList<Filter>>();
    qDBusRegisterMetaType<StringPair>();
    qDBusRegisterMetaType<QList<StringPair>>();
    qDBusRegisterMetaType<Choice>();
    qDBusRegisterMetaType<QList<Choice>>();
    qDBusRegisterMetaType<PortalStream>();
    qDBusRegisterMetaType<QList<PortalStream>>();
    qDBusRegisterMetaType<Color>();
    qDBusRegisterMetaType<RestoreData>();
}
