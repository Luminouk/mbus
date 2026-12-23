if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  cmake_minimum_required(VERSION 3.18)
  project(mbus LANGUAGES C)
endif()

# ── C standard ──────────────────────────────────────────────────────────────
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ── Dependencies ──────────────────────────────────────────────────────────────
find_package(CycloneDDS REQUIRED)

# ── Generated topic / QoS-profile registry ───────────────────────────────────
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/gen_topics.cmake)

# ── Mbus C version ──────────────────────────────────────────────────────────────
set(MBUS_C_VERSION_MAJOR 2)
set(MBUS_C_VERSION_MINOR 0)
set(MBUS_C_VERSION_PATCH 2)
set(MBUS_C_VERSION ${MBUS_C_VERSION_MAJOR}.${MBUS_C_VERSION_MINOR}.${MBUS_C_VERSION_PATCH})
set(MBUS_C_SOVERSION ${MBUS_C_VERSION_MAJOR})

if(NOT DEFINED MBUS_PACKAGE_VERSION)
  set(MBUS_PACKAGE_VERSION_MAJOR 2)
  set(MBUS_PACKAGE_VERSION_MINOR 0)
  set(MBUS_PACKAGE_VERSION_PATCH 0)
  set(MBUS_PACKAGE_VERSION ${MBUS_PACKAGE_VERSION_MAJOR}.${MBUS_PACKAGE_VERSION_MINOR}.${MBUS_PACKAGE_VERSION_PATCH})
endif()

# ── Mbus C wrapper ─────────────────────────────────────────────────────────── 
add_library(mbus_c SHARED
  wrapper/mbus_wrapper.c
)
target_include_directories(mbus_c
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(mbus_c
  PUBLIC CycloneDDS::ddsc
)
set_target_properties(mbus_c PROPERTIES
  VERSION ${MBUS_C_VERSION}
  SOVERSION ${MBUS_C_SOVERSION}
)

# ── IDL version ──────────────────────────────────────────────────────────────
set(MBUS_IDL_VERSION_MAJOR 1)
set(MBUS_IDL_VERSION_MINOR 0)
set(MBUS_IDL_VERSION_PATCH 0)
set(MBUS_IDL_VERSION ${MBUS_IDL_VERSION_MAJOR}.${MBUS_IDL_VERSION_MINOR}.${MBUS_IDL_VERSION_PATCH})
set(MBUS_IDL_SOVERSION ${MBUS_IDL_VERSION_MAJOR})

# ── IDL code generation ───────────────────────────────────────────────────────
file(GLOB idl_files "${CMAKE_CURRENT_SOURCE_DIR}/../idl/*.idl")
set(MBUS_IDL_OUTPUT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/idl)
idlc_generate(TARGET mbus_c_idl_files FILES ${idl_files} OUTPUT_DIR ${MBUS_IDL_OUTPUT_DIR})

add_library(mbus_idl SHARED)
target_link_libraries(mbus_idl
  PRIVATE mbus_c_idl_files
  PUBLIC CycloneDDS::ddsc
)
set_target_properties(mbus_idl PROPERTIES
  VERSION ${MBUS_IDL_VERSION}
  SOVERSION ${MBUS_IDL_SOVERSION}
)

# ── Installation ───────────────────────────────────────────────────────
install(TARGETS mbus_c mbus_idl
  EXPORT mbusTargets
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
  RUNTIME DESTINATION bin
  INCLUDES DESTINATION include
)
install(FILES
  wrapper/mbus_wrapper.h
  ${CMAKE_CURRENT_SOURCE_DIR}/mbus_topics.h
  DESTINATION include
)
install(DIRECTORY ${MBUS_IDL_OUTPUT_DIR}/
  DESTINATION include
  FILES_MATCHING PATTERN "idl_*.h"
)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(MBUS_STANDALONE_EXTRA_DEPENDENCIES "")
  set(MBUS_STANDALONE_HAS_C TRUE)
  set(MBUS_STANDALONE_HAS_CXX FALSE)

  install(EXPORT mbusTargets
    FILE mbusTargets.cmake
    NAMESPACE mbus::
    DESTINATION lib/cmake/mbus
  )

  include(CMakePackageConfigHelpers)

  configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/mbusStandaloneConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/mbusConfig.cmake
    INSTALL_DESTINATION lib/cmake/mbus
  )

  write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/mbusConfigVersion.cmake
    VERSION ${MBUS_PACKAGE_VERSION}
    COMPATIBILITY AnyNewerVersion
  )

  install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/mbusConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/mbusConfigVersion.cmake
    DESTINATION lib/cmake/mbus
  )
endif()