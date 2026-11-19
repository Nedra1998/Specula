cmake_minimum_required(VERSION 3.22)

# ========== Project Setup ==========

project(Specula VERSION 0.1.0 DESCRIPTION "A C++20 Physically Based Renderer" LANGUAGES CXX)

# ========== Global Options ==========

option(BUILD_SHARED_LIBS "Build shared libraries instead of static ones" ON)

# General build system options
option(SPECULA_ENABLE_CCACHE "Enable sccache or ccache for faster builds" ON)

# Global compiler options
option(SPECULA_ENABLE_PROFILING "Enable Tracy profiling instrumentation" OFF)
option(SPECULA_ENABLE_COVERAGE "Enable code coverage instrumentation and the coverage target" OFF)
option(SPECULA_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# Global sanitizer options
option(SPECULA_ENABLE_ASAN "Enable AddressSanitizer" OFF)
option(SPECULA_ENABLE_LSAN "Enable LeakSanitizer" OFF)
option(SPECULA_ENABLE_MSAN "Enable MemorySanitizer" OFF)
option(SPECULA_ENABLE_TSAN "Enable ThreadSanitizer" OFF)
option(SPECULA_ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer" OFF)

# Controls for which targets to build
option(SPECULA_BUILD_TESTS "Build unit tests" ON)
option(SPECULA_BUILD_APP "Build the application" ON)
option(SPECULA_BUILD_DOCS "Build documentation" OFF)

# ========== Global Configuration =========

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(
    CMAKE_BUILD_TYPE
    "Release"
    CACHE STRING
    "Choose the type of build, options are: Debug Release RelWithDebInfo MinSizeRel."
    FORCE
  )
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_COLOR_DIAGNOSTICS ON)

string(TOLOWER ${PROJECT_NAME} PROJECT_NAME_LOWER)
string(TOUPPER ${PROJECT_NAME} PROJECT_NAME_UPPER)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Auto-detect the Git revision and use it as part of the project version
include(GetGitRevisionDescription)
git_describe(PROJECT_VERSION_COMMIT)

# Include Cmake Package Manager for dependency management
include(CPM)

# Setup CCache if enabled and available, unless a launcher was already provided
if(SPECULA_ENABLE_CCACHE AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
  find_package(sccache)
  if(sccache_FOUND)
    set(CMAKE_CXX_COMPILER_LAUNCHER_VERSION ${SCCACHE_VERSION})
    set(CMAKE_CXX_COMPILER_LAUNCHER ${SCCACHE_EXECUTABLE})
    set(CMAKE_C_COMPILER_LAUNCHER ${SCCACHE_EXECUTABLE})
  else()
    find_package(ccache)
    if(ccache_FOUND)
      set(CMAKE_CXX_COMPILER_LAUNCHER_VERSION ${CCACHE_VERSION})
      set(CMAKE_CXX_COMPILER_LAUNCHER ${CCACHE_EXECUTABLE})
      set(CMAKE_C_COMPILER_LAUNCHER ${CCACHE_EXECUTABLE})
    else()
      message(WARNING "Neither sccache nor ccache found. Build caching will be disabled.")
    endif()
  endif()
endif()

# ========== Interface Targets ==========

include(CompilerOptions)
include(Sanitizers)
include(Coverage)

# ========== Code Quality Targets ==========

include(Format)
include(Lint)

# ========== Build Targets ==========

add_subdirectory(tools)
add_subdirectory(src)

if(SPECULA_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(SPECULA_BUILD_APP)
  add_subdirectory(app)
endif()

if(SPECULA_BUILD_DOCS)
  add_subdirectory(docs)
endif()

# ========== Configuration Summary ==========

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
  # gersemi: off
  message(STATUS "====================[ ${PROJECT_NAME} v${PROJECT_VERSION} (${PROJECT_VERSION_COMMIT}) ]====================")
  message(STATUS "")
  message(STATUS "System:      ${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR}")
  message(STATUS "CMake:       ${CMAKE_VERSION}")
  message(STATUS "Generator:   ${CMAKE_GENERATOR}")
  if(CMAKE_CXX_COMPILER_LAUNCHER)
    message(STATUS "Launcher:    ${CMAKE_CXX_COMPILER_LAUNCHER} (${CMAKE_CXX_COMPILER_LAUNCHER_VERSION})")
  endif()
  message(STATUS "Compiler:    ${CMAKE_CXX_COMPILER} (${CMAKE_CXX_COMPILER_ID}) v${CMAKE_CXX_COMPILER_VERSION}")
  message(STATUS "")
  message(STATUS "CMAKE_BUILD_TYPE:           ${CMAKE_BUILD_TYPE}")
  message(STATUS "BUILD_SHARED_LIBS:          ${BUILD_SHARED_LIBS}")
  message(STATUS "SPECULA_ENABLE_CCACHE:      ${SPECULA_ENABLE_CCACHE}")
  message(STATUS "")
  message(STATUS "SPECULA_BUILD_TESTS:        ${SPECULA_BUILD_TESTS}")
  message(STATUS "SPECULA_BUILD_DOCS:         ${SPECULA_BUILD_DOCS}")
  message(STATUS "SPECULA_BUILD_APP:          ${SPECULA_BUILD_APP}")
  message(STATUS "")
  message(STATUS "SPECULA_ENABLE_PROFILING:   ${SPECULA_ENABLE_PROFILING}")
  message(STATUS "SPECULA_WARNINGS_AS_ERRORS: ${SPECULA_WARNINGS_AS_ERRORS}")
  if(SPECULA_ENABLE_COVERAGE)
    message(STATUS "SPECULA_ENABLE_COVERAGE:    ON (${SPECULA_COVERAGE_BACKEND})")
  else()
    message(STATUS "SPECULA_ENABLE_COVERAGE:    OFF")
  endif()
  message(STATUS "")
  string(REPLACE ";" " " SPECULA_SANITIZERS_STRING "${SPECULA_SANITIZERS}")
  message(STATUS "SANITIZERS:                 ${SPECULA_SANITIZERS_STRING}")
  message(STATUS "")
  message(STATUS "================================================================================")
  # gersemi: on
endif()
