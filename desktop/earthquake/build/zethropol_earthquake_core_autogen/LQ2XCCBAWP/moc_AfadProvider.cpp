/****************************************************************************
** Meta object code from reading C++ file 'AfadProvider.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../plugin/src/AfadProvider.h"
#include <QtNetwork/QSslError>
#include <QtCore/qmetatype.h>
#include <QtCore/QList>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'AfadProvider.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9zethropol10earthquake12AfadProviderE_t {};
} // unnamed namespace

template <> constexpr inline auto zethropol::earthquake::AfadProvider::qt_create_metaobjectdata<qt_meta_tag_ZN9zethropol10earthquake12AfadProviderE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "zethropol::earthquake::AfadProvider",
        "fetchSucceeded",
        "",
        "QList<zethropol::earthquake::QuakeEvent>",
        "events",
        "rawRecordCount",
        "significantFetchSucceeded",
        "fetchFailed",
        "errorMessage"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'fetchSucceeded'
        QtMocHelpers::SignalData<void(const QVector<zethropol::earthquake::QuakeEvent> &, int)>(1, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 3, 4 }, { QMetaType::Int, 5 },
        }}),
        // Signal 'significantFetchSucceeded'
        QtMocHelpers::SignalData<void(const QVector<zethropol::earthquake::QuakeEvent> &)>(6, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 3, 4 },
        }}),
        // Signal 'fetchFailed'
        QtMocHelpers::SignalData<void(const QString &)>(7, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 8 },
        }}),
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<AfadProvider, qt_meta_tag_ZN9zethropol10earthquake12AfadProviderE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject zethropol::earthquake::AfadProvider::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol10earthquake12AfadProviderE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol10earthquake12AfadProviderE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9zethropol10earthquake12AfadProviderE_t>.metaTypes,
    nullptr
} };

void zethropol::earthquake::AfadProvider::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<AfadProvider *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->fetchSucceeded((*reinterpret_cast<std::add_pointer_t<QList<zethropol::earthquake::QuakeEvent>>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2]))); break;
        case 1: _t->significantFetchSucceeded((*reinterpret_cast<std::add_pointer_t<QList<zethropol::earthquake::QuakeEvent>>>(_a[1]))); break;
        case 2: _t->fetchFailed((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (AfadProvider::*)(const QVector<zethropol::earthquake::QuakeEvent> & , int )>(_a, &AfadProvider::fetchSucceeded, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (AfadProvider::*)(const QVector<zethropol::earthquake::QuakeEvent> & )>(_a, &AfadProvider::significantFetchSucceeded, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (AfadProvider::*)(const QString & )>(_a, &AfadProvider::fetchFailed, 2))
            return;
    }
}

const QMetaObject *zethropol::earthquake::AfadProvider::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *zethropol::earthquake::AfadProvider::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol10earthquake12AfadProviderE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int zethropol::earthquake::AfadProvider::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 3)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 3;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 3)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 3;
    }
    return _id;
}

// SIGNAL 0
void zethropol::earthquake::AfadProvider::fetchSucceeded(const QVector<zethropol::earthquake::QuakeEvent> & _t1, int _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1, _t2);
}

// SIGNAL 1
void zethropol::earthquake::AfadProvider::significantFetchSucceeded(const QVector<zethropol::earthquake::QuakeEvent> & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 1, nullptr, _t1);
}

// SIGNAL 2
void zethropol::earthquake::AfadProvider::fetchFailed(const QString & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 2, nullptr, _t1);
}
QT_WARNING_POP
