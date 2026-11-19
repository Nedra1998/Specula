# ========== Options ==========
# ========== Dependencies ==========

CPMAddPackage("gh:jarro2783/cxxopts@3.3.1")
CPMAddPackage("gh:Neargye/magic_enum#master")
CPMAddPackage("gh:lvandeve/lodepng#master")

# ========== Executable ==========

# The tools run during the build to generate sources, so they are deliberately
# not linked against specula::sanitizers
add_library(tools INTERFACE)
target_include_directories(tools SYSTEM INTERFACE "${lodepng_SOURCE_DIR}")
target_link_libraries(
  tools
  INTERFACE specula::options spdlog::spdlog fmt::fmt cxxopts::cxxopts magic_enum::magic_enum
)

add_executable(tool-bluenoise bluenoise.cpp)
target_link_libraries(tool-bluenoise PUBLIC tools)

add_executable(tool-rgb2spec rgb2spec.cpp)
target_link_libraries(tool-rgb2spec PUBLIC tools)
