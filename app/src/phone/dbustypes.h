#pragma once

#include <QDBusArgument>
#include <QDBusObjectPath>
#include <QList>
#include <QMap>
#include <QMetaType>
#include <QVariantMap>

// D-Bus container types used by BlueZ, oFono and obexd.

using InterfaceMap = QMap<QString, QVariantMap>;                 // a{sa{sv}}
using ManagedObjects = QMap<QDBusObjectPath, InterfaceMap>;      // a{oa{sa{sv}}}  BlueZ GetManagedObjects
using ObjectMap = QMap<QDBusObjectPath, QVariantMap>;            // a{oa{sv}}      obexd ListMessages

struct PathProps {                                               // (oa{sv})
    QDBusObjectPath path;
    QVariantMap props;
};
using PathPropsList = QList<PathProps>;                          // a(oa{sv})      oFono GetModems, GetCalls

Q_DECLARE_METATYPE(InterfaceMap)
Q_DECLARE_METATYPE(ManagedObjects)
Q_DECLARE_METATYPE(ObjectMap)
Q_DECLARE_METATYPE(PathProps)
Q_DECLARE_METATYPE(PathPropsList)

QDBusArgument &operator<<(QDBusArgument &arg, const PathProps &p);
const QDBusArgument &operator>>(const QDBusArgument &arg, PathProps &p);

void registerDBusTypes();

// Nested a{sv} values arrive wrapped in QDBusArgument; this unwraps them.
QVariantMap unwrapMap(const QVariant &value);

// Reads the first argument of a reply as T.
template<typename T>
T firstArg(const QList<QVariant> &args)
{
    T out;
    if (!args.isEmpty())
        args.first().value<QDBusArgument>() >> out;
    return out;
}
