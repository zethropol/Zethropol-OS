/****************************************************************************
** Meta object code from reading C++ file 'QuickLaunchModel.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../plugin/src/QuickLaunchModel.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'QuickLaunchModel.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9zethropol11quicklaunch16QuickLaunchModelE_t {};
} // unnamed namespace

template <> constexpr inline auto zethropol::quicklaunch::QuickLaunchModel::qt_create_metaobjectdata<qt_meta_tag_ZN9zethropol11quicklaunch16QuickLaunchModelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "zethropol::quicklaunch::QuickLaunchModel",
        "QML.Element",
        "auto",
        "storagePathChanged",
        "",
        "desktopDirsChanged",
        "dryRunLaunchChanged",
        "viewModeChanged",
        "searchQueryChanged",
        "countsChanged",
        "lastErrorChanged",
        "launchStateChanged",
        "launched",
        "id",
        "name",
        "command",
        "rescanApplications",
        "addFavoriteFromApp",
        "desktopId",
        "addCustomLauncher",
        "execCommand",
        "description",
        "icon",
        "pinned",
        "togglePinned",
        "moveFavoriteUp",
        "moveFavoriteDown",
        "removeFavorite",
        "launchItem",
        "isFavorite",
        "reload",
        "storagePath",
        "desktopDirs",
        "dryRunLaunch",
        "viewMode",
        "searchQuery",
        "favoritesCount",
        "installedCount",
        "filteredCount",
        "lastError",
        "lastLaunchedName",
        "lastLaunchedCommand"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'storagePathChanged'
        QtMocHelpers::SignalData<void()>(3, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'desktopDirsChanged'
        QtMocHelpers::SignalData<void()>(5, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'dryRunLaunchChanged'
        QtMocHelpers::SignalData<void()>(6, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'viewModeChanged'
        QtMocHelpers::SignalData<void()>(7, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'searchQueryChanged'
        QtMocHelpers::SignalData<void()>(8, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'countsChanged'
        QtMocHelpers::SignalData<void()>(9, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'lastErrorChanged'
        QtMocHelpers::SignalData<void()>(10, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'launchStateChanged'
        QtMocHelpers::SignalData<void()>(11, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'launched'
        QtMocHelpers::SignalData<void(const QString &, const QString &, const QString &)>(12, 4, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 13 }, { QMetaType::QString, 14 }, { QMetaType::QString, 15 },
        }}),
        // Method 'rescanApplications'
        QtMocHelpers::MethodData<void()>(16, 4, QMC::AccessPublic, QMetaType::Void),
        // Method 'addFavoriteFromApp'
        QtMocHelpers::MethodData<bool(const QString &)>(17, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 18 },
        }}),
        // Method 'addCustomLauncher'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &, const QString &, bool)>(19, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 14 }, { QMetaType::QString, 20 }, { QMetaType::QString, 21 }, { QMetaType::QString, 22 },
            { QMetaType::Bool, 23 },
        }}),
        // Method 'addCustomLauncher'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &, const QString &)>(19, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 14 }, { QMetaType::QString, 20 }, { QMetaType::QString, 21 }, { QMetaType::QString, 22 },
        }}),
        // Method 'addCustomLauncher'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &)>(19, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 14 }, { QMetaType::QString, 20 }, { QMetaType::QString, 21 },
        }}),
        // Method 'addCustomLauncher'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(19, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 14 }, { QMetaType::QString, 20 },
        }}),
        // Method 'togglePinned'
        QtMocHelpers::MethodData<bool(const QString &)>(24, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 13 },
        }}),
        // Method 'moveFavoriteUp'
        QtMocHelpers::MethodData<bool(const QString &)>(25, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 13 },
        }}),
        // Method 'moveFavoriteDown'
        QtMocHelpers::MethodData<bool(const QString &)>(26, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 13 },
        }}),
        // Method 'removeFavorite'
        QtMocHelpers::MethodData<bool(const QString &)>(27, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 13 },
        }}),
        // Method 'launchItem'
        QtMocHelpers::MethodData<bool(const QString &)>(28, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 13 },
        }}),
        // Method 'isFavorite'
        QtMocHelpers::MethodData<bool(const QString &) const>(29, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 13 },
        }}),
        // Method 'reload'
        QtMocHelpers::MethodData<bool()>(30, 4, QMC::AccessPublic, QMetaType::Bool),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'storagePath'
        QtMocHelpers::PropertyData<QString>(31, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 0),
        // property 'desktopDirs'
        QtMocHelpers::PropertyData<QStringList>(32, QMetaType::QStringList, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 1),
        // property 'dryRunLaunch'
        QtMocHelpers::PropertyData<bool>(33, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 2),
        // property 'viewMode'
        QtMocHelpers::PropertyData<QString>(34, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 3),
        // property 'searchQuery'
        QtMocHelpers::PropertyData<QString>(35, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 4),
        // property 'favoritesCount'
        QtMocHelpers::PropertyData<int>(36, QMetaType::Int, QMC::DefaultPropertyFlags, 5),
        // property 'installedCount'
        QtMocHelpers::PropertyData<int>(37, QMetaType::Int, QMC::DefaultPropertyFlags, 5),
        // property 'filteredCount'
        QtMocHelpers::PropertyData<int>(38, QMetaType::Int, QMC::DefaultPropertyFlags, 5),
        // property 'lastError'
        QtMocHelpers::PropertyData<QString>(39, QMetaType::QString, QMC::DefaultPropertyFlags, 6),
        // property 'lastLaunchedName'
        QtMocHelpers::PropertyData<QString>(40, QMetaType::QString, QMC::DefaultPropertyFlags, 7),
        // property 'lastLaunchedCommand'
        QtMocHelpers::PropertyData<QString>(41, QMetaType::QString, QMC::DefaultPropertyFlags, 7),
    };
    QtMocHelpers::UintData qt_enums {
    };
    QtMocHelpers::UintData qt_constructors {};
    QtMocHelpers::ClassInfos qt_classinfo({
            {    1,    2 },
    });
    return QtMocHelpers::metaObjectData<QuickLaunchModel, void>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums, qt_constructors, qt_classinfo);
}
Q_CONSTINIT const QMetaObject zethropol::quicklaunch::QuickLaunchModel::staticMetaObject = { {
    QMetaObject::SuperData::link<QAbstractListModel::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11quicklaunch16QuickLaunchModelE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11quicklaunch16QuickLaunchModelE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9zethropol11quicklaunch16QuickLaunchModelE_t>.metaTypes,
    nullptr
} };

void zethropol::quicklaunch::QuickLaunchModel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<QuickLaunchModel *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->storagePathChanged(); break;
        case 1: _t->desktopDirsChanged(); break;
        case 2: _t->dryRunLaunchChanged(); break;
        case 3: _t->viewModeChanged(); break;
        case 4: _t->searchQueryChanged(); break;
        case 5: _t->countsChanged(); break;
        case 6: _t->lastErrorChanged(); break;
        case 7: _t->launchStateChanged(); break;
        case 8: _t->launched((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3]))); break;
        case 9: _t->rescanApplications(); break;
        case 10: { bool _r = _t->addFavoriteFromApp((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 11: { QString _r = _t->addCustomLauncher((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[5])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 12: { QString _r = _t->addCustomLauncher((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 13: { QString _r = _t->addCustomLauncher((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 14: { QString _r = _t->addCustomLauncher((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 15: { bool _r = _t->togglePinned((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 16: { bool _r = _t->moveFavoriteUp((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 17: { bool _r = _t->moveFavoriteDown((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 18: { bool _r = _t->removeFavorite((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 19: { bool _r = _t->launchItem((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 20: { bool _r = _t->isFavorite((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 21: { bool _r = _t->reload();
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)()>(_a, &QuickLaunchModel::storagePathChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)()>(_a, &QuickLaunchModel::desktopDirsChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)()>(_a, &QuickLaunchModel::dryRunLaunchChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)()>(_a, &QuickLaunchModel::viewModeChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)()>(_a, &QuickLaunchModel::searchQueryChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)()>(_a, &QuickLaunchModel::countsChanged, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)()>(_a, &QuickLaunchModel::lastErrorChanged, 6))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)()>(_a, &QuickLaunchModel::launchStateChanged, 7))
            return;
        if (QtMocHelpers::indexOfMethod<void (QuickLaunchModel::*)(const QString & , const QString & , const QString & )>(_a, &QuickLaunchModel::launched, 8))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<QString*>(_v) = _t->storagePath(); break;
        case 1: *reinterpret_cast<QStringList*>(_v) = _t->desktopDirs(); break;
        case 2: *reinterpret_cast<bool*>(_v) = _t->dryRunLaunch(); break;
        case 3: *reinterpret_cast<QString*>(_v) = _t->viewMode(); break;
        case 4: *reinterpret_cast<QString*>(_v) = _t->searchQuery(); break;
        case 5: *reinterpret_cast<int*>(_v) = _t->favoritesCount(); break;
        case 6: *reinterpret_cast<int*>(_v) = _t->installedCount(); break;
        case 7: *reinterpret_cast<int*>(_v) = _t->filteredCount(); break;
        case 8: *reinterpret_cast<QString*>(_v) = _t->lastError(); break;
        case 9: *reinterpret_cast<QString*>(_v) = _t->lastLaunchedName(); break;
        case 10: *reinterpret_cast<QString*>(_v) = _t->lastLaunchedCommand(); break;
        default: break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: _t->setStoragePath(*reinterpret_cast<QString*>(_v)); break;
        case 1: _t->setDesktopDirs(*reinterpret_cast<QStringList*>(_v)); break;
        case 2: _t->setDryRunLaunch(*reinterpret_cast<bool*>(_v)); break;
        case 3: _t->setViewMode(*reinterpret_cast<QString*>(_v)); break;
        case 4: _t->setSearchQuery(*reinterpret_cast<QString*>(_v)); break;
        default: break;
        }
    }
}

const QMetaObject *zethropol::quicklaunch::QuickLaunchModel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *zethropol::quicklaunch::QuickLaunchModel::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11quicklaunch16QuickLaunchModelE_t>.strings))
        return static_cast<void*>(this);
    return QAbstractListModel::qt_metacast(_clname);
}

int zethropol::quicklaunch::QuickLaunchModel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QAbstractListModel::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 22)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 22;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 22)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 22;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 11;
    }
    return _id;
}

// SIGNAL 0
void zethropol::quicklaunch::QuickLaunchModel::storagePathChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void zethropol::quicklaunch::QuickLaunchModel::desktopDirsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void zethropol::quicklaunch::QuickLaunchModel::dryRunLaunchChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void zethropol::quicklaunch::QuickLaunchModel::viewModeChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void zethropol::quicklaunch::QuickLaunchModel::searchQueryChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void zethropol::quicklaunch::QuickLaunchModel::countsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 5, nullptr);
}

// SIGNAL 6
void zethropol::quicklaunch::QuickLaunchModel::lastErrorChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 6, nullptr);
}

// SIGNAL 7
void zethropol::quicklaunch::QuickLaunchModel::launchStateChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 7, nullptr);
}

// SIGNAL 8
void zethropol::quicklaunch::QuickLaunchModel::launched(const QString & _t1, const QString & _t2, const QString & _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 8, nullptr, _t1, _t2, _t3);
}
QT_WARNING_POP
