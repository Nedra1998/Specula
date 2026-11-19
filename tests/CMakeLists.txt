# ========== Options ==========
# ========== Dependencies ==========

CPMAddPackage("gh:catchorg/Catch2@3.12.0")
list(APPEND CMAKE_MODULE_PATH "${Catch2_SOURCE_DIR}/extras")
include(Catch)

# ========== Sources ==========

file(GLOB_RECURSE headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp")
file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

# ========== Executable ==========

add_executable(unit-tests ${headers} ${sources})
add_executable(specula::tests ALIAS unit-tests)

target_include_directories(unit-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(unit-tests PRIVATE specula::options specula::sanitizers specula::specula Catch2::Catch2)

target_compile_options(unit-tests PRIVATE "-include" "${CMAKE_CURRENT_SOURCE_DIR}/catch2_fmt_compat.hpp")

specula_enable_coverage(unit-tests)

# ========== Testing ==========

# Discover tests when ctest runs instead of after every build, so instrumented
# builds (sanitizers, coverage) do not run the binary at build time
catch_discover_tests(unit-tests DISCOVERY_MODE PRE_TEST)
