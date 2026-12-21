/****************************************************************************
** Meta object code from reading C++ file 'SerendipityModel.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../plugin/src/SerendipityModel.h"
#include <QtNetwork/QSslError>
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'SerendipityModel.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9zethropol11serendipity16SerendipityModelE_t {};
} // unnamed namespace

template <> constexpr inline auto zethropol::serendipity::SerendipityModel::qt_create_metaobjectdata<qt_meta_tag_ZN9zethropol11serendipity16SerendipityModelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "zethropol::serendipity::SerendipityModel",
        "QML.Element",
        "auto",
        "currentLocationChanged",
        "",
        "imageChanged",
        "loadingChanged",
        "stateChanged",
        "catalogChanged",
        "errorChanged",
        "computeCycleKey",
        "utcDateTime",
        "categoryLabelTr",
        "categoryId",
        "isAllowedHttpsUrl",
        "QUrl",
        "url",
        "buildGibsImageUrl",
        "latitude",
        "longitude",
        "zoomLevel",
        "resolvePrimaryImageUrl",
        "QVariantMap",
        "loc",
        "buildMapUrl",
        "formatTwoSentences",
        "rawText",
        "fallback1",
        "fallback2",
        "discoverNext",
        "refreshDailyCycle",
        "reloadCatalog",
        "clearImageCache",
        "currentLocation",
        "currentSummary",
        "currentImageUrl",
        "imageAvailable",
        "loading",
        "offlineFallback",
        "imageStatusText",
        "activeCycleKey",
        "catalogSize",
        "shownCount",
        "cycleCount",
        "lastError",
        "stateCorrupted"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'currentLocationChanged'
        QtMocHelpers::SignalData<void()>(3, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'imageChanged'
        QtMocHelpers::SignalData<void()>(5, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'loadingChanged'
        QtMocHelpers::SignalData<void()>(6, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'stateChanged'
        QtMocHelpers::SignalData<void()>(7, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'catalogChanged'
        QtMocHelpers::SignalData<void()>(8, 4, QMC::AccessPublic, QMetaType::Void),
        // Signal 'errorChanged'
        QtMocHelpers::SignalData<void()>(9, 4, QMC::AccessPublic, QMetaType::Void),
        // Method 'computeCycleKey'
        QtMocHelpers::MethodData<QString(const QDateTime &)>(10, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QDateTime, 11 },
        }}),
        // Method 'categoryLabelTr'
        QtMocHelpers::MethodData<QString(const QString &)>(12, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 13 },
        }}),
        // Method 'isAllowedHttpsUrl'
        QtMocHelpers::MethodData<bool(const QUrl &)>(14, 4, QMC::AccessPublic, QMetaType::Bool, {{
            { 0x80000000 | 15, 16 },
        }}),
        // Method 'buildGibsImageUrl'
        QtMocHelpers::MethodData<QUrl(double, double, int)>(17, 4, QMC::AccessPublic, 0x80000000 | 15, {{
            { QMetaType::Double, 18 }, { QMetaType::Double, 19 }, { QMetaType::Int, 20 },
        }}),
        // Method 'resolvePrimaryImageUrl'
        QtMocHelpers::MethodData<QUrl(const QVariantMap &)>(21, 4, QMC::AccessPublic, 0x80000000 | 15, {{
            { 0x80000000 | 22, 23 },
        }}),
        // Method 'buildMapUrl'
        QtMocHelpers::MethodData<QString(double, double, int)>(24, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::Double, 18 }, { QMetaType::Double, 19 }, { QMetaType::Int, 20 },
        }}),
        // Method 'formatTwoSentences'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &)>(25, 4, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 26 }, { QMetaType::QString, 27 }, { QMetaType::QString, 28 },
        }}),
        // Method 'discoverNext'
        QtMocHelpers::MethodData<void()>(29, 4, QMC::AccessPublic, QMetaType::Void),
        // Method 'refreshDailyCycle'
        QtMocHelpers::MethodData<void()>(30, 4, QMC::AccessPublic, QMetaType::Void),
        // Method 'reloadCatalog'
        QtMocHelpers::MethodData<bool()>(31, 4, QMC::AccessPublic, QMetaType::Bool),
        // Method 'clearImageCache'
        QtMocHelpers::MethodData<void()>(32, 4, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'currentLocation'
        QtMocHelpers::PropertyData<QVariantMap>(33, 0x80000000 | 22, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'currentSummary'
        QtMocHelpers::PropertyData<QString>(34, QMetaType::QString, QMC::DefaultPropertyFlags, 0),
        // property 'currentImageUrl'
        QtMocHelpers::PropertyData<QString>(35, QMetaType::QString, QMC::DefaultPropertyFlags, 1),
        // property 'imageAvailable'
        QtMocHelpers::PropertyData<bool>(36, QMetaType::Bool, QMC::DefaultPropertyFlags, 1),
        // property 'loading'
        QtMocHelpers::PropertyData<bool>(37, QMetaType::Bool, QMC::DefaultPropertyFlags, 2),
        // property 'offlineFallback'
        QtMocHelpers::PropertyData<bool>(38, QMetaType::Bool, QMC::DefaultPropertyFlags, 1),
        // property 'imageStatusText'
        QtMocHelpers::PropertyData<QString>(39, QMetaType::QString, QMC::DefaultPropertyFlags, 1),
        // property 'activeCycleKey'
        QtMocHelpers::PropertyData<QString>(40, QMetaType::QString, QMC::DefaultPropertyFlags, 3),
        // property 'catalogSize'
        QtMocHelpers::PropertyData<int>(41, QMetaType::Int, QMC::DefaultPropertyFlags, 4),
        // property 'shownCount'
        QtMocHelpers::PropertyData<int>(42, QMetaType::Int, QMC::DefaultPropertyFlags, 3),
        // property 'cycleCount'
        QtMocHelpers::PropertyData<int>(43, QMetaType::Int, QMC::DefaultPropertyFlags, 3),
        // property 'lastError'
        QtMocHelpers::PropertyData<QString>(44, QMetaType::QString, QMC::DefaultPropertyFlags, 5),
        // property 'stateCorrupted'
        QtMocHelpers::PropertyData<bool>(45, QMetaType::Bool, QMC::DefaultPropertyFlags, 5),
    };
    QtMocHelpers::UintData qt_enums {
    };
    QtMocHelpers::UintData qt_constructors {};
    QtMocHelpers::ClassInfos qt_classinfo({
            {    1,    2 },
    });
    return QtMocHelpers::metaObjectData<SerendipityModel, void>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums, qt_constructors, qt_classinfo);
}
Q_CONSTINIT const QMetaObject zethropol::serendipity::SerendipityModel::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11serendipity16SerendipityModelE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11serendipity16SerendipityModelE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9zethropol11serendipity16SerendipityModelE_t>.metaTypes,
    nullptr
} };

void zethropol::serendipity::SerendipityModel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<SerendipityModel *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->currentLocationChanged(); break;
        case 1: _t->imageChanged(); break;
        case 2: _t->loadingChanged(); break;
        case 3: _t->stateChanged(); break;
        case 4: _t->catalogChanged(); break;
        case 5: _t->errorChanged(); break;
        case 6: { QString _r = _t->computeCycleKey((*reinterpret_cast<std::add_pointer_t<QDateTime>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 7: { QString _r = _t->categoryLabelTr((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 8: { bool _r = _t->isAllowedHttpsUrl((*reinterpret_cast<std::add_pointer_t<QUrl>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 9: { QUrl _r = _t->buildGibsImageUrl((*reinterpret_cast<std::add_pointer_t<double>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QUrl*>(_a[0]) = std::move(_r); }  break;
        case 10: { QUrl _r = _t->resolvePrimaryImageUrl((*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QUrl*>(_a[0]) = std::move(_r); }  break;
        case 11: { QString _r = _t->buildMapUrl((*reinterpret_cast<std::add_pointer_t<double>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 12: { QString _r = _t->formatTwoSentences((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 13: _t->discoverNext(); break;
        case 14: _t->refreshDailyCycle(); break;
        case 15: { bool _r = _t->reloadCatalog();
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 16: _t->clearImageCache(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (SerendipityModel::*)()>(_a, &SerendipityModel::currentLocationChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (SerendipityModel::*)()>(_a, &SerendipityModel::imageChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (SerendipityModel::*)()>(_a, &SerendipityModel::loadingChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (SerendipityModel::*)()>(_a, &SerendipityModel::stateChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (SerendipityModel::*)()>(_a, &SerendipityModel::catalogChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (SerendipityModel::*)()>(_a, &SerendipityModel::errorChanged, 5))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<QVariantMap*>(_v) = _t->currentLocation(); break;
        case 1: *reinterpret_cast<QString*>(_v) = _t->currentSummary(); break;
        case 2: *reinterpret_cast<QString*>(_v) = _t->currentImageUrl(); break;
        case 3: *reinterpret_cast<bool*>(_v) = _t->imageAvailable(); break;
        case 4: *reinterpret_cast<bool*>(_v) = _t->loading(); break;
        case 5: *reinterpret_cast<bool*>(_v) = _t->offlineFallback(); break;
        case 6: *reinterpret_cast<QString*>(_v) = _t->imageStatusText(); break;
        case 7: *reinterpret_cast<QString*>(_v) = _t->activeCycleKey(); break;
        case 8: *reinterpret_cast<int*>(_v) = _t->catalogSize(); break;
        case 9: *reinterpret_cast<int*>(_v) = _t->shownCount(); break;
        case 10: *reinterpret_cast<int*>(_v) = _t->cycleCount(); break;
        case 11: *reinterpret_cast<QString*>(_v) = _t->lastError(); break;
        case 12: *reinterpret_cast<bool*>(_v) = _t->stateCorrupted(); break;
        default: break;
        }
    }
}

const QMetaObject *zethropol::serendipity::SerendipityModel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *zethropol::serendipity::SerendipityModel::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9zethropol11serendipity16SerendipityModelE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int zethropol::serendipity::SerendipityModel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 17)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 17;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 17)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 17;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 13;
    }
    return _id;
}

// SIGNAL 0
void zethropol::serendipity::SerendipityModel::currentLocationChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void zethropol::serendipity::SerendipityModel::imageChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void zethropol::serendipity::SerendipityModel::loadingChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void zethropol::serendipity::SerendipityModel::stateChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void zethropol::serendipity::SerendipityModel::catalogChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void zethropol::serendipity::SerendipityModel::errorChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 5, nullptr);
}
QT_WARNING_POP
