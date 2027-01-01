#
# CMakeLists.txt - CMake configuration for the HydroCouple interface headers
#
# Author: Caleb Buahin (caleb.buahin@gmail.com)
#
# This file is part of HydroCouple.
#
# SPDX-License-Identifier: MIT
#
# You can redistribute it and/or modify it under the terms of the MIT
# License; see the License file in the repository root for details. It is
# distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
# without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
# PARTICULAR PURPOSE.
#
# Copyright: 2014-2026
#

cmake_minimum_required(VERSION 3.19)

project(
    HydroCouple
    VERSION 2.0.0
    LANGUAGES C CXX
    HOMEPAGE_URL "https://hydrocouple.org"
    DESCRIPTION  "HydroCouple Interface Definitions for C++"
)

# Pre-release designation. CMake's project(VERSION) only accepts numeric
# components, so the suffix is carried separately and composed into the
# full version used for hydrocoupleversion.h, packaging, and docs.
set(HYDROCOUPLE_VERSION_SUFFIX "-beta.2")
set(HYDROCOUPLE_FULL_VERSION "${PROJECT_VERSION}${HYDROCOUPLE_VERSION_SUFFIX}")

include(GNUInstallDirs)

# ---- Header-only interface library ----

add_library(${PROJECT_NAME} INTERFACE
    include/hydrocouple.h
    include/hydrocouplecomponentabi.h
    include/hydrocoupledistributed.h
    include/hydrocouplehelpers.h
    include/hydrocouplespatial.h
    include/hydrocouplespatialwkb.h
    include/hydrocouplespatiotemporal.h
    include/hydrocoupletemporal.h
)

add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})

target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_20)

target_include_directories(${PROJECT_NAME}
    INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_compile_definitions(${PROJECT_NAME} INTERFACE HYDROCOUPLE_LIBRARY)

# ---- Version header generation ----

string(TIMESTAMP BUILD_TIMESTAMP "%Y-%m-%d %H:%M:%S UTC")
set(BUILD_DATE "${BUILD_TIMESTAMP}")

execute_process(
    COMMAND git rev-parse HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE GIT_RESULT
)
if(NOT GIT_RESULT EQUAL 0)
    set(GIT_COMMIT_HASH "unknown")
endif()

execute_process(
    COMMAND git rev-parse --abbrev-ref HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_BRANCH_NAME
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE GIT_RESULT
)
if(NOT GIT_RESULT EQUAL 0)
    set(GIT_BRANCH_NAME "unknown")
endif()

string(
    UUID BUILD_ID 
    NAMESPACE "00000000-0000-0000-0000-000000000000" 
    NAME "https://www.hydrocouple.org" 
    TYPE MD5
)

set(BUILD_ID "${BUILD_ID}")
set(BUILD_BRANCH "${GIT_BRANCH_NAME}")
set(BUILD_COMMIT "${GIT_COMMIT_HASH}")

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/hydrocoupleversion.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/include/hydrocoupleversion.h
)

# ---- Testing ----
option(HYDROCOUPLE_BUILD_TESTS "Build HydroCouple tests" OFF)

if(HYDROCOUPLE_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)
    add_subdirectory(tests)
endif()

# ---- Install ----

install(
    TARGETS ${PROJECT_NAME}
    EXPORT ${PROJECT_NAME}Targets
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    EXPORT ${PROJECT_NAME}Targets
    FILE ${PROJECT_NAME}Targets.cmake
    NAMESPACE ${PROJECT_NAME}::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)

include(CMakePackageConfigHelpers)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/${PROJECT_NAME}Config.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
    # Headers only: a package configured on x64 serves wasm32 and armv7 too.
    ARCH_INDEPENDENT
)

install(
    FILES
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)

install(
    FILES
    include/hydrocouple.h
    include/hydrocouplecomponentabi.h
    include/hydrocoupledistributed.h
    include/hydrocouplehelpers.h
    include/hydrocouplespatial.h
    include/hydrocouplespatialwkb.h
    include/hydrocouplespatiotemporal.h
    include/hydrocoupletemporal.h
    ${CMAKE_CURRENT_BINARY_DIR}/include/hydrocoupleversion.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    FILES License
    DESTINATION ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}
)

# ---- CPack ----

set(OS_NAME "${CMAKE_SYSTEM_NAME}")
set(OS_VERSION "${CMAKE_SYSTEM_VERSION}")
set(ARCHITECTURE "${CMAKE_SYSTEM_PROCESSOR}")

string(TOLOWER ${OS_NAME} OS_NAME)
string(REPLACE " " "_" OS_NAME ${OS_NAME})
string(TOLOWER ${ARCHITECTURE} ARCHITECTURE)

if(WIN32)
    set(CPACK_GENERATOR "ZIP;NuGet")
else()
    set(CPACK_GENERATOR "TGZ;NuGet")
endif()

set(CPACK_PACKAGE_NAME ${PROJECT_NAME})
set(CPACK_PACKAGE_VERSION ${HYDROCOUPLE_FULL_VERSION})
set(CPACK_PACKAGE_VENDOR "hydrocouple.org")
set(CPACK_PACKAGE_CONTACT "Caleb Buahin <caleb.buahin@gmail.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")

# The package name is the NuGet package id.
set(CPACK_NUGET_PACKAGE_NAME "${PROJECT_NAME}.${ARCHITECTURE}.${OS_NAME}")
set(CPACK_NUGET_PACKAGE_DESCRIPTION "${PROJECT_DESCRIPTION}")
set(CPACK_NUGET_PACKAGE_AUTHORS "Caleb Buahin")
set(CPACK_NUGET_PACKAGE_LICENSE_EXPRESSION "MIT")
set(CPACK_NUGET_PACKAGE_HOMEPAGE_URL "${PROJECT_HOMEPAGE_URL}")
set(CPACK_NUGET_PACKAGE_REPOSITORY_URL "https://github.com/HydroCouple/HydroCouple.git")
set(CPACK_NUGET_PACKAGE_REPOSITORY_TYPE "git")
set(CPACK_NUGET_PACKAGE_ICONURL "https://raw.githubusercontent.com/HydroCouple/hydrocouple.github.io/master/img/hydrocouple_logo.png")

include(CPack)
