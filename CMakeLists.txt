cmake_minimum_required(VERSION 3.10)
project(p2p_file_transfer CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(BOTAN REQUIRED IMPORTED_TARGET botan-3)

include_directories(${BOTAN_INCLUDE_DIRS})
link_directories(${BOTAN_LIBRARY_DIRS})

find_package(Threads REQUIRED)

add_executable(p2p_transfer
    src/main.cpp
    src/tracker.cpp
    src/peer.cpp
    src/crypto_utils.cpp
)

target_link_libraries(p2p_transfer 
    ${BOTAN_LIBRARIES} 
    Threads::Threads 
)
