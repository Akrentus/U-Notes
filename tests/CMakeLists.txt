set(UNOTES_SRC_DIR ${CMAKE_SOURCE_DIR}/src)

add_executable(tst_localdatabase
    tst_localdatabase.cpp
    ${UNOTES_SRC_DIR}/LocalDatabase.cpp
    ${UNOTES_SRC_DIR}/LocalDatabase.h
    ${UNOTES_SRC_DIR}/NoteTypes.h
)
target_include_directories(tst_localdatabase PRIVATE ${UNOTES_SRC_DIR})
target_link_libraries(tst_localdatabase PRIVATE Qt6::Core Qt6::Sql Qt6::Test)
add_test(NAME tst_localdatabase COMMAND tst_localdatabase)

add_executable(tst_authparser
    tst_authparser.cpp
    ${UNOTES_SRC_DIR}/AuthManager.cpp
    ${UNOTES_SRC_DIR}/AuthManager.h
)
target_include_directories(tst_authparser PRIVATE ${UNOTES_SRC_DIR})
target_compile_definitions(tst_authparser PRIVATE
    UNOTES_DEFAULT_CLIENT_ID=""
    UNOTES_DEFAULT_CLIENT_SECRET=""
)
target_link_libraries(tst_authparser PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Test
    KF6::ConfigCore
    KF6::I18n
    KF6::Wallet
)
add_test(NAME tst_authparser COMMAND tst_authparser)

add_executable(tst_syncengine
    tst_syncengine.cpp
    ${UNOTES_SRC_DIR}/SyncEngine.cpp
    ${UNOTES_SRC_DIR}/SyncEngine.h
    ${UNOTES_SRC_DIR}/LocalDatabase.cpp
    ${UNOTES_SRC_DIR}/LocalDatabase.h
    ${UNOTES_SRC_DIR}/AuthManager.cpp
    ${UNOTES_SRC_DIR}/AuthManager.h
    ${UNOTES_SRC_DIR}/DriveClient.cpp
    ${UNOTES_SRC_DIR}/DriveClient.h
    ${UNOTES_SRC_DIR}/NoteTypes.h
)
target_include_directories(tst_syncengine PRIVATE ${UNOTES_SRC_DIR})
target_compile_definitions(tst_syncengine PRIVATE
    UNOTES_DEFAULT_CLIENT_ID=""
    UNOTES_DEFAULT_CLIENT_SECRET=""
)
target_link_libraries(tst_syncengine PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Sql
    Qt6::Test
    KF6::ConfigCore
    KF6::I18n
    KF6::Wallet
)
add_test(NAME tst_syncengine COMMAND tst_syncengine)
