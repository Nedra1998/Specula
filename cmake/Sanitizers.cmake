# Sanitizers.cmake - Defines the `sanitizers` interface target carrying the
# compile and link flags for the runtime sanitizers selected through the
# SPECULA_ENABLE_*SAN options. Link it PRIVATE into first-party targets:
#
#   target_link_libraries(<target> PRIVATE specula::sanitizers)
#
# Dependencies are not instrumented. This is fine for ASan, LSan and UBSan, but
# MSan reports false positives for any uninstrumented code, and TSan can miss
# races inside dependencies.
#
# This module defines the following variables:
#
# - SPECULA_SANITIZERS - The list of enabled sanitizer names.

add_library(sanitizers INTERFACE)
add_library(specula::sanitizers ALIAS sanitizers)

set(SPECULA_SANITIZERS "")
if(SPECULA_ENABLE_ASAN)
  list(APPEND SPECULA_SANITIZERS "address")
endif()
if(SPECULA_ENABLE_LSAN)
  list(APPEND SPECULA_SANITIZERS "leak")
endif()
if(SPECULA_ENABLE_MSAN)
  list(APPEND SPECULA_SANITIZERS "memory")
endif()
if(SPECULA_ENABLE_TSAN)
  list(APPEND SPECULA_SANITIZERS "thread")
endif()
if(SPECULA_ENABLE_UBSAN)
  list(APPEND SPECULA_SANITIZERS "undefined")
endif()

if(NOT SPECULA_SANITIZERS)
  return()
endif()

# Reject sanitizer combinations that the runtimes do not support
if("thread" IN_LIST SPECULA_SANITIZERS AND ("address" IN_LIST SPECULA_SANITIZERS OR "leak" IN_LIST SPECULA_SANITIZERS))
  message(FATAL_ERROR "ThreadSanitizer cannot be combined with AddressSanitizer or LeakSanitizer")
endif()
if("memory" IN_LIST SPECULA_SANITIZERS)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "MemorySanitizer is only supported by Clang")
  endif()
  list(LENGTH SPECULA_SANITIZERS _sanitizer_count)
  if(_sanitizer_count GREATER 1 AND NOT SPECULA_SANITIZERS STREQUAL "memory;undefined")
    message(FATAL_ERROR "MemorySanitizer can only be combined with UndefinedBehaviorSanitizer")
  endif()
  message(
    WARNING
    "MemorySanitizer requires every linked library, including the C++ standard library, to be instrumented; "
    "expect false positives from the prebuilt dependencies"
  )
endif()

if(MSVC)
  if(NOT SPECULA_SANITIZERS STREQUAL "address")
    message(FATAL_ERROR "MSVC only supports AddressSanitizer")
  endif()
  target_compile_options(sanitizers INTERFACE /fsanitize=address)
  return()
endif()

list(JOIN SPECULA_SANITIZERS "," _sanitizer_list)
target_compile_options(sanitizers INTERFACE -fsanitize=${_sanitizer_list} -fno-omit-frame-pointer)
target_link_options(sanitizers INTERFACE -fsanitize=${_sanitizer_list})

# Make undefined behaviour abort so it fails the test instead of only printing
if("undefined" IN_LIST SPECULA_SANITIZERS)
  target_compile_options(sanitizers INTERFACE -fno-sanitize-recover=undefined)
  target_link_options(sanitizers INTERFACE -fno-sanitize-recover=undefined)
endif()

# Report where uninitialized memory came from, not just where it was used
if("memory" IN_LIST SPECULA_SANITIZERS)
  target_compile_options(sanitizers INTERFACE -fsanitize-memory-track-origins=2)
endif()
