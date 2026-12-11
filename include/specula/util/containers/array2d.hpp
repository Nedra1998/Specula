/**
 * @file
 * @brief `Array2D`: a dense 2D array indexed over an integer `Bounds2i`, plus its `fmt`
 * formatter.
 *
 * Used for image sampling distributions,
 * summed-area tables and tabulated 2D functions.
 */

#ifndef SPECULA_UTIL_CONTAINERS_ARRAY2D_HPP
#define SPECULA_UTIL_CONTAINERS_ARRAY2D_HPP

// IWYU pragma: private, include "specula/util/containers.hpp"

#include <iterator>
#include <type_traits>

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/pstd.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  /**
   * @brief Dense 2D array of `T` whose indices span an arbitrary integer rectangle `extent`.
   *
   * Elements are stored contiguously in row-major order (`x` varies fastest): the element at
   * point @f$(x, y)@f$ lives at offset
   * @f$(x - x_\mathrm{min}) + (x_\mathrm{max} - x_\mathrm{min})(y - y_\mathrm{min})@f$. The
   * extent need not start at the origin, so an array can be indexed directly with pixel
   * coordinates of a sub-window. Storage comes from a polymorphic allocator; the array is
   * movable but not copy-assignable.
   *
   * @tparam T Element type; must be default-constructible.
   */
  template <typename T> class Array2D {
  public:
    /// @brief Element type.
    using value_type = T;
    /// @brief Mutable iterator (a raw pointer into the row-major storage).
    using iterator = value_type *;
    /// @brief Const iterator (a raw pointer into the row-major storage).
    using const_iterator = const value_type *;
    /// @brief Polymorphic allocator used for the element storage (same type as `Allocator`).
    using allocator_type = pstd::pmr::polymorphic_allocator<std::byte>;

    /**
     * @brief Constructs an empty array with extent `[(0, 0), (0, 0))`.
     * @param allocator Allocator used for the storage.
     */
    Array2D(allocator_type allocator = {}) : Array2D({{0, 0}, {0, 0}}, allocator) {}
    /**
     * @brief Constructs an array over `extent` with every element value-initialized.
     * @param extent Index rectangle; `p_max` is exclusive.
     * @param allocator Allocator used for the storage.
     */
    Array2D(Bounds2i extent, Allocator allocator = {}) : extent(extent), allocator(allocator) {
      int n = extent.area();
      values = allocator.allocate_object<T>(n);
      for (int i = 0; i < n; ++i) {
        allocator.construct(values + i);
      }
    }

    /**
     * @brief Constructs an array over `extent` with every element set to `def`.
     *
     * Elements are default-constructed first and then copy-assigned from `def`.
     *
     * @param extent Index rectangle; `p_max` is exclusive.
     * @param def Value assigned to every element.
     * @param allocator Allocator used for the storage.
     */
    Array2D(Bounds2i extent, T def, allocator_type allocator = {}) : Array2D(extent, allocator) {
      std::fill(begin(), end(), def);
    }

    /**
     * @brief Constructs an `nx` by `ny` array at the origin and copies `[first, last)` into it
     * in row-major order.
     *
     * Elements past the end of the source range keep their default value.
     *
     * @tparam InputIt Input iterator type of the source range; integral types are excluded so
     * that `(nx, ny, ...)` calls do not select this overload.
     * @param first Start of the source range.
     * @param last End (exclusive) of the source range.
     * @param nx Number of columns.
     * @param ny Number of rows.
     * @param allocator Allocator used for the storage.
     * @pre `std::distance(first, last) <= nx * ny`; it is not checked.
     */
    template <typename InputIt>
    Array2D(InputIt first, InputIt last, int nx, int ny, allocator_type allocator = {})
      requires(!std::is_integral_v<InputIt> &&
               std::is_base_of_v<std::input_iterator_tag,
                                 typename std::iterator_traits<InputIt>::iterator_category>)
        : Array2D({{0, 0}, {nx, ny}}, allocator) {
      std::copy(first, last, begin());
    }

    /**
     * @brief Constructs an `nx` by `ny` array over `[(0, 0), (nx, ny))`, value-initialized.
     * @param nx Number of columns.
     * @param ny Number of rows.
     * @param allocator Allocator used for the storage.
     */
    Array2D(int nx, int ny, allocator_type allocator = {})
        : Array2D({{0, 0}, {nx, ny}}, allocator) {}
    /**
     * @brief Constructs an `nx` by `ny` array over `[(0, 0), (nx, ny))` filled with `def`.
     * @param nx Number of columns.
     * @param ny Number of rows.
     * @param def Value assigned to every element.
     * @param allocator Allocator used for the storage.
     */
    Array2D(int nx, int ny, T def, allocator_type allocator = {})
        : Array2D({{0, 0}, {nx, ny}}, def, allocator) {}
    /**
     * @brief Copies the elements of `a` into new storage from `allocator`.
     * @note The copy's extent is `[(0, 0), (a.xsize(), a.ysize()))`: the origin of `a`'s extent
     * is not preserved.
     *
     * @param a Array to copy from.
     * @param allocator Allocator used for the new storage (not `a`'s allocator).
     */
    Array2D(const Array2D &a, allocator_type allocator = {})
        : Array2D(a.begin(), a.end(), a.xsize(), a.ysize(), allocator) {}

    /**
     * @brief Moves `a` into an array that uses `allocator`.
     *
     * If `allocator` equals `a`'s allocator, the storage is stolen and `a` is left empty.
     * Otherwise new storage is allocated and the elements are copied; `a` is left unchanged.
     * @todo In the different-allocator branch, `std::copy` assigns into raw, unconstructed
     * storage (UB for non-trivial `T`), and `noexcept` is declared even though that branch
     * allocates.
     *
     * @param a Array to move from.
     * @param allocator Allocator for this array.
     */
    Array2D(Array2D &&a, allocator_type allocator = {}) noexcept
        : extent(a.extent), allocator(allocator) {
      if (allocator == a.allocator) {
        values = a.values;
        a.extent = Bounds2i({0, 0}, {0, 0});
        a.values = nullptr;
      } else {
        values = allocator.allocate_object<T>(extent.area());
        std::copy(a.begin(), a.end(), begin());
      }
    }

    /// @brief Destroys every element and returns the storage to the allocator.
    ~Array2D() {
      int n = extent.area();
      for (int i = 0; i < n; ++i) {
        allocator.destroy(values + i);
      }
      allocator.deallocate_object(values, n);
    }

    /**
     * @brief Copy assignment is deleted.
     * @param a Array that would be copied from.
     */
    Array2D &operator=(const Array2D &a) = delete;
    /**
     * @brief Move-assigns from `other`.
     *
     * With equal allocators the extents and storage are swapped, so `other` receives this
     * array's old contents. Otherwise the elements of `other` are copy-constructed into this
     * array's storage (reusing it when the extents match, reallocating otherwise) and `other`
     * is left unchanged.
     * @todo When allocators differ and extents differ, `extent` is never updated to
     * `other.extent`, so `size()`, indexing and the destructor use the old extent with the new
     * storage (inherited from pbrt-v4). Elements are copied rather than moved, and `noexcept`
     * is declared even though the reallocating branch allocates.
     *
     * @param other Array to move from.
     * @return Reference to `*this`.
     */
    Array2D &operator=(Array2D &&other) noexcept {
      if (allocator == other.allocator) {
        pstd::swap(extent, other.extent);
        pstd::swap(values, other.values);
      } else if (extent == other.extent) {
        int n = extent.area();
        for (int i = 0; i < n; ++i) {
          allocator.destroy(values + i);
          allocator.construct(values + i, other.values[i]);
        }
        extent = other.extent;
      } else {
        int n = extent.area();
        for (int i = 0; i < n; ++i) {
          allocator.destroy(values + i);
        }
        allocator.deallocate_object(values, n);

        int no = other.extent.area();
        values = allocator.allocate_object<T>(no);
        for (int i = 0; i < no; ++i) {
          allocator.construct(values + i, other.values[i]);
        }
      }

      return *this;
    }

    /**
     * @brief Returns the element at point `p`.
     * @param p Point in extent coordinates (not offset from the origin of the extent).
     * @return Reference to the element.
     * @pre `p` lies inside `extent` (`p_max` exclusive); checked only with `DASSERT`.
     */
    SPECULA_CPU_GPU T &operator[](Point2i p) {
      DASSERT(inside_exclusive(p, extent));
      p.x -= extent.p_min.x;
      p.y -= extent.p_min.y;
      return values[p.x + (extent.p_max.x - extent.p_min.x) * p.y];
    }

    /**
     * @brief Returns the element at point `p`.
     * @param p Point in extent coordinates (not offset from the origin of the extent).
     * @return Const reference to the element.
     * @pre `p` lies inside `extent` (`p_max` exclusive); checked only with `DASSERT`.
     */
    SPECULA_CPU_GPU const T &operator[](Point2i p) const {
      DASSERT(inside_exclusive(p, extent));
      p.x -= extent.p_min.x;
      p.y -= extent.p_min.y;
      return values[p.x + (extent.p_max.x - extent.p_min.x) * p.y];
    }

    /**
     * @brief Returns the element at `(x, y)`; same as `(*this)[{x, y}]`.
     * @param x Column, in extent coordinates.
     * @param y Row, in extent coordinates.
     * @return Reference to the element.
     * @pre `(x, y)` lies inside `extent`; checked only with `DASSERT`.
     */
    SPECULA_CPU_GPU T &operator()(int x, int y) { return (*this)[{x, y}]; }

    /**
     * @brief Returns the element at `(x, y)`; same as `(*this)[{x, y}]`.
     * @param x Column, in extent coordinates.
     * @param y Row, in extent coordinates.
     * @return Const reference to the element.
     * @pre `(x, y)` lies inside `extent`; checked only with `DASSERT`.
     */
    SPECULA_CPU_GPU const T &operator()(int x, int y) const { return (*this)[{x, y}]; }

    /**
     * @brief Returns the number of elements.
     * @return `xsize() * ysize()`.
     */
    SPECULA_CPU_GPU [[nodiscard]] int size() const { return extent.area(); }
    /**
     * @brief Returns the number of columns.
     * @return Width of the extent.
     */
    SPECULA_CPU_GPU [[nodiscard]] int xsize() const { return extent.p_max.x - extent.p_min.x; }
    /**
     * @brief Returns the number of rows.
     * @return Height of the extent.
     */
    SPECULA_CPU_GPU [[nodiscard]] int ysize() const { return extent.p_max.y - extent.p_min.y; }

    /**
     * @brief Returns an iterator to the first element in row-major order.
     * @return Pointer to the first element.
     */
    SPECULA_CPU_GPU iterator begin() { return values; }
    /**
     * @brief Returns an iterator to the first element in row-major order.
     * @return Const pointer to the first element.
     */
    SPECULA_CPU_GPU const_iterator begin() const { return values; }
    /**
     * @brief Returns an iterator past the last element.
     * @return Pointer past the last element.
     */
    SPECULA_CPU_GPU iterator end() { return begin() + size(); }
    /**
     * @brief Returns an iterator past the last element.
     * @return Const pointer past the last element.
     */
    SPECULA_CPU_GPU const_iterator end() const { return begin() + size(); }

    /**
     * @brief Implicitly views the elements as a flat row-major span.
     * @return Mutable span over all `size()` elements.
     */
    SPECULA_CPU_GPU operator pstd::span<T>() { return pstd::span<T>(values, size()); }
    /**
     * @brief Implicitly views the elements as a flat row-major span.
     * @return Const span over all `size()` elements.
     */
    SPECULA_CPU_GPU operator pstd::span<const T>() const {
      return pstd::span<const T>(values, size());
    }

  private:
    Bounds2i extent;
    Allocator allocator;
    T *values;

    friend struct fmt::formatter<Array2D<T>>;
  };
} // namespace specula

/**
 * @brief Formats an `Array2D<T>` as its extent followed by its values, one bracketed list per
 * row: `[ Array2D extent=<extent> values=[[ a, b ], [ c, d ] ]`.
 *
 * Requires a `fmt::formatter<T>`. Format specs are not supported.
 * @todo The leading `[ Array2D` bracket is never closed; the final `]` closes `values=[`.
 *
 * @tparam T Element type.
 */
template <typename T> struct fmt::formatter<specula::Array2D<T>> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  /**
   * @brief Writes the extent and the values row by row (increasing `y`).
   * @tparam FormatContext `fmt` format context type.
   * @param v Array to format.
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  auto format(const specula::Array2D<T> &v, FormatContext &ctx) const {
    format_to(ctx.out(), "[ Array2D extent={} values=[", v.extent);
    for (int y = v.extent.p_min.y; y < v.extent.p_max.y; ++y) {
      format_to(ctx.out(), "[ ");
      for (int x = v.extent.p_min.x; x < v.extent.p_max.x; ++x) {
        format_to(ctx.out(), "{}{}", v(x, y), x < v.extent.p_max.x - 1 ? ", " : " ");
      }
      format_to(ctx.out(), "{}", y < v.extent.p_max.y - 1 ? "], " : "] ");
    }
    return format_to(ctx.out(), "]");
  }
};

#endif // SPECULA_UTIL_CONTAINERS_ARRAY2D_HPP
