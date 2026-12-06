/****************************************************************************
** Meta object code from reading C++ file 'QuickAccessModel.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../plugin/src/QuickAccessModel.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'QuickAccessModel.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9zethropol11quickaccess16QuickAccessModelE_t {};
} // unnamed namespace

template <> constexpr inline auto zethropol::quickaccess::QuickAccessModel::qt_create_metaobjectdata<qt_meta_tag_ZN9zethropol11quickaccess16QuickAccessModelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "zethropol::quickaccess::QuickAccessModel",
        "QML.Element",
        "auto",
        "storagePathChanged",
        "",
        "homeOverrideChanged",
        "dryRunOpenChanged",
        "hideMissingChanged",
        "filterModeChanged",
        "searchQueryChanged",
        "countsChanged",
        "lastErrorChanged",
        "openStateChanged",
        "opened",
        "id",
        "name",
        "url",
        "addCustomItem",
        "target",
        "kind",
        "pinned",
        "togglePinned",
        "moveItemUp",
        "moveItemDown",
        "removeItem",
        "restoreDefaults",
        "openItem",
        "reload",
        "storagePath",
        "homeOverride",
        "dryRunOpen",
        "hideMissing",
        "filterMode",
        "searchQuery",
        "totalCount",
        "pinnedCount",
        "filteredCount",
        "lastError",
        "lastOpenedName",
        "lastOpenedUrl"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'storagePathChanged'
        QtMocHelpers::SignalData<void()>(3, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'homeOverrideChanged'
        QtMocHelpers::SignalData<void()>(5, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'dryRunOpenChanged'
        QtMocHelpers::SignalData<void()>(6, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'hideMissingChanged'
        QtMocHelpers::SignalData<void()>(7, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'filterModeChanged'
        QtMocHelpers::SignalData<void()>(8, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'searchQueryChanged'
        QtMocHelpers::SignalData<void()>(9, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'countsChanged'
        QtMocHelpers::SignalData<void()>(10, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'lastErrorChanged'
        QtMocHelpers::SignalData<void()>(11, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'openStateChanged'
        QtMocHelpers::SignalData<void()>(12, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'opened'
        QtMocHelpers::SignalData<void(const QString &, const QString &, const QString &)>(13, 4, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 14 }, { QMetaType::QString, 15 }, { QMetaType::QString, 16 },
        }}),
        // Method 'addCustomItem'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &, bool)>(17, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 15 }, { QMetaType::QString, 18 }, { QMetaType::QString, 19 }, { QMetaType::Bool, 20 },
        }}),
        // Method 'addCustomItem'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &)>(17, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 15 }, { QMetaType::QString, 18 }, { QMetaType::QString, 19 },
        }}),
        // Method 'addCustomItem'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(17, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 15 }, { QMetaType::QString, 18 },
        }}),
        // Method 'togglePinned'
        QtMocHelpers::MethodData<bool(const QString &)>(21, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 14 },
        }}),
        // Method 'moveItemUp'
        QtMocHelpers::MethodData<bool(const QString &)>(22, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 14 },
        }}),
        // Method 'moveItemDown'
        QtMocHelpers::MethodData<bool(const QString &)>(23, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 14 },
        }}),
        // Method 'removeItem'
        QtMocHelpers::MethodData<bool(const QString &)>(24, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 14 },
        }}),
        // Method 'restoreDefaults'
        QtMocHelpers::MethodData<int()>(25, 4, QMC::AccessPublic, QMetaType::Int),
        // Method 'openItem'
        QtMocHelpers::MethodData<bool(const QString &)>(26, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 14 },
        }}),
        // Method 'reload'
        QtMocHelpers::MethodData<bool()>(27, 4, QMC::AccessPublic, QMetaType::Bool),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'storagePath'
        QtMocHelpers::PropertyData<QString>(28, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 0),
        // property 'homeOverride'
        QtMocHelpers::PropertyData<QString>(29, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 1),
        // property 'dryRunOpen'
        QtMocHelpers::PropertyData<bool>(30, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 2),
        // property 'hideMissing'
        QtMocHelpers::PropertyData<bool>(31, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 3),
        // property 'filterMode'
        QtMocHelpers::PropertyData<QString>(32, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 4),
        // property 'searchQuery'
        QtMocHelpers::PropertyData<QString>(33, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 5),
        // property 'totalCount'
        QtMocHelpers::PropertyData<int>(34, QMetaType::Int, QMC::DefaultPropertyFlags, 6),
        // property 'pinnedCount'
        QtMocHelpers::PropertyData<int>(35, QMetaType::Int, QMC::DefaultPropertyFlags, 6),
        // property 'filteredCount'
        QtMocHelpers::PropertyData<int>(36, QMetaType::Int, QMC::DefaultPropertyFlags, 6),
        // property 'lastError'
        QtMocHelpers::PropertyData<QString>(37, QMetaType::QString, QMC::DefaultPropertyFlags, 7),
        // property 'lastOpenedName'
        QtMocHelpers::PropertyData<QString>(38, QMetaType::QString, QMC::DefaultPropertyFlags, 8),
        // property 'lastOpenedUrl'
        QtMocHelpers::PropertyData<QString>(39, QMetaType::QString, QMC::DefaultPropertyFlags, 8),
    };
    QtMocHelpers::UintData qt_enums {
    };
    QtMocHelpers::UintData qt_constructors {};
    QtMocHelpers::ClassInfos qt_classinfo({
            {    1,    2 },
    });
    return QtMocHelpers::metaObjectData<QuickAccessModel, void>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums, qt_constructors, qt_classinfo);
}
Q_CONSTINIT const QMetaObject zethropol::quickaccess::QuickAccessModel::staticMetaObject = { {
    QMetaObject::SuperData::link<QAbstractListModel::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11quickaccess16QuickAccessModelE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11quickaccess16QuickAccessModelE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9zethropol11quickaccess16QuickAccessModelE_t>.metaTypes,
    nullptr
} };

void zethropol::quickaccess::QuickAccessModel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<QuickAccessModel *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->storagePathChanged(); break;
        case 1: _t->homeOverrideChanged(); break;
        case 2: _t->dryRunOpenChanged(); break;
        case 3: _t->hideMissingChanged(); break;
        case 4: _t->filterModeChanged(); break;
        case 5: _t->searchQueryChanged(); break;
        case 6: _t->countsChanged(); break;
        case 7: _t->lastErrorChanged(); break;
        case 8: _t->openStateChanged(); break;
        case 9: _t->opened((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3]))); break;
        case 10: { QString _r = _t->addCustomItem((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[4])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 11: { QString _r = _t->addCustomItem((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 12: { QString _r = _t->addCustomItem((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 13: { bool _r = _t->togglePinned((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 14: { bool _r = _t->moveItemUp((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 15: { bool _r = _t->moveItemDown((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 16: { bool _r = _t->removeItem((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 17: { int _r = _t->restoreDefaults();
            if (_a[0]) *reinterpret_cast<int*>(_a[0]) = std::move(_r); }  break;
        case 18: { bool _r = _t->openItem((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 19: { bool _r = _t->reload();
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::storagePathChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::homeOverrideChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::dryRunOpenChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::hideMissingChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::filterModeChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::searchQueryChanged, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::countsChanged, 6))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::lastErrorChanged, 7))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)()>(_a, &QuickAccessModel::openStateChanged, 8))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickAccessModel::*)(const QString & , const QString & , const QString & )>(_a, &QuickAccessModel::opened, 9))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<QString*>(_v) = _t->storagePath(); break;
        case 1: *reinterpret_cast<QString*>(_v) = _t->homeOverride(); break;
        case 2: *reinterpret_cast<bool*>(_v) = _t->dryRunOpen(); break;
        case 3: *reinterpret_cast<bool*>(_v) = _t->hideMissing(); break;
        case 4: *reinterpret_cast<QString*>(_v) = _t->filterMode(); break;
        case 5: *reinterpret_cast<QString*>(_v) = _t->searchQuery(); break;
        case 6: *reinterpret_cast<int*>(_v) = _t->totalCount(); break;
        case 7: *reinterpret_cast<int*>(_v) = _t->pinnedCount(); break;
        case 8: *reinterpret_cast<int*>(_v) = _t->filteredCount(); break;
        case 9: *reinterpret_cast<QString*>(_v) = _t->lastError(); break;
        case 10: *reinterpret_cast<QString*>(_v) = _t->lastOpenedName(); break;
        case 11: *reinterpret_cast<QString*>(_v) = _t->lastOpenedUrl(); break;
        default: break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: _t->setStoragePath(*reinterpret_cast<QString*>(_v)); break;
        case 1: _t->setHomeOverride(*reinterpret_cast<QString*>(_v)); break;
        case 2: _t->setDryRunOpen(*reinterpret_cast<bool*>(_v)); break;
        case 3: _t->setHideMissing(*reinterpret_cast<bool*>(_v)); break;
        case 4: _t->setFilterMode(*reinterpret_cast<QString*>(_v)); break;
        case 5: _t->setSearchQuery(*reinterpret_cast<QString*>(_v)); break;
        default: break;
        }
    }
}

const QMetaObject *zethropol::quickaccess::QuickAccessModel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *zethropol::quickaccess::QuickAccessModel::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11quickaccess16QuickAccessModelE_t>.strings))
        return static_cast<void*>(this);
    return QAbstractListModel::qt_metacast(_clname);
}

int zethropol::quickaccess::QuickAccessModel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QAbstractListModel::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 20)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 20;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 20)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 20;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 12;
    }
    return _id;
}

// SIGNAL 0
void zethropol::quickaccess::QuickAccessModel::storagePathChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void zethropol::quickaccess::QuickAccessModel::homeOverrideChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void zethropol::quickaccess::QuickAccessModel::dryRunOpenChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void zethropol::quickaccess::QuickAccessModel::hideMissingChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void zethropol::quickaccess::QuickAccessModel::filterModeChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void zethropol::quickaccess::QuickAccessModel::searchQueryChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 5, nullptr);
}

// SIGNAL 6
void zethropol::quickaccess::QuickAccessModel::countsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 6, nullptr);
}

// SIGNAL 7
void zethropol::quickaccess::QuickAccessModel::lastErrorChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 7, nullptr);
}

// SIGNAL 8
void zethropol::quickaccess::QuickAccessModel::openStateChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 8, nullptr);
}

// SIGNAL 9
void zethropol::quickaccess::QuickAccessModel::opened(const QString & _t1, const QString & _t2, const QString & _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 9, nullptr, _t1, _t2, _t3);
}
QT_WARNING_POP
