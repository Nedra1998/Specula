/**
 * @file
 * @brief `TypePack` compile-time type list and the metafunctions that query and transform it.
 *
 * These helpers back `TaggedPointer`,
 * which maps each pointee type to a tag via IndexOf. Metafunctions are class templates that
 * expose their result as a static `count`/`value` or a nested `type`; a query on a type that
 * does not match any specialization either fails a `static_assert` (IndexOf) or yields a struct
 * with no `type` member.
 *
 * Unlike pbrt-v4, the primary templates of `RemoveFirstN`, `Prepend` and `TakeFirstN` are empty
 * structs rather than declared-only (incomplete) types, so a failed query is a missing `type`
 * member rather than an incomplete-type error.
 */

#ifndef SPECULA_UTIL_CONTAINERS_TYPE_PACK_HPP
#define SPECULA_UTIL_CONTAINERS_TYPE_PACK_HPP

// IWYU pragma: private, include "specula/util/containers.hpp"

#include <cstddef>
#include <type_traits>

namespace specula {
  /**
   * @brief Compile-time list of types; carries no data.
   *
   * Used as a tag value (`TypePack<Ts...>()`) to drive overload resolution, and as the list
   * argument of the metafunctions in this header.
   *
   * @tparam Ts Types in the list, in order; may be empty and may contain duplicates.
   */
  template <typename... Ts> struct TypePack {
    /// @brief Number of types in the pack, `sizeof...(Ts)`.
    static constexpr size_t count = sizeof...(Ts);
  };

  /**
   * @brief Zero-based index of the first occurrence of `T` in a TypePack, as `count`.
   *
   * This primary template is reached only when `T` is absent (recursion bottoms out at
   * `TypePack<>`) or the list argument is not a TypePack; it then fails a `static_assert`, so
   * a missing type is a compile error rather than a silent index.
   *
   * @tparam T Type to look up.
   * @tparam Ts In practice a single `TypePack<...>` to search.
   */
  template <typename T, typename... Ts> struct IndexOf {
    /// @brief Placeholder value; never usable because the `static_assert` fails.
    static constexpr size_t count = 0;
    static_assert(!std::is_same_v<T, T>, "Type not present in TypePack");
  };

  /**
   * @brief IndexOf base case: `T` is the head of the pack.
   * @tparam T Type looked up, equal to the head of the pack.
   * @tparam Ts Remaining types of the pack.
   */
  template <typename T, typename... Ts> struct IndexOf<T, TypePack<T, Ts...>> {
    /// @brief Index of `T`: `0`.
    static constexpr size_t count = 0;
  };

  /**
   * @brief IndexOf recursive case: the head `U` is not `T`, so search the tail.
   * @tparam T Type to look up.
   * @tparam U Head of the pack, different from `T`.
   * @tparam Ts Remaining types of the pack.
   */
  template <typename T, typename U, typename... Ts> struct IndexOf<T, TypePack<U, Ts...>> {
    /// @brief Index of `T`: one more than its index in `TypePack<Ts...>`.
    static constexpr size_t count = 1 + IndexOf<T, TypePack<Ts...>>::count;
  };

  /**
   * @brief Whether `T` occurs in a TypePack, as `value`.
   *
   * The primary template is the empty-pack base case (and also matches a non-TypePack list
   * argument), yielding `false`.
   *
   * @tparam T Type to look for.
   * @tparam Ts In practice a single `TypePack<...>` to search.
   */
  template <typename T, typename... Ts> struct HasType {
    /// @brief `false`: `T` is not in an empty pack.
    static constexpr bool value = false;
  };

  /**
   * @brief HasType recursive case: checks the head `U`, then the tail.
   * @tparam T Type to look for.
   * @tparam U Head of the pack.
   * @tparam Ts Remaining types of the pack.
   */
  template <typename T, typename U, typename... Ts> struct HasType<T, TypePack<U, Ts...>> {
    /// @brief `true` if `T` is `U` or occurs in `TypePack<Ts...>`.
    static constexpr bool value = (std::is_same_v<T, U> || HasType<T, TypePack<Ts...>>::value);
  };

  /**
   * @brief First type of a TypePack, as `type`.
   *
   * The primary template (an empty pack or a non-TypePack argument) has no `type` member.
   *
   * @tparam T In practice a `TypePack<...>`.
   */
  template <typename T> struct GetFirst {};

  /**
   * @brief GetFirst for a non-empty pack.
   * @tparam T Head of the pack.
   * @tparam Ts Remaining types of the pack.
   */
  template <typename T, typename... Ts> struct GetFirst<TypePack<T, Ts...>> {
    /// @brief The head of the pack, `T`.
    using type = T;
  };

  /**
   * @brief TypePack with its first type dropped, as `type`.
   *
   * The primary template (an empty pack or a non-TypePack argument) has no `type` member.
   *
   * @tparam T In practice a `TypePack<...>`.
   */
  template <typename T> struct RemoveFirst {};

  /**
   * @brief RemoveFirst for a non-empty pack.
   * @tparam T Head of the pack, dropped.
   * @tparam Ts Remaining types of the pack.
   */
  template <typename T, typename... Ts> struct RemoveFirst<TypePack<T, Ts...>> {
    /// @brief The tail, `TypePack<Ts...>`.
    using type = TypePack<Ts...>;
  };

  /**
   * @brief TypePack with its first `INDEX` types dropped, as `type`.
   *
   * The primary template has no `type` member. It is reached when the list argument is not a
   * TypePack or the recursion runs into `TypePack<>`: both specializations need a non-empty
   * pack, so `INDEX` must be strictly less than the pack size and the result is never empty.
   *
   * @tparam INDEX Number of leading types to drop.
   * @tparam T In practice a `TypePack<...>`.
   * @tparam Ts Unused by the specializations; present only in the primary template.
   */
  template <size_t INDEX, typename T, typename... Ts> struct RemoveFirstN {};
  /**
   * @brief RemoveFirstN recursive case: drops the head and recurses with `INDEX - 1`.
   * @tparam INDEX Number of leading types still to drop (non-zero).
   * @tparam T Head of the pack, dropped.
   * @tparam Ts Remaining types of the pack.
   */
  template <size_t INDEX, typename T, typename... Ts>
  struct RemoveFirstN<INDEX, TypePack<T, Ts...>> {
    /// @brief `TypePack<Ts...>` with its first `INDEX - 1` types dropped.
    using type = typename RemoveFirstN<INDEX - 1, TypePack<Ts...>>::type;
  };
  /**
   * @brief RemoveFirstN base case: nothing left to drop.
   * @tparam T Head of the pack.
   * @tparam Ts Remaining types of the pack.
   */
  template <typename T, typename... Ts> struct RemoveFirstN<0, TypePack<T, Ts...>> {
    /// @brief The pack unchanged, `TypePack<T, Ts...>`.
    using type = TypePack<T, Ts...>;
  };

  /**
   * @brief TypePack with a type prepended, as `type`.
   *
   * Prepending `void` is a no-op. The primary template (a list argument that is not a
   * TypePack) has no `type` member.
   *
   * @tparam Ts In practice the type to prepend followed by a `TypePack<...>`.
   */
  template <typename... Ts> struct Prepend {};
  /**
   * @brief Prepend for a non-`void` type.
   * @tparam T Type to prepend.
   * @tparam Ts Types of the existing pack.
   */
  template <typename T, typename... Ts> struct Prepend<T, TypePack<Ts...>> {
    /// @brief `TypePack<T, Ts...>`.
    using type = TypePack<T, Ts...>;
  };
  /**
   * @brief Prepend of `void`: leaves the pack unchanged.
   * @tparam Ts Types of the existing pack.
   */
  template <typename... Ts> struct Prepend<void, TypePack<Ts...>> {
    /// @brief The pack unchanged, `TypePack<Ts...>`.
    using type = TypePack<Ts...>;
  };

  /**
   * @brief TypePack of the first `INDEX` types of a pack, as `type`.
   *
   * The primary template has no `type` member. It is reached when the list argument is not a
   * TypePack or the recursion runs into `TypePack<>`, so `INDEX` must be in
   * `[1, pack size]`; `INDEX == 0` recurses with a wrapped-around index and also fails.
   *
   * @tparam INDEX Number of leading types to keep.
   * @tparam T In practice a `TypePack<...>`.
   * @tparam Ts Unused by the specializations; present only in the primary template.
   */
  template <size_t INDEX, typename T, typename... Ts> struct TakeFirstN {};
  /**
   * @brief TakeFirstN recursive case: keeps the head and takes `INDEX - 1` from the tail.
   * @tparam INDEX Number of leading types still to keep (greater than one).
   * @tparam T Head of the pack, kept.
   * @tparam Ts Remaining types of the pack.
   */
  template <size_t INDEX, typename T, typename... Ts> struct TakeFirstN<INDEX, TypePack<T, Ts...>> {
    /// @brief `T` prepended to the first `INDEX - 1` types of `TypePack<Ts...>`.
    using type = typename Prepend<T, typename TakeFirstN<INDEX - 1, TypePack<Ts...>>::type>::type;
  };
  /**
   * @brief TakeFirstN base case: keeps only the head.
   * @tparam T Head of the pack, kept.
   * @tparam Ts Remaining types of the pack, dropped.
   */
  template <typename T, typename... Ts> struct TakeFirstN<1, TypePack<T, Ts...>> {
    /// @brief `TypePack<T>`.
    using type = TypePack<T>;
  };

  /**
   * @brief TypePack with the template `M` applied to each type, as `type`.
   *
   * `MapType<M, TypePack<A, B>>::type` is `TypePack<M<A>, M<B>>`. Declared only: there is no
   * specialization for `TypePack<>`, so mapping an empty pack is an incomplete-type error.
   *
   * @tparam M Single-parameter class (or alias) template to apply.
   * @tparam Ts In practice a single non-empty `TypePack<...>`.
   */
  template <template <typename> class M, typename... Ts> struct MapType;
  /**
   * @brief MapType base case: a single-type pack.
   * @tparam M Template to apply.
   * @tparam T The only type of the pack.
   */
  template <template <typename> class M, typename T> struct MapType<M, TypePack<T>> {
    /// @brief `TypePack<M<T>>`.
    using type = TypePack<M<T>>;
  };
  /**
   * @brief MapType recursive case: maps the head, then the tail.
   * @tparam M Template to apply.
   * @tparam T Head of the pack.
   * @tparam Ts Remaining types of the pack (non-empty; the single-type case is more specialized).
   */
  template <template <typename> class M, typename T, typename... Ts>
  struct MapType<M, TypePack<T, Ts...>> {
    /// @brief `M<T>` prepended to the mapping of `TypePack<Ts...>`.
    using type = typename Prepend<M<T>, typename MapType<M, TypePack<Ts...>>::type>::type;
  };

  /**
   * @brief Returns whether every type in a TypePack derives from (or is) `Base`.
   *
   * Declared only; calls resolve to the more specialized empty and non-empty overloads below.
   * Call as `all_inherit_from<Base>(TypePack<Ts...>())`.
   *
   * @tparam Base Required base class.
   * @tparam Ts Types to test.
   * @param types Tag value selecting the pack (ignored).
   * @return `true` if `std::is_base_of_v<Base, T>` holds for every `T` in `Ts`.
   * @see https://en.cppreference.com/w/cpp/types/is_base_of
   */
  template <typename Base, typename... Ts>
  inline constexpr bool all_inherit_from(TypePack<Ts...> types);
  /**
   * @brief Returns `true`: the empty pack trivially satisfies all_inherit_from().
   * @tparam Base Required base class.
   * @param types Empty tag value (ignored).
   * @return `true`.
   */
  template <typename Base>
  inline constexpr bool all_inherit_from([[maybe_unused]] TypePack<> types) {
    return true;
  }
  /**
   * @brief Returns whether the head and every type of the tail derive from `Base`.
   * @tparam Base Required base class.
   * @tparam T Head of the pack.
   * @tparam Ts Remaining types of the pack.
   * @param types Tag value selecting the pack (ignored).
   * @return `std::is_base_of_v<Base, T> && all_inherit_from<Base>(TypePack<Ts...>())`.
   */
  template <typename Base, typename T, typename... Ts>
  inline constexpr bool all_inherit_from([[maybe_unused]] TypePack<T, Ts...> types) {
    return std::is_base_of_v<Base, T> && all_inherit_from<Base>(TypePack<Ts...>());
  }

  /**
   * @brief Calls `func.template operator()<T>()` for each type `T` of a TypePack, in order.
   *
   * `F` must have a templated call operator taking no arguments, e.g. a C++20 lambda
   * `[&]<typename T>() { ... }`. Declared only; calls resolve to the overloads below.
   * @note `func` is taken by value and copied into each recursive call, so state changed
   * inside it is not visible to the caller; capture by reference to accumulate results.
   *
   * @tparam F Callable type with a templated `operator()`.
   * @tparam Ts Types to visit.
   * @param func Callable invoked once per type.
   * @param types Tag value selecting the pack (ignored).
   */
  template <typename F, typename... Ts> void for_each_type(F func, TypePack<Ts...> types);
  /**
   * @brief Calls `func` for the head `T`, then recurses on the tail.
   * @tparam F Callable type with a templated `operator()`.
   * @tparam T Head of the pack.
   * @tparam Ts Remaining types of the pack.
   * @param func Callable invoked as `func.template operator()<T>()`.
   * @param types Tag value selecting the pack (ignored).
   */
  template <typename F, typename T, typename... Ts>
  void for_each_type(F func, [[maybe_unused]] TypePack<T, Ts...> types) {
    func.template operator()<T>();
    for_each_type(func, TypePack<Ts...>());
  }
  /**
   * @brief Does nothing: the end of the for_each_type() recursion.
   * @tparam F Callable type.
   * @param func Callable (ignored).
   * @param types Empty tag value (ignored).
   */
  template <typename F> void for_each_type(F func, [[maybe_unused]] TypePack<> types) {}

} // namespace specula

#endif // SPECULA_UTIL_CONTAINERS_TYPE_PACK_HPP
