cmake_minimum_required(VERSION 3.16)
project(CoolWallet VERSION 1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets Network)
add_executable(CoolWallet
    src/main.cpp
    src/mainwindow.cpp
    src/miningdialog.cpp
    src/miningdialog.h
    src/mainwindow.h
    src/mainwindow.ui
    third_party/qrcodegen/qrcodegen.cpp
    resources.qrc
)
target_include_directories(CoolWallet PRIVATE include third_party/qrcodegen ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(CoolWallet Qt5::Widgets Qt5::Network)

if(WIN32)
    enable_language(RC)
    configure_file(windows-icon.rc.in coolwallet-icon.rc @ONLY)
    target_sources(CoolWallet PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/coolwallet-icon.rc")
endif()

if(APPLE)
    set_target_properties(CoolWallet PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_ICON_FILE "CoolCoin.icns")
    set_source_files_properties(icons/CoolCoin.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources)
    target_sources(CoolWallet PRIVATE icons/CoolCoin.icns)
endif()
