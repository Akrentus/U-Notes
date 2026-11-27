/****************************************************************************
** Generated QML type registration code
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <QtQml/qqml.h>
#include <QtQml/qqmlmoduleregistration.h>

#if __has_include(<BackendFacade.h>)
#  include <BackendFacade.h>
#endif


#if !defined(QT_STATIC)
#define Q_QMLTYPE_EXPORT Q_DECL_EXPORT
#else
#define Q_QMLTYPE_EXPORT
#endif
Q_QMLTYPE_EXPORT void qml_register_types_org_kde_unotes_private()
{
    QT_WARNING_PUSH QT_WARNING_DISABLE_DEPRECATED
    qmlRegisterTypesAndRevisions<UNotes::BackendFacade>("org.kde.unotes.private", 1);
    QT_WARNING_POP
    qmlRegisterModule("org.kde.unotes.private", 1, 0);
}

static const QQmlModuleRegistration orgkdeunotesprivateRegistration("org.kde.unotes.private", qml_register_types_org_kde_unotes_private);
