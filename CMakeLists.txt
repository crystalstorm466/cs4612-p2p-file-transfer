cmake_minimum_required(VERSION 3.21)
project(p2p_file_transfer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(P2P_ANDROID_UI_PREVIEW "Build GUI without peer networking" OFF)

if(NOT P2P_ANDROID_UI_PREVIEW)
    # Botan installed by the host distro is only for desktop builds. Android
    # must link the archive built with the Android NDK for this ABI.
    if(ANDROID)
        set(BOTAN_ANDROID_ROOT "" CACHE PATH
            "Prefix where Botan 3 was installed for the Android ABI")
        if(NOT BOTAN_ANDROID_ROOT)
            message(FATAL_ERROR
                "Set BOTAN_ANDROID_ROOT to the Android Botan 3 install prefix")
        endif()

        set(BOTAN3_INCLUDE_DIR "${BOTAN_ANDROID_ROOT}/include/botan-3")
        set(BOTAN3_LIBRARY "${BOTAN_ANDROID_ROOT}/lib/libbotan-3.a")
        if(NOT EXISTS "${BOTAN3_INCLUDE_DIR}/botan/build.h"
           OR NOT EXISTS "${BOTAN3_LIBRARY}")
            message(FATAL_ERROR
                "Botan 3 not found under BOTAN_ANDROID_ROOT=${BOTAN_ANDROID_ROOT}")
        endif()

        add_library(Botan3::Botan STATIC IMPORTED GLOBAL)
        set_target_properties(Botan3::Botan PROPERTIES
            IMPORTED_LOCATION "${BOTAN3_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${BOTAN3_INCLUDE_DIR}"
        )
        set(P2P_BOTAN_TARGET Botan3::Botan)
    else()
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(BOTAN REQUIRED IMPORTED_TARGET botan-3)
        set(P2P_BOTAN_TARGET PkgConfig::BOTAN)
    endif()

    find_package(Threads REQUIRED)

    add_library(p2p_core
        src/peer.cpp
        src/crypto_utils.cpp
    )
    target_include_directories(p2p_core PUBLIC src)
    target_link_libraries(p2p_core PUBLIC ${P2P_BOTAN_TARGET} Threads::Threads)
endif()

# 3. Platform-specific targets (Android vs Desktop)
if(ANDROID)
    find_package(Qt6 REQUIRED COMPONENTS Quick Qml QuickControls2 CorePrivate)

    if(P2P_ANDROID_UI_PREVIEW)
        set(P2P_ANDROID_WORKER src/qt/PeerWorkerPreview.cpp)
    else()
        set(P2P_ANDROID_WORKER src/qt/PeerWorker.cpp)
    endif()

    list(APPEND P2P_ANDROID_WORKER src/qt/AndroidDocumentSource.cpp)

    qt_add_executable(p2p_gui
        src/qt/main_qml.cpp
        src/qt/PeerWorker.h
        src/qt/PeerController.h
        src/qt/PeerController.cpp
        ${P2P_ANDROID_WORKER}
    )

    set_source_files_properties(src/qt/qml/Main.qml
        PROPERTIES QT_RESOURCE_ALIAS Main.qml
    )

    qt_add_qml_module(p2p_gui
        URI net.cardinalsystem.p2pfiletransfer
        VERSION 1.0
        RESOURCE_PREFIX /qt/qml
        QML_FILES
            src/qt/qml/Main.qml
    )

    target_include_directories(p2p_gui PRIVATE src)
    target_link_libraries(p2p_gui PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::CorePrivate)

    if(P2P_ANDROID_UI_PREVIEW)
        target_compile_definitions(p2p_gui PRIVATE P2P_ANDROID_UI_PREVIEW=1)
    else()
        target_link_libraries(p2p_gui PRIVATE p2p_core)
    endif()

    set_target_properties(p2p_gui PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_PACKAGE_NAME "net.cardinalsystem.p2pfiletransfer"
    )
else()
    # Desktop CLI target
    if(NOT P2P_ANDROID_UI_PREVIEW)
        add_executable(p2p_transfer
            src/main.cpp
            src/tracker.cpp
        )
        target_link_libraries(p2p_transfer PRIVATE p2p_core readline)
    endif()

    # Desktop Widgets GUI target (optional)
    find_package(Qt6 COMPONENTS Widgets QUIET)
    if(Qt6_FOUND)
        if(P2P_ANDROID_UI_PREVIEW)
            set(P2P_GUI_WORKER src/qt/PeerWorkerPreview.cpp)
        else()
            set(P2P_GUI_WORKER src/qt/PeerWorker.cpp)
        endif()

        qt_add_executable(p2p_gui
            src/qt/main_gui.cpp
            src/qt/MainWindow.cpp
            src/qt/MainWindow.h
            src/qt/PeerWorker.h
            ${P2P_GUI_WORKER}
        )

        target_include_directories(p2p_gui PRIVATE src)
        target_link_libraries(p2p_gui PRIVATE Qt6::Widgets)

        if(P2P_ANDROID_UI_PREVIEW)
            target_compile_definitions(p2p_gui PRIVATE P2P_ANDROID_UI_PREVIEW=1)
        else()
            target_link_libraries(p2p_gui PRIVATE p2p_core)
        endif()
    else()
        message(STATUS "Qt6 Widgets not found; skipping p2p_gui target")
    endif()
endif()
