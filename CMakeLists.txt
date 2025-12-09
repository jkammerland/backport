cmake_minimum_required(VERSION 3.25)
project(
  backport
  VERSION 1.0.7
  LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(backport_USE_SYSTEM_EXPECTED "Prefer a preinstalled tl-expected (recommended for package managers)" ON)
option(backport_ALLOW_EXPECTED_DOWNLOAD "Permit downloading tl-expected with CPM if not found" OFF)

if(backport_USE_SYSTEM_EXPECTED)
  find_package(tl-expected CONFIG QUIET)
  if(NOT tl-expected_FOUND)
    if(backport_ALLOW_EXPECTED_DOWNLOAD)
      message(STATUS "tl-expected not found; fetching via CPM because backport_ALLOW_EXPECTED_DOWNLOAD=ON")
      include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/get_cpm.cmake)
      set(CPM_SOURCE_CACHE ${CMAKE_BINARY_DIR}/cpm_cache CACHE PATH "CPM source cache")
      cpmaddpackage(
        NAME expected
        GITHUB_REPOSITORY TartanLlama/expected
        VERSION 1.1.0
        GIT_TAG v1.1.0
        OPTIONS
          "EXPECTED_BUILD_TESTS OFF"
          "EXPECTED_BUILD_PACKAGE OFF")
    else()
      message(FATAL_ERROR "tl-expected not found. Install tl-expected (e.g., via vcpkg/conan) or set backport_USE_SYSTEM_EXPECTED=OFF and backport_ALLOW_EXPECTED_DOWNLOAD=ON to fetch with CPM.")
    endif()
  endif()
else()
  include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/get_cpm.cmake)
  set(CPM_SOURCE_CACHE ${CMAKE_BINARY_DIR}/cpm_cache CACHE PATH "CPM source cache")
  cpmaddpackage(
    NAME expected
    GITHUB_REPOSITORY TartanLlama/expected
    VERSION 1.1.0
    GIT_TAG v1.1.0
    OPTIONS
      "EXPECTED_BUILD_TESTS OFF"
      "EXPECTED_BUILD_PACKAGE OFF")
endif()

add_library(${PROJECT_NAME} INTERFACE)
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})

target_sources(
  ${PROJECT_NAME}
  INTERFACE FILE_SET
            HEADERS
            BASE_DIRS
            "include"
            FILES
            "include/backport/expected.hpp"
            "include/backport/move_only_function.hpp")

target_include_directories(
  ${PROJECT_NAME}
  INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

target_link_libraries(${PROJECT_NAME} INTERFACE tl::expected)

option(backport_INSTALL "Install the library" ON)
if(backport_INSTALL)
  install(
    TARGETS ${PROJECT_NAME}
    EXPORT backportTargets
    FILE_SET HEADERS
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

  install(
    EXPORT backportTargets
    NAMESPACE backport::
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/backport/cmake)

  configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/backportConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/backportConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/backport/cmake)

  write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/backportConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

  install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/backportConfig.cmake
          ${CMAKE_CURRENT_BINARY_DIR}/backportConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/backport/cmake)
endif()

option(backport_BUILD_TESTS "Build tests (default)" OFF)
option(BACKPORT_FORCE_DISABLE_BUILD_TESTS "Absolutely disable building tests" OFF)
if(NOT BACKPORT_FORCE_DISABLE_BUILD_TESTS AND backport_BUILD_TESTS)
  include(CTest)
  enable_testing()
  add_subdirectory(tests)
endif()
