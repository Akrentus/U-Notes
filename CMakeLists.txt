cmake_minimum_required(VERSION 3.24)
project(u-notes VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM 6.0.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMQmlModule)
include(CTest)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Network
    Quick
    Sql
    Test
)

find_package(KF6 REQUIRED COMPONENTS
    Config
    CoreAddons
    I18n
    Package
    Wallet
)

find_package(Plasma REQUIRED)

set(UNOTES_DEFAULT_CLIENT_ID "" CACHE STRING "Optional default Google OAuth Client ID")
set(UNOTES_DEFAULT_CLIENT_SECRET "" CACHE STRING "Optional default Google OAuth Client Secret")

add_subdirectory(src)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

plasma_install_package(package org.kde.plasma.unotes)
