cmake_minimum_required(VERSION 3.18)
project(mbus LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Release version: caller (CI / build-deb.sh) should pass -DMBUS_PACKAGE_VERSION=MAJOR.MINOR.PATCH
set(MBUS_PACKAGE_VERSION "0.0.0" CACHE STRING "mbus release version (MAJOR.MINOR.PATCH)")
if(NOT MBUS_PACKAGE_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
  message(FATAL_ERROR "Unsupported MBUS_PACKAGE_VERSION='${MBUS_PACKAGE_VERSION}' (expected MAJOR.MINOR.PATCH)")
endif()

include(CMakePackageConfigHelpers)

add_subdirectory(c)
add_subdirectory(cpp)

install(EXPORT mbusTargets
  FILE mbusTargets.cmake
  NAMESPACE mbus::
  DESTINATION lib/cmake/mbus
)

configure_package_config_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mbusConfig.cmake.in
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

install(FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/config/mbus_config.xml"
  "${CMAKE_CURRENT_SOURCE_DIR}/config/mbus_qos.xml"
  DESTINATION /etc/mbus/config
)

# Python — install directly to system dist-packages
install(DIRECTORY python/mbus/
    DESTINATION /usr/lib/python3/dist-packages/mbus
    FILES_MATCHING PATTERN "*.py")

configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/uninstall.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/cmake/uninstall.cmake
  @ONLY
)

add_custom_target(uninstall
  COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake/uninstall.cmake
  COMMENT "Uninstall mbus package"
)

