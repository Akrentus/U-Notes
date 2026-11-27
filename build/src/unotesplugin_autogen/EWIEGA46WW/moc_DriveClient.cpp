/****************************************************************************
** Meta object code from reading C++ file 'DriveClient.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.0)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../src/DriveClient.h"
#include <QtNetwork/QSslError>
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'DriveClient.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN6UNotes12IDriveClientE_t {};
} // unnamed namespace

template <> constexpr inline auto UNotes::IDriveClient::qt_create_metaobjectdata<qt_meta_tag_ZN6UNotes12IDriveClientE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "UNotes::IDriveClient"
    };

    QtMocHelpers::UintData qt_methods {
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<IDriveClient, qt_meta_tag_ZN6UNotes12IDriveClientE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject UNotes::IDriveClient::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes12IDriveClientE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes12IDriveClientE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN6UNotes12IDriveClientE_t>.metaTypes,
    nullptr
} };

void UNotes::IDriveClient::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<IDriveClient *>(_o);
    (void)_t;
    (void)_c;
    (void)_id;
    (void)_a;
}

const QMetaObject *UNotes::IDriveClient::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *UNotes::IDriveClient::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes12IDriveClientE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int UNotes::IDriveClient::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    return _id;
}
namespace {
struct qt_meta_tag_ZN6UNotes11DriveClientE_t {};
} // unnamed namespace

template <> constexpr inline auto UNotes::DriveClient::qt_create_metaobjectdata<qt_meta_tag_ZN6UNotes11DriveClientE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "UNotes::DriveClient"
    };

    QtMocHelpers::UintData qt_methods {
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<DriveClient, qt_meta_tag_ZN6UNotes11DriveClientE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject UNotes::DriveClient::staticMetaObject = { {
    QMetaObject::SuperData::link<IDriveClient::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes11DriveClientE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes11DriveClientE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN6UNotes11DriveClientE_t>.metaTypes,
    nullptr
} };

void UNotes::DriveClient::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<DriveClient *>(_o);
    (void)_t;
    (void)_c;
    (void)_id;
    (void)_a;
}

const QMetaObject *UNotes::DriveClient::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *UNotes::DriveClient::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6UNotes11DriveClientE_t>.strings))
        return static_cast<void*>(this);
    return IDriveClient::qt_metacast(_clname);
}

int UNotes::DriveClient::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = IDriveClient::qt_metacall(_c, _id, _a);
    return _id;
}
QT_WARNING_POP
