/****************************************************************************
** Meta object code from reading C++ file 'NotesModel.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../plugin/src/NotesModel.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'NotesModel.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9zethropol5notes10NotesModelE_t {};
} // unnamed namespace

template <> constexpr inline auto zethropol::notes::NotesModel::qt_create_metaobjectdata<qt_meta_tag_ZN9zethropol5notes10NotesModelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "zethropol::notes::NotesModel",
        "QML.Element",
        "auto",
        "storagePathChanged",
        "",
        "filterModeChanged",
        "searchQueryChanged",
        "selectedNoteIdChanged",
        "countsChanged",
        "lastErrorChanged",
        "lastSavedAtChanged",
        "notesModified",
        "addNote",
        "title",
        "content",
        "pinned",
        "tag",
        "updateNote",
        "id",
        "togglePinned",
        "setPinned",
        "deleteNote",
        "getNote",
        "QVariantMap",
        "reload",
        "storagePath",
        "filterMode",
        "searchQuery",
        "selectedNoteId",
        "totalCount",
        "pinnedCount",
        "filteredCount",
        "lastError",
        "lastSavedAt"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'storagePathChanged'
        QtMocHelpers::SignalData<void()>(3, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'filterModeChanged'
        QtMocHelpers::SignalData<void()>(5, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'searchQueryChanged'
        QtMocHelpers::SignalData<void()>(6, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'selectedNoteIdChanged'
        QtMocHelpers::SignalData<void()>(7, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'countsChanged'
        QtMocHelpers::SignalData<void()>(8, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'lastErrorChanged'
        QtMocHelpers::SignalData<void()>(9, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'lastSavedAtChanged'
        QtMocHelpers::SignalData<void()>(10, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'notesModified'
        QtMocHelpers::SignalData<void()>(11, 4, QMC::AccessPublic, QMetaType::Void),
        // Method 'addNote'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, bool, const QString &)>(12, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 13 }, { QMetaType::QString, 14 }, { QMetaType::Bool, 15 }, { QMetaType::QString, 16 },
        }}),
        // Method 'addNote'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, bool)>(12, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 13 }, { QMetaType::QString, 14 }, { QMetaType::Bool, 15 },
        }}),
        // Method 'addNote'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(12, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 13 }, { QMetaType::QString, 14 },
        }}),
        // Method 'addNote'
        QtMocHelpers::MethodData<QString(const QString &)>(12, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 13 },
        }}),
        // Method 'updateNote'
        QtMocHelpers::MethodData<bool(const QString &, const QString &, const QString &, const QString &)>(17, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 18 }, { QMetaType::QString, 13 }, { QMetaType::QString, 14 }, { QMetaType::QString, 16 },
        }}),
        // Method 'updateNote'
        QtMocHelpers::MethodData<bool(const QString &, const QString &, const QString &)>(17, 4, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Bool, {{
            { QMetaType::QString, 18 }, { QMetaType::QString, 13 }, { QMetaType::QString, 14 },
        }}),
        // Method 'togglePinned'
        QtMocHelpers::MethodData<bool(const QString &)>(19, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 18 },
        }}),
        // Method 'setPinned'
        QtMocHelpers::MethodData<bool(const QString &, bool)>(20, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 18 }, { QMetaType::Bool, 15 },
        }}),
        // Method 'deleteNote'
        QtMocHelpers::MethodData<bool(const QString &)>(21, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 18 },
        }}),
        // Method 'getNote'
        QtMocHelpers::MethodData<QVariantMap(const QString &) const>(22, 4, QMC::AccessPublic, 0x80000000 | 23, {{
            { QMetaType::QString, 18 },
        }}),
        // Method 'reload'
        QtMocHelpers::MethodData<bool()>(24, 4, QMC::AccessPublic, QMetaType::Bool),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'storagePath'
        QtMocHelpers::PropertyData<QString>(25, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 0),
        // property 'filterMode'
        QtMocHelpers::PropertyData<QString>(26, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 1),
        // property 'searchQuery'
        QtMocHelpers::PropertyData<QString>(27, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 2),
        // property 'selectedNoteId'
        QtMocHelpers::PropertyData<QString>(28, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 3),
        // property 'totalCount'
        QtMocHelpers::PropertyData<int>(29, QMetaType::Int, QMC::DefaultPropertyFlags, 4),
        // property 'pinnedCount'
        QtMocHelpers::PropertyData<int>(30, QMetaType::Int, QMC::DefaultPropertyFlags, 4),
        // property 'filteredCount'
        QtMocHelpers::PropertyData<int>(31, QMetaType::Int, QMC::DefaultPropertyFlags, 4),
        // property 'lastError'
        QtMocHelpers::PropertyData<QString>(32, QMetaType::QString, QMC::DefaultPropertyFlags, 5),
        // property 'lastSavedAt'
        QtMocHelpers::PropertyData<QString>(33, QMetaType::QString, QMC::DefaultPropertyFlags, 6),
    };
    QtMocHelpers::UintData qt_enums {
    };
    QtMocHelpers::UintData qt_constructors {};
    QtMocHelpers::ClassInfos qt_classinfo({
            {    1,    2 },
    });
    return QtMocHelpers::metaObjectData<NotesModel, void>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums, qt_constructors, qt_classinfo);
}
Q_CONSTINIT const QMetaObject zethropol::notes::NotesModel::staticMetaObject = { {
    QMetaObject::SuperData::link<QAbstractListModel::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol5notes10NotesModelE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol5notes10NotesModelE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9zethropol5notes10NotesModelE_t>.metaTypes,
    nullptr
} };

void zethropol::notes::NotesModel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<NotesModel *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->storagePathChanged(); break;
        case 1: _t->filterModeChanged(); break;
        case 2: _t->searchQueryChanged(); break;
        case 3: _t->selectedNoteIdChanged(); break;
        case 4: _t->countsChanged(); break;
        case 5: _t->lastErrorChanged(); break;
        case 6: _t->lastSavedAtChanged(); break;
        case 7: _t->notesModified(); break;
        case 8: { QString _r = _t->addNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 9: { QString _r = _t->addNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 10: { QString _r = _t->addNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 11: { QString _r = _t->addNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 12: { bool _r = _t->updateNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 13: { bool _r = _t->updateNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 14: { bool _r = _t->togglePinned((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 15: { bool _r = _t->setPinned((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[2])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 16: { bool _r = _t->deleteNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 17: { QVariantMap _r = _t->getNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 18: { bool _r = _t->reload();
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (NotesModel::*)()>(_a, &NotesModel::storagePathChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (NotesModel::*)()>(_a, &NotesModel::filterModeChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (NotesModel::*)()>(_a, &NotesModel::searchQueryChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (NotesModel::*)()>(_a, &NotesModel::selectedNoteIdChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (NotesModel::*)()>(_a, &NotesModel::countsChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (NotesModel::*)()>(_a, &NotesModel::lastErrorChanged, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (NotesModel::*)()>(_a, &NotesModel::lastSavedAtChanged, 6))
            return;
        if (QtMocHelpers::indexOfMethod<void (NotesModel::*)()>(_a, &NotesModel::notesModified, 7))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<QString*>(_v) = _t->storagePath(); break;
        case 1: *reinterpret_cast<QString*>(_v) = _t->filterMode(); break;
        case 2: *reinterpret_cast<QString*>(_v) = _t->searchQuery(); break;
        case 3: *reinterpret_cast<QString*>(_v) = _t->selectedNoteId(); break;
        case 4: *reinterpret_cast<int*>(_v) = _t->totalCount(); break;
        case 5: *reinterpret_cast<int*>(_v) = _t->pinnedCount(); break;
        case 6: *reinterpret_cast<int*>(_v) = _t->filteredCount(); break;
        case 7: *reinterpret_cast<QString*>(_v) = _t->lastError(); break;
        case 8: *reinterpret_cast<QString*>(_v) = _t->lastSavedAt(); break;
        default: break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: _t->setStoragePath(*reinterpret_cast<QString*>(_v)); break;
        case 1: _t->setFilterMode(*reinterpret_cast<QString*>(_v)); break;
        case 2: _t->setSearchQuery(*reinterpret_cast<QString*>(_v)); break;
        case 3: _t->setSelectedNoteId(*reinterpret_cast<QString*>(_v)); break;
        default: break;
        }
    }
}

const QMetaObject *zethropol::notes::NotesModel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *zethropol::notes::NotesModel::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol5notes10NotesModelE_t>.strings))
        return static_cast<void*>(this);
    return QAbstractListModel::qt_metacast(_clname);
}

int zethropol::notes::NotesModel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QAbstractListModel::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 19)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 19;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 19)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 19;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 9;
    }
    return _id;
}

// SIGNAL 0
void zethropol::notes::NotesModel::storagePathChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void zethropol::notes::NotesModel::filterModeChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void zethropol::notes::NotesModel::searchQueryChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void zethropol::notes::NotesModel::selectedNoteIdChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void zethropol::notes::NotesModel::countsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void zethropol::notes::NotesModel::lastErrorChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 5, nullptr);
}

// SIGNAL 6
void zethropol::notes::NotesModel::lastSavedAtChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 6, nullptr);
}

// SIGNAL 7
void zethropol::notes::NotesModel::notesModified()
{
    QMetaObject::activate(this, &staticMetaObject, 7, nullptr);
}
QT_WARNING_POP
