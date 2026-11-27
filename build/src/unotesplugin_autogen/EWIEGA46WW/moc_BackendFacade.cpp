/****************************************************************************
** Meta object code from reading C++ file 'BackendFacade.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.0)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../src/BackendFacade.h"
#include <QtNetwork/QSslError>
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'BackendFacade.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.12.0. It"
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
struct qt_meta_tag_ZN6UNotes13BackendFacadeE_t {};
} // unnamed namespace

template <> constexpr inline auto UNotes::BackendFacade::qt_create_metaobjectdata<qt_meta_tag_ZN6UNotes13BackendFacadeE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "UNotes::BackendFacade",
        "QML.Element",
        "auto",
        "QML.Singleton",
        "true",
        "getNote",
        "QVariantMap",
        "",
        "noteId",
        "createNote",
        "title",
        "content",
        "color",
        "QVariantList",
        "imageFileUrls",
        "updateNote",
        "deleteNote",
        "stageImageFromUrl",
        "QUrl",
        "fileUrl",
        "attachImageToNote",
        "removeImageFromNote",
        "attachmentId",
        "syncNow",
        "logoutAndReset",
        "auth",
        "UNotes::AuthManager*",
        "sync",
        "UNotes::SyncEngine*",
        "notesModel",
        "UNotes::NotesModel*",
        "storagePath"
    };

    QtMocHelpers::UintData qt_methods {
        // Method 'getNote'
        QtMocHelpers::MethodData<QVariantMap(const QString &) const>(5, 7, QMC::AccessPublic, 0x80000000 | 6, {{
            { QMetaType::QString, 8 },
        }}),
        // Method 'createNote'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &, const QVariantList &)>(9, 7, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 10 }, { QMetaType::QString, 11 }, { QMetaType::QString, 12 }, { 0x80000000 | 13, 14 },
        }}),
        // Method 'updateNote'
        QtMocHelpers::MethodData<bool(const QString &, const QString &, const QString &, const QString &)>(15, 7, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 8 }, { QMetaType::QString, 10 }, { QMetaType::QString, 11 }, { QMetaType::QString, 12 },
        }}),
        // Method 'deleteNote'
        QtMocHelpers::MethodData<bool(const QString &)>(16, 7, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 8 },
        }}),
        // Method 'stageImageFromUrl'
        QtMocHelpers::MethodData<QVariantMap(const QUrl &)>(17, 7, QMC::AccessPublic, 0x80000000 | 6, {{
            { 0x80000000 | 18, 19 },
        }}),
        // Method 'attachImageToNote'
        QtMocHelpers::MethodData<QVariantMap(const QString &, const QUrl &)>(20, 7, QMC::AccessPublic, 0x80000000 | 6, {{
            { QMetaType::QString, 8 }, { 0x80000000 | 18, 19 },
        }}),
        // Method 'removeImageFromNote'
        QtMocHelpers::MethodData<bool(const QString &, const QString &)>(21, 7, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 8 }, { QMetaType::QString, 22 },
        }}),
        // Method 'syncNow'
        QtMocHelpers::MethodData<void()>(23, 7, QMC::AccessPublic, QMetaType::Void),
        // Method 'logoutAndReset'
        QtMocHelpers::MethodData<void()>(24, 7, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'auth'
        QtMocHelpers::PropertyData<UNotes::AuthManager*>(25, 0x80000000 | 26, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant),
        // property 'sync'
        QtMocHelpers::PropertyData<UNotes::SyncEngine*>(27, 0x80000000 | 28, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant),
        // property 'notesModel'
        QtMocHelpers::PropertyData<UNotes::NotesModel*>(29, 0x80000000 | 30, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant),
        // property 'storagePath'
        QtMocHelpers::PropertyData<QString>(31, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Constant),
    };
    QtMocHelpers::UintData qt_enums {
    };
    QtMocHelpers::UintData qt_constructors {};
    QtMocHelpers::ClassInfos qt_classinfo({
            {    1,    2 },
            {    3,    4 },
    });
    return QtMocHelpers::metaObjectData<BackendFacade, void>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums, qt_constructors, qt_classinfo);
}
Q_CONSTINIT const QMetaObject UNotes::BackendFacade::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes13BackendFacadeE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes13BackendFacadeE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN6UNotes13BackendFacadeE_t>.metaTypes,
    nullptr
} };

void UNotes::BackendFacade::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<BackendFacade *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: { QVariantMap _r = _t->getNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 1: { QString _r = _t->createNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QVariantList>>(_a[4])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 2: { bool _r = _t->updateNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 3: { bool _r = _t->deleteNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 4: { QVariantMap _r = _t->stageImageFromUrl((*reinterpret_cast<std::add_pointer_t<QUrl>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 5: { QVariantMap _r = _t->attachImageToNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QUrl>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 6: { bool _r = _t->removeImageFromNote((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 7: _t->syncNow(); break;
        case 8: _t->logoutAndReset(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::RegisterPropertyMetaType) {
        switch (_id) {
        default: *reinterpret_cast<int*>(_a[0]) = -1; break;
        case 0:
            *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< UNotes::AuthManager* >(); break;
        case 2:
            *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< UNotes::NotesModel* >(); break;
        case 1:
            *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< UNotes::SyncEngine* >(); break;
        }
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<UNotes::AuthManager**>(_v) = _t->auth(); break;
        case 1: *reinterpret_cast<UNotes::SyncEngine**>(_v) = _t->sync(); break;
        case 2: *reinterpret_cast<UNotes::NotesModel**>(_v) = _t->notesModel(); break;
        case 3: *reinterpret_cast<QString*>(_v) = _t->storagePath(); break;
        default: break;
        }
    }
}

const QMetaObject *UNotes::BackendFacade::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *UNotes::BackendFacade::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes13BackendFacadeE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int UNotes::BackendFacade::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 9)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 9;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 9)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 9;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 4;
    }
    return _id;
}
QT_WARNING_POP
