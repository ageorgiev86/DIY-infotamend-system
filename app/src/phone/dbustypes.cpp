#include "dbustypes.h"

#include <QDBusMetaType>

QDBusArgument &operator<<(QDBusArgument &arg, const PathProps &p)
{
    arg.beginStructure();
    arg << p.path << p.props;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, PathProps &p)
{
    arg.beginStructure();
    arg >> p.path >> p.props;
    arg.endStructure();
    return arg;
}

void registerDBusTypes()
{
    qDBusRegisterMetaType<InterfaceMap>();
    qDBusRegisterMetaType<ManagedObjects>();
    qDBusRegisterMetaType<ObjectMap>();
    qDBusRegisterMetaType<PathProps>();
    qDBusRegisterMetaType<PathPropsList>();
}

QVariantMap unwrapMap(const QVariant &value)
{
    if (value.canConvert<QDBusArgument>()) {
        QVariantMap out;
        value.value<QDBusArgument>() >> out;
        return out;
    }
    return value.toMap();
}
