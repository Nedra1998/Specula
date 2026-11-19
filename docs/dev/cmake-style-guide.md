# CMake Style Guide {#dev-cmake-style-guide}

This guide describes how the build system in this repository is written and
organised. Like the [C++ style guide](#dev-cpp-style-guide), it is split into
what **tools enforce** and what **humans enforce in review**. Most of this
document covers the second category: naming, structure and ordering conventions
that `gersemi` can't check.

**Guiding principle:** a reader should be able to open any `CMakeLists.txt` or
module and predict where to find things: what it depends on, what it builds,
and which options change its behaviour. These are guidelines, not laws. Break
them when there's a good reason (see [Breaking the Rules](#dev-cmake-style-guide-breaking)),
and leave a short comment when you do.

[TOC]

## Tool-Enforced Rules

| Concern | Tool | Source of truth |
|---|---|---|
| Indentation, line length, argument wrapping, command name casing | `gersemi` | `.gersemirc` |
| **Everything else in this document** | Code review | This guide |

If a formatting rule disagrees with this document, the tool configuration wins
and this document should be updated.

Run `just format` (the `format` target) to check and `cmake --build <dir>
--target format-fix` to apply formatting. CMake code should be formatted before
commit, and CI should fail on `gersemi` diffs.

To exempt a block that `gersemi` would make less readable (such as the aligned
configuration summary in the root `CMakeLists.txt`), wrap it in
`# gersemi: off` / `# gersemi: on`. Use this sparingly.

## Naming

| Entity | Convention | Example |
|---|---|---|
| Commands (built-in and custom) | `snake_case` | `target_link_libraries`, `specula_enable_coverage` |
| Cache options | `SPECULA_CONSTANT_CASE` | `SPECULA_ENABLE_ASAN` |
| Global and module variables | `CONSTANT_CASE`, `SPECULA_` prefix when shared across files | `SPECULA_SANITIZERS` |
| Variables local to a function | `snake_case` | `output_dir` |
| Module-private variables and functions | Leading underscore | `_compiler_major`, `_specula_regex_escape` |
| Public functions and macros | `specula_` prefix, `snake_case` | `specula_enable_coverage()` |
| Targets | `kebab-case` | `unit-tests`, `tool-rgb2spec`, `check-clang-tidy` |
| Target aliases | `specula::<name>` | `specula::specula`, `specula::options` |
| Global and target properties | `SPECULA_CONSTANT_CASE` | `SPECULA_COVERAGE_TARGETS` |
| Modules | `PascalCase.cmake` | `Coverage.cmake`, `CompilerOptions.cmake` |
| Find modules | `Find<package>.cmake`, using the tool's own name | `Findclang-tidy.cmake`, `Findgersemi.cmake` |

Additional conventions:

- **Prefix everything that is global.** Cache variables, global properties and
  public functions share one namespace with every dependency pulled in through
  CPM. A bare `ENABLE_COVERAGE` can be read (or overwritten) by a third-party
  project; `SPECULA_ENABLE_COVERAGE` cannot. `BUILD_SHARED_LIBS` is the one
  deliberate exception, since it is a CMake convention that dependencies are
  meant to see.
- **Option names state their effect.** `SPECULA_BUILD_<thing>` controls whether
  a target is built, `SPECULA_ENABLE_<feature>` turns a feature or
  instrumentation on, and other boolean switches read as a statement
  (`SPECULA_WARNINGS_AS_ERRORS`).
- **Find modules define `<TOOL>_EXECUTABLE` and `<TOOL>_VERSION`** in
  `CONSTANT_CASE` (`CLANG_TIDY_EXECUTABLE`), and report through
  `find_package_handle_standard_args` so `<package>_FOUND` is set.
- **Code-quality targets are grouped by prefix.** An umbrella target (`format`,
  `format-fix`, `check`) depends on one target per tool, named
  `<umbrella>-<tool>` (`format-gersemi`, `check-cppcheck`).

## File Layout

### Directory structure

| Location | Contents |
|---|---|
| `CMakeLists.txt` | Project setup, global options and configuration, shared interface targets, `add_subdirectory()` calls |
| `<dir>/CMakeLists.txt` | Exactly one area of the project: `src/` (the library), `tests/`, `app/`, `tools/`, `docs/` |
| `cmake/<Name>.cmake` | One concern per module: `Coverage.cmake`, `Sanitizers.cmake`, `Lint.cmake` |
| `cmake/Find<package>.cmake` | Locating one external tool or library |

Third-party CMake files vendored into `cmake/` (`CPM.cmake`,
`GetGitRevisionDescription.cmake`) keep their upstream style and are not edited
to follow this guide.

### Section banners

Every `CMakeLists.txt` is split into sections with banner comments, so the same
kind of content is in the same place in every file:

```cmake
# ========== Dependencies ==========
```

Use these sections, in this order. Omit those that don't apply, except that
subdirectory files always start with `Options` and `Dependencies` (empty if
need be) so every file opens the same way.

1. **Project Setup** (root only): `cmake_minimum_required()` and `project()`
2. **Options:** `option()` declarations for this directory (root: **Global
   Options**)
3. **Dependencies:** `CPMAddPackage()` and `find_package()` calls
4. **Global Configuration** (root only): global variables, `CMAKE_MODULE_PATH`,
   compiler launcher setup
5. **Compiler Features:** platform detection and `check_*()` feature tests
6. **Interface Targets** (root only): `include()` of modules that define shared
   interface targets
7. **Code Quality Targets** (root only): `include(Format)`, `include(Lint)`
8. **Sources:** file globs, `configure_file()`, generated-source commands
9. **Library**, **Executable** or **Build Targets:** target definitions
10. **Testing:** test registration
11. **Configuration Summary** (root only)

### Root `CMakeLists.txt`

- **All cache options are declared in the root file**, grouped by purpose with
  a one-line comment (`# Global sanitizer options`). Modules and
  subdirectories read options but never declare them, so the root file
  is the single place to discover every switch.
- Modules are `include()`d from the root, before the `add_subdirectory()` calls
  that use what they define.
- Every option is reflected in the configuration summary (sanitizers are
  summarised as one combined line).

### Modules (`cmake/*.cmake`)

A module opens with a header comment naming the file, describing its purpose,
and listing **everything it defines** for other files to use:

```cmake
# Coverage.cmake - Code coverage instrumentation and reporting.
#
# This module defines the following function, which is a no-op when
# SPECULA_ENABLE_COVERAGE is OFF:
#
# - specula_enable_coverage(<target>) - Instrument <target> and include it in
#   the coverage report.
#
# This module defines the following variables:
#
# - SPECULA_COVERAGE_BACKEND - Either "llvm" or "gcov".
```

Document targets, functions, variables and the options read, in that order,
using the `- NAME - description` bullet form. Anything not listed is private
to the module and should be named with a leading underscore.

**Module rules of thumb:**

- **One concern per module.** Warnings live in `CompilerOptions.cmake`,
  sanitizers in `Sanitizers.cmake`, coverage in `Coverage.cmake`. A module
  that needs a heading like "and also..." should be split.
- **A disabled feature costs nothing.** When a module's option is off, it
  returns early and still defines its public functions (as no-ops) so callers
  never need an `if()` around them.
- **Missing optional tools are not errors.** `Format.cmake` and `Lint.cmake`
  only add a tool's target when `find_package()` finds it. A tool that an
  explicitly enabled option needs (such as `gcovr` for coverage) is `REQUIRED`.

## Targets

### Target-based commands only

Configure targets, never directories. Use `target_compile_options()`,
`target_include_directories()`, `target_compile_definitions()`,
`target_link_libraries()` and friends. **Do not use** `add_compile_options()`,
`include_directories()`, `add_definitions()`, `link_libraries()` or direct
writes to `CMAKE_CXX_FLAGS`. Those leak into every target in the directory,
including dependencies added afterwards.

Settings shared by many targets go on an **interface target** that each target
links explicitly:

| Interface target | Carries | Linked by |
|---|---|---|
| `specula::options` | C++ standard, warnings, hardening | Every first-party target |
| `specula::sanitizers` | Sanitizer compile and link flags | `specula`, `unit-tests`, `app` (not `tools`) |

Coverage is the exception: it is applied per target with
`specula_enable_coverage()` because the report needs to know which binaries
were instrumented.

### Order of commands for a target

Keep a target's commands together, in this order:

1. `add_library()` / `add_executable()`
2. `add_library(specula::<name> ALIAS <name>)` / `add_executable(... ALIAS ...)`
3. `target_include_directories()`, with third-party paths in a separate
   `SYSTEM` call after the project's own
4. `target_link_libraries()`
5. `target_compile_features()`
6. `target_compile_definitions()`
7. `target_compile_options()` / `target_link_options()`
8. `set_target_properties()`
9. Feature helpers such as `specula_enable_coverage()`

### Visibility and linking

- **Always state visibility** (`PUBLIC`, `PRIVATE`, `INTERFACE`), even where
  CMake would accept it being left out.
- **Default to `PRIVATE`.** Use `PUBLIC` only when the dependency appears in
  the target's own public headers.
- **Interface targets carrying build settings are always linked `PRIVATE`**,
  so warnings and instrumentation never propagate to consumers.
- **Link through aliases** (`specula::specula`, `fmt::fmt`), never bare target
  names, when an alias exists. A typo in an alias is a configure error; a typo
  in a bare name is silently treated as a library file to link.
- Within a `target_link_libraries()` call, list project interface targets
  first, then project libraries, then third-party libraries.

### Third-party includes

Include directories from dependencies that don't provide a CMake target (stb,
lodepng, qoi, rply) are added as `SYSTEM`. This keeps their headers out of
compiler warnings and `clang-tidy`:

```cmake
target_include_directories(specula SYSTEM PRIVATE "${stb_SOURCE_DIR}" "${lodepng_SOURCE_DIR}")
```

## Options, Variables and Configuration

### Options

- Every option has a short description that completes the sentence "this
  option will...": `"Enable AddressSanitizer"`, `"Build unit tests"`.
- Defaults suit a developer build. Stricter or slower settings
  (`SPECULA_WARNINGS_AS_ERRORS`, sanitizers, coverage) default to `OFF` and are
  turned on by reconfiguring the single `build/` directory, e.g.
  `just reconfigure -DSPECULA_ENABLE_COVERAGE=ON`.
- The build tree always lives in `build/` at the repository root, so tools
  such as clangd find `build/compile_commands.json` without extra
  configuration.

### Build configuration

- **Never compare `CMAKE_BUILD_TYPE`** to choose flags or definitions. It is
  empty under multi-config generators. Use generator expressions instead:
  `$<$<CONFIG:Debug>:SPECULA_DEBUG_BUILD>`.
- Reading `CMAKE_BUILD_TYPE` only to **warn** is fine (see the optimized-build
  warning in `Coverage.cmake`), provided the check also passes when the variable
  is empty.
- Branch on the **compiler** with `CMAKE_CXX_COMPILER_ID` (`MATCHES
  "GNU|Clang"`) and on MSVC-style command lines with `MSVC`. Prefer `if()`
  blocks over long generator expressions when the condition is known at
  configure time.

### Variables

- **Quote expansions that are paths or strings:** `"${PROJECT_SOURCE_DIR}/include"`.
  Leave expansions that are deliberately lists unquoted (`${CXX_SOURCE_FILES}`).
- **Use `PROJECT_SOURCE_DIR` and `PROJECT_BINARY_DIR`**, not `CMAKE_SOURCE_DIR`
  / `CMAKE_BINARY_DIR`, for paths inside this project. They stay correct when
  Specula is itself added to another build. The `CMAKE_*` forms are only for
  build-tree-wide artifacts such as `compile_commands.json`.
- Use `CMAKE_CURRENT_SOURCE_DIR` / `CMAKE_CURRENT_BINARY_DIR` for files that
  belong to the directory being processed.
- Inside functions, return values through an output variable named by the
  caller (`set(${out_var} ... PARENT_SCOPE)`), not by setting a fixed global.

## Dependencies

- All dependencies go through **CPM** in the `Dependencies` section of the
  directory that uses them. If two directories need the same package, both
  declare it with the same version; CPM adds it only once.
- Use the `gh:<owner>/<repo>` shorthand. Pin to a release when the project
  publishes releases: `@<version>` for `v`-prefixed tags
  (`gh:gabime/spdlog@1.17.0`), or `#<tag>` when the tag has no `v` prefix
  (`gh:fmtlib/fmt#12.1.0`). Projects without releases track their default
  branch (`gh:nothings/stb#master`).
- Use the `URI` form with `OPTIONS` to configure a dependency, rather than
  setting its cache variables before the call:

```cmake
CPMAddPackage(URI "gh:gabime/spdlog@1.17.0" OPTIONS "SPDLOG_FMT_EXTERNAL ON")
```

- Non-GitHub archives use `URL` with a `URL_HASH`.
- A `PATCHES` entry needs a `TODO` explaining what would let us drop it.

## Sources

- Collect sources with `file(GLOB_RECURSE ... CONFIGURE_DEPENDS ...)` so new
  files are picked up without a manual reconfigure. Glob explicit directories
  and extensions; never glob the whole source tree, which would include
  `build/`.
- Generated sources are produced by `add_custom_command(OUTPUT ...)` into
  `CMAKE_CURRENT_BINARY_DIR`, list the generator tool and its inputs in
  `DEPENDS`, and are appended to the target's source list.
- Configured headers go in `${CMAKE_CURRENT_BINARY_DIR}/include/specula/`, with
  `@ONLY` substitution.

## Custom Targets and Commands

Every `add_custom_target()` and `add_custom_command()`:

- passes `VERBATIM`, so arguments are quoted correctly on every platform;
- sets `WORKING_DIRECTORY` explicitly;
- has a `COMMENT` that describes the action as a present participle ending in
  `...`, such as `"Running clang-tidy static analysis..."`;
- invokes filesystem operations through `${CMAKE_COMMAND} -E` (`rm`,
  `make_directory`, `env`) rather than shell utilities, so it works without a
  POSIX shell;
- uses `${CMAKE_COMMAND} -P <script>` for anything needing logic, rather than
  shell pipelines.

Pipelines (`|`) and shell globs are not portable. Where one is unavoidable, as
with the colourised `iwyu` output, keep it confined to a single command and
note why.

## Comments and Messages

### Comments

- Comments are full sentences, wrapped at 80 columns even though code may run
  to the 120-column `gersemi` limit.
- Explain **why**, not what: "The tools run during the build to generate
  sources, so they are deliberately not linked against specula::sanitizers",
  not "Link the tools".
- Every `if()` that checks for an optional tool or a platform gets a comment
  saying what happens in each case.

### Messages

| Level | Use for |
|---|---|
| `STATUS` | Informational output: the configuration summary, an optional tool that wasn't found |
| `WARNING` | A configuration that works but is probably not what the user wants (coverage on an optimized build, ccache missing) |
| `SEND_ERROR` | A problem that should fail configuration, when continuing to report further problems is useful |
| `FATAL_ERROR` | An impossible configuration that must stop immediately (incompatible sanitizers, missing required tool) |

Messages name the option or tool involved and, where possible, say how to fix
the problem:
`"SPECULA_ENABLE_COVERAGE is ON but SPECULA_BUILD_TESTS is OFF; the coverage target is unavailable"`.

### Syntax details `gersemi` doesn't normalise

- Closing commands take no arguments: `endif()`, `endforeach()`,
  `endfunction()`, not `endif(FOO)`.
- Use `if(VAR)` and `if(NOT VAR)` for booleans, not `if(${VAR})` or
  `if(VAR STREQUAL "ON")`.
- Use `IN_LIST`, `IN LISTS` and `IN ITEMS` instead of hand-rolled list loops.
- Prefer `list()` and `string()` sub-commands over `set()` with manual
  concatenation.

## Breaking the Rules {#dev-cmake-style-guide-breaking}

Reasonable exceptions include:

- **Dependency requirements:** a module must be included or a target defined
  before another can use it.
- **Third-party and vendored CMake** (`CPM.cmake`,
  `GetGitRevisionDescription.cmake`, Catch2's `Catch.cmake`) follows its own
  conventions.
- **Upstream conventions:** variables that CMake or a dependency defines
  (`BUILD_SHARED_LIBS`, `<package>_SOURCE_DIR`) keep their names.
- **Platform workarounds** that need non-portable commands, with a comment
  naming the platform.
- **Historical code:** don't reorder files purely for style. Bring them into
  line when you're making substantial changes to them anyway.

When you deviate, add a one-line comment explaining why if it isn't obvious.

## Examples

### Subdirectory `CMakeLists.txt`

```cmake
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

specula_enable_coverage(unit-tests)

# ========== Testing ==========

catch_discover_tests(unit-tests DISCOVERY_MODE PRE_TEST)
```

### Module defining an interface target

```cmake
# Sanitizers.cmake - Defines the `sanitizers` interface target carrying the
# compile and link flags for the runtime sanitizers selected through the
# SPECULA_ENABLE_*SAN options. Link it PRIVATE into first-party targets.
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

# Nothing to configure when every sanitizer is disabled
if(NOT SPECULA_SANITIZERS)
  return()
endif()

list(JOIN SPECULA_SANITIZERS "," _sanitizer_list)
target_compile_options(sanitizers INTERFACE -fsanitize=${_sanitizer_list} -fno-omit-frame-pointer)
target_link_options(sanitizers INTERFACE -fsanitize=${_sanitizer_list})
```

## Quick reference

### `CMakeLists.txt` section order

1. Project Setup (root)
2. Options / Global Options
3. Dependencies
4. Global Configuration (root)
5. Compiler Features
6. Interface Targets (root)
7. Code Quality Targets (root)
8. Sources
9. Library / Executable / Build Targets
10. Testing
11. Configuration Summary (root)

### Target command order

1. `add_library` / `add_executable`
2. Alias
3. `target_include_directories` (project, then `SYSTEM`)
4. `target_link_libraries`
5. `target_compile_features`
6. `target_compile_definitions`
7. `target_compile_options` / `target_link_options`
8. `set_target_properties`
9. Feature helpers (`specula_enable_coverage`)
