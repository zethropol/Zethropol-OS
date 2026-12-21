/****************************************************************************
** Meta object code from reading C++ file 'BirthdayStore.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../plugin/src/BirthdayStore.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'BirthdayStore.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9zethropol8birthday13BirthdayStoreE_t {};
} // unnamed namespace

template <> constexpr inline auto zethropol::birthday::BirthdayStore::qt_create_metaobjectdata<qt_meta_tag_ZN9zethropol8birthday13BirthdayStoreE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "zethropol::birthday::BirthdayStore",
        "QML.Element",
        "auto",
        "recordsChanged",
        "",
        "colorsChanged",
        "errorChanged",
        "isValidDayMonth",
        "day",
        "month",
        "monthNameTr",
        "weekdayLabelsTr",
        "weekStartsMonday",
        "categoryLabelTr",
        "categoryId",
        "addBirthday",
        "firstName",
        "lastName",
        "updateBirthday",
        "id",
        "removeBirthday",
        "birthdaysOn",
        "QVariantList",
        "buildMonthGrid",
        "year",
        "markerColorForDate",
        "records",
        "recordCount",
        "lastError",
        "familyColor",
        "friendColor",
        "otherColor",
        "multiBirthdayColor"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'recordsChanged'
        QtMocHelpers::SignalData<void()>(3, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'colorsChanged'
        QtMocHelpers::SignalData<void()>(5, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'errorChanged'
        QtMocHelpers::SignalData<void()>(6, 4, QMC::AccessPublic, QMetaType::Void),
        // Method 'isValidDayMonth'
        QtMocHelpers::MethodData<bool(int, int)>(7, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::Int, 8 }, { QMetaType::Int, 9 },
        }}),
        // Method 'monthNameTr'
        QtMocHelpers::MethodData<QString(int)>(10, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::Int, 9 },
        }}),
        // Method 'weekdayLabelsTr'
        QtMocHelpers::MethodData<QStringList(bool)>(11, 4, QMC::AccessPublic, QMetaType::QStringList, {{
            { QMetaType::Bool, 12 },
        }}),
        // Method 'categoryLabelTr'
        QtMocHelpers::MethodData<QString(const QString &)>(13, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 14 },
        }}),
        // Method 'addBirthday'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, int, int, const QString &)>(15, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 16 }, { QMetaType::QString, 17 }, { QMetaType::Int, 8 }, { QMetaType::Int, 9 },
            { QMetaType::QString, 14 },
        }}),
        // Method 'updateBirthday'
        QtMocHelpers::MethodData<bool(const QString &, const QString &, const QString &, int, int, const QString &)>(18, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 19 }, { QMetaType::QString, 16 }, { QMetaType::QString, 17 }, { QMetaType::Int, 8 },
            { QMetaType::Int, 9 }, { QMetaType::QString, 14 },
        }}),
        // Method 'removeBirthday'
        QtMocHelpers::MethodData<bool(const QString &)>(20, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 19 },
        }}),
        // Method 'birthdaysOn'
        QtMocHelpers::MethodData<QVariantList(int, int) const>(21, 4, QMC::AccessPublic, 0x80000000 | 22, {{
            { QMetaType::Int, 9 }, { QMetaType::Int, 8 },
        }}),
        // Method 'buildMonthGrid'
        QtMocHelpers::MethodData<QVariantList(int, int, bool) const>(23, 4, QMC::AccessPublic, 0x80000000 | 22, {{
            { QMetaType::Int, 24 }, { QMetaType::Int, 9 }, { QMetaType::Bool, 12 },
        }}),
        // Method 'markerColorForDate'
        QtMocHelpers::MethodData<QString(int, int) const>(25, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::Int, 9 }, { QMetaType::Int, 8 },
        }}),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'records'
        QtMocHelpers::PropertyData<QVariantList>(26, 0x80000000 | 22, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'recordCount'
        QtMocHelpers::PropertyData<int>(27, QMetaType::Int, QMC::DefaultPropertyFlags, 0),
        // property 'lastError'
        QtMocHelpers::PropertyData<QString>(28, QMetaType::QString, QMC::DefaultPropertyFlags, 2),
        // property 'familyColor'
        QtMocHelpers::PropertyData<QString>(29, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 1),
        // property 'friendColor'
        QtMocHelpers::PropertyData<QString>(30, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 1),
        // property 'otherColor'
        QtMocHelpers::PropertyData<QString>(31, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 1),
        // property 'multiBirthdayColor'
        QtMocHelpers::PropertyData<QString>(32, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Constant),
    };
    QtMocHelpers::UintData qt_enums {
    };
    QtMocHelpers::UintData qt_constructors {};
    QtMocHelpers::ClassInfos qt_classinfo({
            {    1,    2 },
    });
    return QtMocHelpers::metaObjectData<BirthdayStore, void>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums, qt_constructors, qt_classinfo);
}
Q_CONSTINIT const QMetaObject zethropol::birthday::BirthdayStore::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol8birthday13BirthdayStoreE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol8birthday13BirthdayStoreE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9zethropol8birthday13BirthdayStoreE_t>.metaTypes,
    nullptr
} };

void zethropol::birthday::BirthdayStore::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<BirthdayStore *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->recordsChanged(); break;
        case 1: _t->colorsChanged(); break;
        case 2: _t->errorChanged(); break;
        case 3: { bool _r = _t->isValidDayMonth((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 4: { QString _r = _t->monthNameTr((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 5: { QStringList _r = _t->weekdayLabelsTr((*reinterpret_cast<std::add_pointer_t<bool>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QStringList*>(_a[0]) = std::move(_r); }  break;
        case 6: { QString _r = _t->categoryLabelTr((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 7: { QString _r = _t->addBirthday((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[5])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 8: { bool _r = _t->updateBirthday((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[5])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[6])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 9: { bool _r = _t->removeBirthday((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 10: { QVariantList _r = _t->birthdaysOn((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 11: { QVariantList _r = _t->buildMonthGrid((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 12: { QString _r = _t->markerColorForDate((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (BirthdayStore::*)()>(_a, &BirthdayStore::recordsChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (BirthdayStore::*)()>(_a, &BirthdayStore::colorsChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (BirthdayStore::*)()>(_a, &BirthdayStore::errorChanged, 2))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<QVariantList*>(_v) = _t->records(); break;
        case 1: *reinterpret_cast<int*>(_v) = _t->recordCount(); break;
        case 2: *reinterpret_cast<QString*>(_v) = _t->lastError(); break;
        case 3: *reinterpret_cast<QString*>(_v) = _t->familyColor(); break;
        case 4: *reinterpret_cast<QString*>(_v) = _t->friendColor(); break;
        case 5: *reinterpret_cast<QString*>(_v) = _t->otherColor(); break;
        case 6: *reinterpret_cast<QString*>(_v) = _t->multiBirthdayColor(); break;
        default: break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 3: _t->setFamilyColor(*reinterpret_cast<QString*>(_v)); break;
        case 4: _t->setFriendColor(*reinterpret_cast<QString*>(_v)); break;
        case 5: _t->setOtherColor(*reinterpret_cast<QString*>(_v)); break;
        default: break;
        }
    }
}

const QMetaObject *zethropol::birthday::BirthdayStore::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *zethropol::birthday::BirthdayStore::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol8birthday13BirthdayStoreE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int zethropol::birthday::BirthdayStore::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 13)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 13;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 13)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 13;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 7;
    }
    return _id;
}

// SIGNAL 0
void zethropol::birthday::BirthdayStore::recordsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void zethropol::birthday::BirthdayStore::colorsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void zethropol::birthday::BirthdayStore::errorChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}
QT_WARNING_POP
