/****************************************************************************
** Meta object code from reading C++ file 'EarthquakeModel.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../plugin/src/EarthquakeModel.h"
#include <QtNetwork/QSslError>
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'EarthquakeModel.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.12.1. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
QT_WARNING_DISABLE_GCC("-Wuseless-cast")
namespace {
struct qt_meta_tag_ZN9zethropol10earthquake15EarthquakeModelE_t {};
} // unnamed namespace

template <> constexpr inline auto zethropol::earthquake::EarthquakeModel::qt_create_metaobjectdata<qt_meta_tag_ZN9zethropol10earthquake15EarthquakeModelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "zethropol::earthquake::EarthquakeModel",
        "QML.Element",
        "auto",
        "dataUpdated",
        "",
        "loadingChanged",
        "statusChanged",
        "notificationSettingsChanged",
        "networkStateChanged",
        "significantEarthquakeDetected",
        "eventId",
        "magnitude",
        "magnitudeType",
        "location",
        "turkeyTimeText",
        "refresh",
        "getEventAt",
        "QVariantMap",
        "row",
        "getAllEventAt",
        "index",
        "getEventById",
        "count",
        "allEvents",
        "QVariantList",
        "total24h",
        "maxMagnitude24h",
        "m4PlusCount24h",
        "truncated24h",
        "loading",
        "staleData",
        "lastError",
        "lastUpdatedTurkeyText",
        "notificationsEnabled",
        "notifyMinMagnitude",
        "systemOffline",
        "networkBackendAvailable",
        "Roles",
        "EventIdRole",
        "TimestampUtcRole",
        "TimestampTurkeyRole",
        "TimestampTurkeyTextRole",
        "LatitudeRole",
        "LongitudeRole",
        "DepthKmRole",
        "MagnitudeRole",
        "MagnitudeTypeRole",
        "CountryRole",
        "ProvinceRole",
        "DistrictRole",
        "NeighborhoodRole",
        "LocationRole",
        "IsEventUpdateRole",
        "LastUpdateUtcRole",
        "SourceRole"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'dataUpdated'
        QtMocHelpers::SignalData<void()>(3, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'loadingChanged'
        QtMocHelpers::SignalData<void()>(5, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'statusChanged'
        QtMocHelpers::SignalData<void()>(6, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'notificationSettingsChanged'
        QtMocHelpers::SignalData<void()>(7, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'networkStateChanged'
        QtMocHelpers::SignalData<void()>(8, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'significantEarthquakeDetected'
        QtMocHelpers::SignalData<void(const QString &, double, const QString &, const QString &, const QString &)>(9, 4, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 10 }, { QMetaType::Double, 11 }, { QMetaType::QString, 12 }, { QMetaType::QString, 13 },
            { QMetaType::QString, 14 },
        }}),
        // Method 'refresh'
        QtMocHelpers::MethodData<void()>(15, 4, QMC::AccessPublic, QMetaType::Void),
        // Method 'getEventAt'
        QtMocHelpers::MethodData<QVariantMap(int) const>(16, 4, QMC::AccessPublic, 0x80000000 | 17, {{
            { QMetaType::Int, 18 },
        }}),
        // Method 'getAllEventAt'
        QtMocHelpers::MethodData<QVariantMap(int) const>(19, 4, QMC::AccessPublic, 0x80000000 | 17, {{
            { QMetaType::Int, 20 },
        }}),
        // Method 'getEventById'
        QtMocHelpers::MethodData<QVariantMap(const QString &) const>(21, 4, QMC::AccessPublic, 0x80000000 | 17, {{
            { QMetaType::QString, 10 },
        }}),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'count'
        QtMocHelpers::PropertyData<int>(22, QMetaType::Int, QMC::DefaultPropertyFlags, 0),
        // property 'allEvents'
        QtMocHelpers::PropertyData<QVariantList>(23, 0x80000000 | 24, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'total24h'
        QtMocHelpers::PropertyData<int>(25, QMetaType::Int, QMC::DefaultPropertyFlags, 0),
        // property 'maxMagnitude24h'
        QtMocHelpers::PropertyData<double>(26, QMetaType::Double, QMC::DefaultPropertyFlags, 0),
        // property 'm4PlusCount24h'
        QtMocHelpers::PropertyData<int>(27, QMetaType::Int, QMC::DefaultPropertyFlags, 0),
        // property 'truncated24h'
        QtMocHelpers::PropertyData<bool>(28, QMetaType::Bool, QMC::DefaultPropertyFlags, 0),
        // property 'loading'
        QtMocHelpers::PropertyData<bool>(29, QMetaType::Bool, QMC::DefaultPropertyFlags, 1),
        // property 'staleData'
        QtMocHelpers::PropertyData<bool>(30, QMetaType::Bool, QMC::DefaultPropertyFlags, 2),
        // property 'lastError'
        QtMocHelpers::PropertyData<QString>(31, QMetaType::QString, QMC::DefaultPropertyFlags, 2),
        // property 'lastUpdatedTurkeyText'
        QtMocHelpers::PropertyData<QString>(32, QMetaType::QString, QMC::DefaultPropertyFlags, 0),
        // property 'notificationsEnabled'
        QtMocHelpers::PropertyData<bool>(33, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 3),
        // property 'notifyMinMagnitude'
        QtMocHelpers::PropertyData<double>(34, QMetaType::Double, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 3),
        // property 'systemOffline'
        QtMocHelpers::PropertyData<bool>(35, QMetaType::Bool, QMC::DefaultPropertyFlags, 4),
        // property 'networkBackendAvailable'
        QtMocHelpers::PropertyData<bool>(36, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Constant),
    };
    QtMocHelpers::UintData qt_enums {
        // enum 'Roles'
        QtMocHelpers::EnumData<enum Roles>(37, 37, QMC::EnumFlags{}).add({
            {   38, Roles::EventIdRole },
            {   39, Roles::TimestampUtcRole },
            {   40, Roles::TimestampTurkeyRole },
            {   41, Roles::TimestampTurkeyTextRole },
            {   42, Roles::LatitudeRole },
            {   43, Roles::LongitudeRole },
            {   44, Roles::DepthKmRole },
            {   45, Roles::MagnitudeRole },
            {   46, Roles::MagnitudeTypeRole },
            {   47, Roles::CountryRole },
            {   48, Roles::ProvinceRole },
            {   49, Roles::DistrictRole },
            {   50, Roles::NeighborhoodRole },
            {   51, Roles::LocationRole },
            {   52, Roles::IsEventUpdateRole },
            {   53, Roles::LastUpdateUtcRole },
            {   54, Roles::SourceRole },
        }),
    };
    QtMocHelpers::UintData qt_constructors {};
    QtMocHelpers::ClassInfos qt_classinfo({
            {    1,    2 },
    });
    return QtMocHelpers::metaObjectData<EarthquakeModel, void>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums, qt_constructors, qt_classinfo);
}
Q_CONSTINIT const QMetaObject zethropol::earthquake::EarthquakeModel::staticMetaObject = { {
    QMetaObject::SuperData::link<QAbstractListModel::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol10earthquake15EarthquakeModelE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol10earthquake15EarthquakeModelE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9zethropol10earthquake15EarthquakeModelE_t>.metaTypes,
    nullptr
} };

void zethropol::earthquake::EarthquakeModel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<EarthquakeModel *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->dataUpdated(); break;
        case 1: _t->loadingChanged(); break;
        case 2: _t->statusChanged(); break;
        case 3: _t->notificationSettingsChanged(); break;
        case 4: _t->networkStateChanged(); break;
        case 5: _t->significantEarthquakeDetected((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[5]))); break;
        case 6: _t->refresh(); break;
        case 7: { QVariantMap _r = _t->getEventAt((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 8: { QVariantMap _r = _t->getAllEventAt((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 9: { QVariantMap _r = _t->getEventById((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (EarthquakeModel::*)()>(_a, &EarthquakeModel::dataUpdated, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (EarthquakeModel::*)()>(_a, &EarthquakeModel::loadingChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (EarthquakeModel::*)()>(_a, &EarthquakeModel::statusChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (EarthquakeModel::*)()>(_a, &EarthquakeModel::notificationSettingsChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (EarthquakeModel::*)()>(_a, &EarthquakeModel::networkStateChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (EarthquakeModel::*)(const QString & , double , const QString & , const QString & , const QString & )>(_a, &EarthquakeModel::significantEarthquakeDetected, 5))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<int*>(_v) = _t->rowCount(); break;
        case 1: *reinterpret_cast<QVariantList*>(_v) = _t->allEvents(); break;
        case 2: *reinterpret_cast<int*>(_v) = _t->total24h(); break;
        case 3: *reinterpret_cast<double*>(_v) = _t->maxMagnitude24h(); break;
        case 4: *reinterpret_cast<int*>(_v) = _t->m4PlusCount24h(); break;
        case 5: *reinterpret_cast<bool*>(_v) = _t->truncated24h(); break;
        case 6: *reinterpret_cast<bool*>(_v) = _t->loading(); break;
        case 7: *reinterpret_cast<bool*>(_v) = _t->staleData(); break;
        case 8: *reinterpret_cast<QString*>(_v) = _t->lastError(); break;
        case 9: *reinterpret_cast<QString*>(_v) = _t->lastUpdatedTurkeyText(); break;
        case 10: *reinterpret_cast<bool*>(_v) = _t->notificationsEnabled(); break;
        case 11: *reinterpret_cast<double*>(_v) = _t->notifyMinMagnitude(); break;
        case 12: *reinterpret_cast<bool*>(_v) = _t->systemOffline(); break;
        case 13: *reinterpret_cast<bool*>(_v) = _t->networkBackendAvailable(); break;
        default: break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 10: _t->setNotificationsEnabled(*reinterpret_cast<bool*>(_v)); break;
        case 11: _t->setNotifyMinMagnitude(*reinterpret_cast<double*>(_v)); break;
        default: break;
        }
    }
}

const QMetaObject *zethropol::earthquake::EarthquakeModel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *zethropol::earthquake::EarthquakeModel::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol10earthquake15EarthquakeModelE_t>.strings))
        return static_cast<void*>(this);
    return QAbstractListModel::qt_metacast(_clname);
}

int zethropol::earthquake::EarthquakeModel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QAbstractListModel::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 10)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 10;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 10)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 10;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 14;
    }
    return _id;
}

// SIGNAL 0
void zethropol::earthquake::EarthquakeModel::dataUpdated()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void zethropol::earthquake::EarthquakeModel::loadingChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void zethropol::earthquake::EarthquakeModel::statusChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void zethropol::earthquake::EarthquakeModel::notificationSettingsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void zethropol::earthquake::EarthquakeModel::networkStateChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void zethropol::earthquake::EarthquakeModel::significantEarthquakeDetected(const QString & _t1, double _t2, const QString & _t3, const QString & _t4, const QString & _t5)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 5, nullptr, _t1, _t2, _t3, _t4, _t5);
}
QT_WARNING_POP
