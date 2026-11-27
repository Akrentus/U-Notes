add_library(unotesplugin SHARED)

ecm_add_qml_module(unotesplugin
    URI "org.kde.unotes.private"
    VERSION 1.0
    GENERATE_PLUGIN_SOURCE
)

target_sources(unotesplugin PRIVATE
    NoteTypes.h
    LocalDatabase.h
    LocalDatabase.cpp
    AuthManager.h
    AuthManager.cpp
    DriveClient.h
    DriveClient.cpp
    SyncEngine.h
    SyncEngine.cpp
    NotesModel.h
    NotesModel.cpp
    BackendFacade.h
    BackendFacade.cpp
)

target_compile_definitions(unotesplugin PRIVATE
    UNOTES_DEFAULT_CLIENT_ID="${UNOTES_DEFAULT_CLIENT_ID}"
    UNOTES_DEFAULT_CLIENT_SECRET="${UNOTES_DEFAULT_CLIENT_SECRET}"
)

target_link_libraries(unotesplugin PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Quick
    Qt6::Sql
    KF6::ConfigCore
    KF6::CoreAddons
    KF6::I18n
    KF6::Wallet
)

ecm_finalize_qml_module(unotesplugin DESTINATION ${KDE_INSTALL_QMLDIR})
install(TARGETS unotesplugin ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
