# CompilerOptions.cmake - Defines the `options` interface target carrying the
# compile settings shared by every first-party target: the C++ standard,
# compiler warnings, and standard library hardening. Link it PRIVATE so the
# settings never leak to consumers or dependencies:
#
#   target_link_libraries(<target> PRIVATE specula::options)
#
# This module reads the following options:
#
# - SPECULA_WARNINGS_AS_ERRORS - Treat compiler warnings as errors.

add_library(options INTERFACE)
add_library(specula::options ALIAS options)

target_compile_features(options INTERFACE cxx_std_20)

# Enable the standard library's precondition checks (bounds checks on
# operator[], front() on empty containers, ...) in Debug builds. These are
# cheap and do not change the ABI.
target_compile_definitions(options INTERFACE $<$<CONFIG:Debug>:_GLIBCXX_ASSERTIONS>)

if(MSVC)
  target_compile_options(options INTERFACE /W4 /permissive-)
  if(SPECULA_WARNINGS_AS_ERRORS)
    target_compile_options(options INTERFACE /WX)
  endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(
    options
    INTERFACE
      -Wall
      -Wextra
      -Wpedantic
      -Wshadow
      -Wnon-virtual-dtor
      -Wold-style-cast
      -Wcast-align
      -Woverloaded-virtual
      # -Wconversion
      # -Wsign-conversion
      # -Wdouble-promotion
      -Wnull-dereference
      -Wformat=2
      -Wimplicit-fallthrough
  )

  # Additional diagnostics only available in GCC
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(
      options
      INTERFACE -Wmisleading-indentation -Wduplicated-cond -Wduplicated-branches -Wlogical-op -Wuseless-cast
    )
  endif()

  if(SPECULA_WARNINGS_AS_ERRORS)
    target_compile_options(options INTERFACE -Werror)
  endif()
else()
  message(WARNING "No warning flags are defined for the ${CMAKE_CXX_COMPILER_ID} compiler")
endif()
