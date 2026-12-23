cmake_minimum_required(VERSION 3.18)
project(idl_robot_control_demo LANGUAGES C CXX)

set(MBUS_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(CycloneDDS REQUIRED)
find_package(CycloneDDS-CXX REQUIRED)
find_package(Threads REQUIRED)

add_executable(idl_robot_control_c
  main.c
  ${MBUS_ROOT}/c/wrapper/mbus_wrapper.c
  ${MBUS_ROOT}/c/idl/idl_common.c
  ${MBUS_ROOT}/c/idl/idl_robot_control.c
)
target_include_directories(idl_robot_control_c
  PRIVATE
    ${MBUS_ROOT}/c
)
target_link_libraries(idl_robot_control_c
  PRIVATE
    CycloneDDS::ddsc
    Threads::Threads
)

add_executable(idl_robot_control_cxx
  main.cpp
  ${MBUS_ROOT}/cpp/wrapper/mbus_wrapper.cpp
  ${MBUS_ROOT}/cpp/idl/idl_common.cpp
  ${MBUS_ROOT}/cpp/idl/idl_robot_control.cpp
)
target_include_directories(idl_robot_control_cxx
  PRIVATE
    ${MBUS_ROOT}/cpp
)
target_link_libraries(idl_robot_control_cxx
  PRIVATE
    CycloneDDS-CXX::ddscxx
    Threads::Threads
)