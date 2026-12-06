/****************************************************************************
** Generated QML type registration code
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <QtQml/qqml.h>
#include <QtQml/qqmlmoduleregistration.h>

#if __has_include(<EarthquakeModel.h>)
#  include <EarthquakeModel.h>
#endif


#if !defined(QT_STATIC)
#define Q_QMLTYPE_EXPORT Q_DECL_EXPORT
#else
#define Q_QMLTYPE_EXPORT
#endif
Q_QMLTYPE_EXPORT void qml_register_types_org_zethropol_earthquake()
{
    QT_WARNING_PUSH QT_WARNING_DISABLE_DEPRECATED
    QMetaType::fromType<QAbstractItemModel *>().id();
    qmlRegisterEnum<QAbstractItemModel::LayoutChangeHint>("QAbstractItemModel::LayoutChangeHint");
    qmlRegisterEnum<QAbstractItemModel::CheckIndexOption>("QAbstractItemModel::CheckIndexOption");
    QMetaType::fromType<QAbstractListModel *>().id();
    qmlRegisterTypesAndRevisions<zethropol::earthquake::EarthquakeModel>("org.zethropol.earthquake", 1);
    qmlRegisterEnum<zethropol::earthquake::EarthquakeModel::Roles>("zethropol::earthquake::EarthquakeModel::Roles");
    QT_WARNING_POP
    qmlRegisterModule("org.zethropol.earthquake", 1, 0);
}

static const QQmlModuleRegistration orgzethropolearthquakeRegistration("org.zethropol.earthquake", qml_register_types_org_zethropol_earthquake);
