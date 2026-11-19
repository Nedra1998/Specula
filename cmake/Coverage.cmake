# Coverage.cmake - Code coverage instrumentation and reporting. The backend is
# chosen from the C++ compiler:
#
# - Clang: source-based coverage (-fprofile-instr-generate -fcoverage-mapping),
#   reported with llvm-profdata and llvm-cov.
# - GCC: gcov-based coverage (--coverage), reported with gcovr.
#
# This module defines the following function, which is a no-op when
# SPECULA_ENABLE_COVERAGE is OFF:
#
# - specula_enable_coverage(<target>) - Instrument <target> and include it in
#   the coverage report.
#
# When SPECULA_ENABLE_COVERAGE is ON it also defines the following target:
#
# - coverage - Reset the counters, run the test suite through ctest, and write
#   an HTML report to <build>/coverage/html along with a text summary on
#   stdout. Only sources under include/ and src/ are reported.
#
# This module defines the following variables:
#
# - SPECULA_COVERAGE_BACKEND - Either "llvm" or "gcov".

# Script mode, used by the gcov backend: delete stale .gcda counter files so the
# report only reflects the upcoming test run.
#
#   cmake -DSPECULA_COVERAGE_RESET_DIR=<dir> -P Coverage.cmake
if(CMAKE_SCRIPT_MODE_FILE)
  file(GLOB_RECURSE _gcda_files "${SPECULA_COVERAGE_RESET_DIR}/*.gcda")
  if(_gcda_files)
    file(REMOVE ${_gcda_files})
  endif()
  return()
endif()

function(specula_enable_coverage target)
  if(NOT SPECULA_ENABLE_COVERAGE)
    return()
  endif()
  target_compile_options(${target} PRIVATE ${SPECULA_COVERAGE_COMPILE_OPTIONS})
  target_link_options(${target} PRIVATE ${SPECULA_COVERAGE_LINK_OPTIONS})
  set_property(GLOBAL APPEND PROPERTY SPECULA_COVERAGE_TARGETS ${target})
endfunction()

if(NOT SPECULA_ENABLE_COVERAGE)
  return()
endif()

# ========== Backend Selection ==========

if(MSVC)
  message(FATAL_ERROR "Code coverage is not supported with MSVC-style compilers")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  set(SPECULA_COVERAGE_BACKEND "llvm")
  set(SPECULA_COVERAGE_COMPILE_OPTIONS -fprofile-instr-generate -fcoverage-mapping)
  set(SPECULA_COVERAGE_LINK_OPTIONS -fprofile-instr-generate)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  set(SPECULA_COVERAGE_BACKEND "gcov")
  # Atomic counter updates keep the counts correct in multi-threaded tests
  set(SPECULA_COVERAGE_COMPILE_OPTIONS --coverage -fprofile-update=atomic)
  set(SPECULA_COVERAGE_LINK_OPTIONS --coverage)
else()
  message(FATAL_ERROR "Code coverage is not supported with the ${CMAKE_CXX_COMPILER_ID} compiler")
endif()

if(CMAKE_BUILD_TYPE AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
  message(WARNING "Optimized builds (${CMAKE_BUILD_TYPE}) give misleading coverage; use a Debug build")
endif()

# The coverage tools must match the compiler version, so prefer the versioned
# names and the compiler's own directory before falling back to the defaults
string(REGEX MATCH "^[0-9]+" _compiler_major "${CMAKE_CXX_COMPILER_VERSION}")
get_filename_component(_compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)

if(SPECULA_COVERAGE_BACKEND STREQUAL "llvm")
  find_program(
    LLVM_PROFDATA_EXECUTABLE
    NAMES llvm-profdata-${_compiler_major} llvm-profdata
    HINTS "${_compiler_dir}"
    REQUIRED
  )
  find_program(LLVM_COV_EXECUTABLE NAMES llvm-cov-${_compiler_major} llvm-cov HINTS "${_compiler_dir}" REQUIRED)
  mark_as_advanced(LLVM_PROFDATA_EXECUTABLE LLVM_COV_EXECUTABLE)
else()
  find_program(GCOV_EXECUTABLE NAMES gcov-${_compiler_major} gcov HINTS "${_compiler_dir}" REQUIRED)
  find_program(GCOVR_EXECUTABLE NAMES gcovr REQUIRED)
  mark_as_advanced(GCOV_EXECUTABLE GCOVR_EXECUTABLE)
endif()

# ========== Coverage Target ==========

# Escape a string so it matches literally when used as a regular expression
function(_specula_regex_escape out_var value)
  string(REGEX REPLACE "([][.+*?^$()|{}\\\\])" "\\\\\\1" escaped "${value}")
  set(${out_var} "${escaped}" PARENT_SCOPE)
endfunction()

# Creates the coverage target. This is deferred until the end of the top-level
# CMakeLists.txt so that every target registered through
# specula_enable_coverage() is known.
function(_specula_add_coverage_target)
  if(NOT SPECULA_BUILD_TESTS)
    message(WARNING "SPECULA_ENABLE_COVERAGE is ON but SPECULA_BUILD_TESTS is OFF; the coverage target is unavailable")
    return()
  endif()

  get_property(targets GLOBAL PROPERTY SPECULA_COVERAGE_TARGETS)
  set(output_dir "${CMAKE_BINARY_DIR}/coverage")
  set(source_dirs "${PROJECT_SOURCE_DIR}/include" "${PROJECT_SOURCE_DIR}/src")
  cmake_host_system_information(RESULT jobs QUERY NUMBER_OF_LOGICAL_CORES)
  set(
    run_tests
    ${CMAKE_CTEST_COMMAND}
    --test-dir
    "${CMAKE_BINARY_DIR}"
    -C
    $<CONFIG>
    --output-on-failure
    -j
    ${jobs}
  )

  if(SPECULA_COVERAGE_BACKEND STREQUAL "llvm")
    # llvm-cov needs every binary that contains instrumented code. Static
    # libraries are covered by the executables that link them. The first
    # binary is positional and the rest are passed with -object.
    set(objects "")
    foreach(target IN LISTS targets)
      get_target_property(type ${target} TYPE)
      if(type MATCHES "^(EXECUTABLE|SHARED_LIBRARY|MODULE_LIBRARY)$")
        if(objects)
          list(APPEND objects -object)
        endif()
        list(APPEND objects $<TARGET_FILE:${target}>)
      endif()
    endforeach()

    # Every test runs in its own process and both the library and executable
    # write profiles, so %m merges them into a small per-module pool of files.
    set(profraw_dir "${output_dir}/profraw")
    set(profdata "${output_dir}/coverage.profdata")
    add_custom_target(
      coverage
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${profraw_dir}" "${output_dir}/html"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${profraw_dir}"
      COMMAND ${CMAKE_COMMAND} -E env "LLVM_PROFILE_FILE=${profraw_dir}/%4m.profraw" ${run_tests}
      COMMAND ${LLVM_PROFDATA_EXECUTABLE} merge -sparse -o "${profdata}" "${profraw_dir}"
      COMMAND
        ${LLVM_COV_EXECUTABLE} show ${objects} -instr-profile=${profdata} -format=html -output-dir=${output_dir}/html
        -show-line-counts-or-regions -show-branches=count ${source_dirs}
      COMMAND ${LLVM_COV_EXECUTABLE} report ${objects} -instr-profile=${profdata} ${source_dirs}
      COMMAND ${CMAKE_COMMAND} -E echo "HTML coverage report: ${output_dir}/html/index.html"
      WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
      COMMENT "Running tests and generating the code coverage report..."
      VERBATIM
    )
  else()
    set(filters "")
    foreach(dir IN LISTS source_dirs)
      _specula_regex_escape(escaped "${dir}/")
      list(APPEND filters --filter "${escaped}")
    endforeach()

    add_custom_target(
      coverage
      COMMAND ${CMAKE_COMMAND} -DSPECULA_COVERAGE_RESET_DIR=${CMAKE_BINARY_DIR} -P "${_SPECULA_COVERAGE_MODULE}"
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${output_dir}/html"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${output_dir}/html"
      COMMAND ${run_tests}
      COMMAND
        ${GCOVR_EXECUTABLE} --root "${PROJECT_SOURCE_DIR}" ${filters} --gcov-executable "${GCOV_EXECUTABLE}" -j ${jobs}
        --exclude-unreachable-branches --exclude-throw-branches --html-details "${output_dir}/html/index.html" --txt
        --print-summary "${CMAKE_BINARY_DIR}"
      COMMAND ${CMAKE_COMMAND} -E echo "HTML coverage report: ${output_dir}/html/index.html"
      WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
      COMMENT "Running tests and generating the code coverage report..."
      VERBATIM
    )
  endif()

  if(targets)
    add_dependencies(coverage ${targets})
  endif()
endfunction()

set(_SPECULA_COVERAGE_MODULE "${CMAKE_CURRENT_LIST_FILE}")
cmake_language(DEFER CALL _specula_add_coverage_target)
