# Docstring Guide {#dev-docstring-guide}

How Specula's headers are documented for Doxygen. Written for agents (and humans)
adding or rewriting docstrings. The **reference implementation** is
`include/specula/util/pstd/`: when a rule here is unclear, match what those headers do.

[TOC]

## Workflow

1. **Read before writing.** Read the header, its `.cpp` in `src/`, and its call sites
   or tests where behaviour is unclear. Each description must be true of the code as
   written: describe what the implementation does, including where it diverges from
   `std` or from pbrt-v4.
2. **Write the docs** following the rules below, header by header.
3. **Verify** with the [checks](#dev-docstring-guide-checks). The work is done when:
   - every entity listed under [Coverage](#dev-docstring-guide-coverage) is documented;
   - the Doxygen check prints zero param, return, typedef or "not documented" warnings
     for the headers you touched (pre-existing cross-file `@ref` and mainpage warnings
     may remain);
   - every doc block follows the [tag order](#dev-docstring-guide-order);
   - `clang-format --dry-run` is clean, the project builds and `ctest` passes;
   - `git diff` shows only comment changes, plus any parameter names you added.

When several agents split the work, give each a disjoint set of files and let only one
run the full build at a time; concurrent builds collide in the shared `build/` tree.

## Coverage {#dev-docstring-guide-coverage}

Document every entity Doxygen extracts (`EXTRACT_PRIVATE = NO`), i.e. everything public
or protected:

- **Files**: every header opens with an `@file` block (see [File blocks](#dev-docstring-guide-file)).
- **Namespaces**: once, in the umbrella header that exports the sub-headers.
- **Classes, structs, enums**, including forward declarations and specializations.
- **Functions**: free functions, members, constructors, operators, friend functions, and
  `= default` / `= delete` members. Each overload gets its own complete block.
- **Type aliases** (`using value_type = T;`) and **data members**.
- **Enum values**.

Private members are optional; document one when its behaviour is non-obvious
(e.g. `do_allocate` in a resource).

Within each block:

- `@tparam` for **every** template parameter: type, non-type (`N`), parameter packs
  (`Args`) and SFINAE guards. Doxygen does not warn about missing `@tparam`, so check by
  reading.
- `@param` for **every** function parameter, with a name that exactly matches the
  declaration. Give unnamed parameters a name: `other` for copy/move constructors and
  assignment, a descriptive name plus `[[maybe_unused]]` for tag or ranking parameters.
  This is the only code change allowed.
- `@return` for every function with a non-`void` return type. Constructors, destructors,
  `void` functions and deleted functions have none.

## Content and level of detail

**Brief** (`@brief`): one sentence, ending in a period, that says what the entity *is* or
*does*.

- Functions start with a present-tense verb: "Constructs…", "Returns…", "Appends…".
- Types, aliases and values are noun phrases: "Element type.", "Bump-pointer memory resource."
- Code (identifiers, expressions, types) goes in backticks: "Returns the element at index `i`."
- The brief may state a key fact the signature hides: "Constructs an empty vector with no
  storage (`data() == nullptr`)."

**Description** (paragraphs after the brief): the goal is that a reader with the
documentation and the code side by side can understand how the renderer works. Write a
description when the brief is not enough **and** the code alone does not make clear what
the entity does or how it works. It carries the context and explanation that the code
cannot express:

- **The math being implemented**: the formula, its terms, and where it comes from (the
  pbrt-v4 section or paper), written with `@f$ … @f$` inline or `@f[ … @f]` for display
  equations (MathJax is enabled). Example: a sampling routine states the PDF it samples
  and the inversion it performs; a spectrum states the function it evaluates.
- **The rendering context**: what role the entity plays in the renderer, why the
  algorithm was chosen, and what assumptions it makes (coordinate frames, units,
  normalisation, which quantities are radiometric).
- **Why it exists or how it differs**, e.g. "Device-safe optional value: `std::optional`
  cannot be relied on in GPU device code." For deviations from `std` or pbrt, use a bullet
  list introduced by "Differences from `std::optional`:".
- **Behaviour a caller must know**: ownership, lifetime, numerical edge cases, what
  happens on an empty or invalid state.

**Specula's code in its own right.** Describe each entity for what it is and does in
Specula, not as a port or translation of pbrt-v4: never call a file or entity a "port of"
pbrt. pbrt may be cited where it helps the reader, as the source of an algorithm, a book
section to read, or the origin of a known defect ("inherited from pbrt-v4").

**Only functional differences.** When comparing with pbrt-v4 or `std`, list only
differences that change behaviour or the API a caller relies on: semantics, edge cases,
complexity, missing or extra operations, signatures. Leave out cosmetic ones such as
naming (snake_case vs CamelCase), assertion macros (`ASSERT` vs `CHECK`), formatting or
internal refactors that behave the same.

Keep descriptions to the point. Each sentence should tell the reader something the code
does not already make plain; documentation that restates the code is noise, and the
codebase should stay mostly code. A one-line accessor needs only a brief; a sampling
routine or a light-transport algorithm may earn several paragraphs and a formula. Most
members need only a brief and their tags.

**Tag descriptions**: brief when the meaning is self-evident (`@param v Value to copy.`),
but always accurate to the implementation. Add the details that matter: units, valid
ranges, what `0` or a default means, ownership, "(ignored)" for a parameter the body never
uses, and which overload rule applies. Describe the role of the value; the type is
already in the signature.

**Semantic tags**: each one has a specific job:

| Tag | Use for |
|---|---|
| `@note` | Noteworthy behaviour or a deviation the reader should be aware of. |
| `@warning` | A footgun that produces wrong results or UB if missed (e.g. an unconstrained overload that hijacks a call). |
| `@todo` | A known defect or divergence worth fixing (e.g. unconditional `noexcept`, a dangling reference). |
| `@pre` | A caller obligation (e.g. "`alignment` is a power of two."). |
| `@post` | A guaranteed state after the call. |
| `@see` | The cppreference page for the `std` analogue, or a related Specula entity. |
| `@ref` | An inline cross-link to another documented entity. |

**Overload sets**: every overload is fully documented. The primary overload (usually the
`float` or first one) carries the `@see` link and any `@todo` shared by the set; secondary
overloads repeat the brief and their own `@param`/`@return`, and may shorten the brief.

## Formatting

- Doxygen commands use `@`, never `\`.
- Always write an explicit `@brief`: the config has `JAVADOC_AUTOBRIEF = NO`, so text
  without it becomes the detailed description and disappears from summary tables.
- A doc that fits on one line uses `///`:

  ```cpp
  /// @brief Element type.
  using value_type = T;
  ```

- Anything longer uses a Javadoc block, with `/**` and `*/` on their own lines and a
  ` * ` prefix on every line. Tag continuation lines are not indented:

  ```cpp
  /**
   * @brief Copies the range `[first, last)`.
   * @warning Unconstrained, unlike `std::vector`: `vector<int>(3, 5)` selects this overload
   * with `InputIt = int` instead of the `(count, value)` constructor.
   *
   * @tparam InputIt Iterator type of the source range.
   * @param first Start of the source range.
   * @param last End (exclusive) of the source range.
   * @param alloc Allocator used for the storage.
   * @pre `last - first` must be valid, i.e. `InputIt` must in practice be random access.
   */
  ```

- Trailing `///<` comments are fine for data members in a tightly packed list.
- Respect the 100-column limit from `.clang-format`. If clang-format would wrap a `///`
  line, convert it to a block rather than letting `*/` land on its own line.

### Tag order {#dev-docstring-guide-order}

Every block follows this layout. The first part is the description; the second is the
reference.

```text
@brief
<description paragraphs and lists>
@note → @warning → @todo
<blank line>
@tparam → @param → @return → @pre → @post → @see
```

- `@tparam` and `@param` follow declaration order.
- Tags within each part are contiguous, with no blank lines between them.
- A blank ` *` line separates description paragraphs from the brief, and separates the
  description part from the reference part. A block with only a brief and reference tags
  has no blank line.

### File blocks {#dev-docstring-guide-file}

Each header begins with an `@file` block: a brief naming what the header provides, a
short paragraph of context (what it is for, why it exists) and a `@see` to the `std` or
external reference where one applies. The umbrella header documents the namespace.

Don't mention include-what-you-use in doc comments ("IWYU-private: include …"): the
`// IWYU pragma` comment in the code already records which header to include, and it is
not API documentation.

A minimal file block:

```cpp
/**
 * @file
 * @brief Device-safe optional value, a stand-in for `std::optional`, plus its `fmt` formatter.
 */
```

## Checks {#dev-docstring-guide-checks}

**Doxygen warnings.** Run Doxygen on just the touched headers with every doc warning
enabled. This needs a configured `build/` (for `build/docs/Doxyfile.docs`):

```bash
out=$(mktemp -d)
{ cat build/docs/Doxyfile.docs
  echo "INPUT = include/specula/util/pstd/vector.hpp"   # headers to check
  echo "OUTPUT_DIRECTORY = $out"
  echo "GENERATE_HTML = NO"; echo "GENERATE_LATEX = NO"; echo "HAVE_DOT = NO"
  echo "WARN_IF_UNDOCUMENTED = YES"; echo "WARN_IF_DOC_ERROR = YES"
  echo "WARN_IF_INCOMPLETE_DOC = YES"; echo "WARN_NO_PARAMDOC = YES"
  echo "WARN_LOGFILE = $out/warn.log"; echo "QUIET = YES"
} > "$out/Doxyfile"
doxygen "$out/Doxyfile" >/dev/null 2>&1; cat "$out/warn.log"; rm -rf "$out"
```

Fix every "parameters … are not documented", "… not (all) documented", "argument … is
not found in the argument list", "return type … is not documented" and "Member … is not
documented" warning. Warnings about `@ref` targets in other files, or about the
`docs/README.md` mainpage, are artefacts of the partial run.

**Tag order.** Doxygen does not check order. Read each block against the
[layout](#dev-docstring-guide-order), or script the check: parse each block's tags and
compare them with the order above.

**Code unchanged.** List the changed lines that aren't comments; only parameter names you
added should appear:

```bash
git diff -U0 -- include/ | grep -E '^[-+][^-+]' | grep -vE '^[-+]\s*(\*|/\*\*|//)'
```

**Build.** Run `clang-format --dry-run <headers>`, then `cmake --build build` and
`ctest --test-dir build`.
