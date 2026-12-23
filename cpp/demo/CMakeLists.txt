cmake_minimum_required(VERSION 3.10)
project(mbus_cpp_wrapper_demo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)
find_package(mbus REQUIRED)

set(SRC_FILES
    main.cpp
    control_dds_prot.cpp
)

add_executable(mbus_cpp_demo ${SRC_FILES})

target_include_directories(mbus_cpp_demo
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(mbus_cpp_demo
    PRIVATE
    MBUS_CPP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/.."
)

target_link_libraries(mbus_cpp_demo
    PRIVATE
    Threads::Threads
    mbus::mbus_cxx 
    mbus::mbus_idl_cxx
)