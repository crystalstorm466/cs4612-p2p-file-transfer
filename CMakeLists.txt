cmake_minimum_required(VERSION 3.16)
project(p2p_file_transfer CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(BOTAN REQUIRED botan-3)

find_package(Threads REQUIRED)

# Shared client/core code used by both the CLI and the Qt GUI.
add_library(p2p_core
    src/peer.cpp
    src/crypto_utils.cpp
)
target_include_directories(p2p_core PUBLIC src ${BOTAN_INCLUDE_DIRS})
target_link_directories(p2p_core PUBLIC ${BOTAN_LIBRARY_DIRS})
target_link_libraries(p2p_core PUBLIC ${BOTAN_LIBRARIES} Threads::Threads)

# Command-line tracker + peer REPL, unchanged in behavior.
add_executable(p2p_transfer
    src/main.cpp
    src/tracker.cpp
)
target_link_libraries(p2p_transfer PRIVATE p2p_core readline)

# Optional Qt 6 Widgets GUI client.
find_package(Qt6 COMPONENTS Widgets QUIET)
if(Qt6_FOUND)
    set(CMAKE_AUTOMOC ON)
    add_executable(p2p_gui
        src/qt/main_gui.cpp
        src/qt/MainWindow.cpp
        src/qt/PeerWorker.cpp
    )
    target_link_libraries(p2p_gui PRIVATE p2p_core Qt6::Widgets)
else()
    message(STATUS "Qt6 Widgets not found; skipping p2p_gui target")
endif()
