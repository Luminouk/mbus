if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  cmake_minimum_required(VERSION 3.18)
  project(mbus LANGUAGES CXX)
endif()
# ── C++ standard ──────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ── Dependencies ──────────────────────────────────────────────────────────────
find_package(CycloneDDS REQUIRED)
find_package(CycloneDDS-CXX REQUIRED)

# ── Generated topic / QoS-profile registry ───────────────────────────────────
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/gen_topics.cmake)
# ── Mbus C++ version ──────────────────────────────────────────────────────────────
set(MBUS_CXX_VERSION_MAJOR 2)
set(MBUS_CXX_VERSION_MINOR 0)
set(MBUS_CXX_VERSION_PATCH 1)
set(MBUS_CXX_VERSION ${MBUS_CXX_VERSION_MAJOR}.${MBUS_CXX_VERSION_MINOR}.${MBUS_CXX_VERSION_PATCH})
set(MBUS_CXX_SOVERSION ${MBUS_CXX_VERSION_MAJOR})

if(NOT DEFINED MBUS_PACKAGE_VERSION)
  set(MBUS_PACKAGE_VERSION_MAJOR 2)
  set(MBUS_PACKAGE_VERSION_MINOR 0)
  set(MBUS_PACKAGE_VERSION_PATCH 0)
  set(MBUS_PACKAGE_VERSION ${MBUS_PACKAGE_VERSION_MAJOR}.${MBUS_PACKAGE_VERSION_MINOR}.${MBUS_PACKAGE_VERSION_PATCH})
endif()

# ── Mbus C++ wrapper ─────────────────────────────────────────────────────────── 
add_library(mbus_cxx SHARED
  wrapper/mbus_wrapper.cpp
)
target_include_directories(mbus_cxx
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(mbus_cxx
  PUBLIC CycloneDDS-CXX::ddscxx
)
set_target_properties(mbus_cxx PROPERTIES
  VERSION ${MBUS_CXX_VERSION}
  SOVERSION ${MBUS_CXX_SOVERSION}
  EXPORT_NAME mbus_cxx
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
idlcxx_generate(TARGET mbus_cxx_idl_files FILES ${idl_files} OUTPUT_DIR ${MBUS_IDL_OUTPUT_DIR})

add_library(mbus_idl_cxx SHARED)
target_link_libraries(mbus_idl_cxx
  PRIVATE mbus_cxx_idl_files
  PUBLIC CycloneDDS-CXX::ddscxx
)
set_target_properties(mbus_idl_cxx PROPERTIES
  VERSION ${MBUS_IDL_VERSION}
  SOVERSION ${MBUS_IDL_SOVERSION}
  EXPORT_NAME mbus_idl_cxx
)

# ── Installation ───────────────────────────────────────────────────────
install(TARGETS mbus_cxx mbus_idl_cxx
  EXPORT mbusTargets
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
  RUNTIME DESTINATION bin
  INCLUDES DESTINATION include
)
install(FILES
  wrapper/mbus_wrapper.hpp
  ${CMAKE_CURRENT_SOURCE_DIR}/mbus_topics.hpp
  DESTINATION include
)
install(DIRECTORY ${MBUS_IDL_OUTPUT_DIR}/
  DESTINATION include
  FILES_MATCHING PATTERN "idl_*.hpp"
)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(MBUS_STANDALONE_EXTRA_DEPENDENCIES "find_dependency(CycloneDDS-CXX REQUIRED)")
  set(MBUS_STANDALONE_HAS_C FALSE)
  set(MBUS_STANDALONE_HAS_CXX TRUE)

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