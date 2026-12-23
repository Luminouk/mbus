
cmake_minimum_required(VERSION 3.10)
project(demo_dds)

find_package(mbus REQUIRED)

include_directories(
    ${CycloneDDS_INCLUDE_DIRS}
)

add_executable(main
    main.c
    control_dds_prot.c
)


target_link_libraries(main
    ${CycloneDDS_LIBRARIES}
    mbus::mbus_c
    mbus::mbus_idl
    pthread
)

set_target_properties(main PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
