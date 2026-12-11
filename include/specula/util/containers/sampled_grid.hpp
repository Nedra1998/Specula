/**
 * @file
 * @brief `SampledGrid`: a 3D grid of samples over @f$[0,1]^3@f$ with trilinear lookup, plus its
 * `fmt` formatter.
 *
 * Used for gridded volumetric data such as medium densities.
 */

#ifndef SPECULA_UTIL_CONTAINERS_SAMPLED_GRID_HPP
#define SPECULA_UTIL_CONTAINERS_SAMPLED_GRID_HPP

// IWYU pragma: private, include "specula/util/containers.hpp"

#include <cstddef>

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/check.hpp"
#include "specula/util/pstd.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  /**
   * @brief Regular `nx` by `ny` by `nz` grid of samples of `T` covering the unit cube.
   *
   * Samples are cell-centred: sample @f$(i, j, k)@f$ sits at
   * @f$\left(\frac{i + 1/2}{n_x}, \frac{j + 1/2}{n_y}, \frac{k + 1/2}{n_z}\right)@f$, and is
   * stored at index @f$(k\,n_y + j)\,n_x + i@f$ (`x` varies fastest). Lookups at continuous
   * points reconstruct the function by trilinear interpolation, treating samples outside the
   * grid as `T{}`. An optional `convert` functor maps each stored sample to the value that is
   * interpolated, so one grid can be read as different quantities.
   *
   * @tparam T Sample type; must be default-constructible, and the non-converting lookups need
   * `lerp(Float, T, T)`.
   */
  template <typename T> class SampledGrid {
  public:
    /// @brief Const iterator over the samples in storage order.
    using const_iterator = typename pstd::vector<T>::const_iterator;

    /// @brief Constructs an empty 0 by 0 by 0 grid.
    SampledGrid() = default;
    /**
     * @brief Constructs an empty 0 by 0 by 0 grid whose storage uses `alloc`.
     * @param alloc Allocator used for the sample storage.
     */
    SampledGrid(Allocator alloc) : values(alloc) {}
    /**
     * @brief Constructs an `nx` by `ny` by `nz` grid by copying the samples in `v`.
     * @param v Samples in storage order (`x` fastest, then `y`, then `z`).
     * @param nx Number of samples along `x`.
     * @param ny Number of samples along `y`.
     * @param nz Number of samples along `z`.
     * @param alloc Allocator used for the sample storage.
     * @pre `v.size() == nx * ny * nz`, checked with `ASSERT_EQ`.
     */
    SampledGrid(pstd::span<const T> v, int nx, int ny, int nz, Allocator alloc)
        : values(v.begin(), v.end(), alloc), nx(nx), ny(ny), nz(nz) {
      ASSERT_EQ(nx * ny * nz, values.size());
    }

    /**
     * @brief Returns the size of the sample storage in bytes.
     * @return `sizeof(T)` times the number of samples.
     */
    SPECULA_CPU_GPU [[nodiscard]] size_t bytes_allocated() const {
      return values.size() * sizeof(T);
    }
    /**
     * @brief Returns the number of samples along `x`.
     * @return `nx`.
     */
    SPECULA_CPU_GPU [[nodiscard]] int xsize() const { return nx; }
    /**
     * @brief Returns the number of samples along `y`.
     * @return `ny`.
     */
    SPECULA_CPU_GPU [[nodiscard]] int ysize() const { return ny; }
    /**
     * @brief Returns the number of samples along `z`.
     * @return `nz`.
     */
    SPECULA_CPU_GPU [[nodiscard]] int zsize() const { return nz; }

    /**
     * @brief Returns an iterator to the first sample in storage order.
     * @return Iterator to the first sample.
     */
    const_iterator begin() const { return values.begin(); }
    /**
     * @brief Returns an iterator past the last sample.
     * @return Iterator past the last sample.
     */
    const_iterator end() const { return values.end(); }

    /**
     * @brief Trilinearly interpolates the converted samples at the continuous point `p`.
     *
     * `p` is mapped to sample space with @f$p_s = (p_x n_x, p_y n_y, p_z n_z) - \frac{1}{2}@f$,
     * which places sample @f$i@f$ at @f$p_s = i@f$. With @f$i_0 = \lfloor p_s \rfloor@f$ and
     * @f$d = p_s - i_0@f$, the eight samples at @f$i_0 + \{0,1\}^3@f$ are converted and blended
     * with `lerp` along `x`, then `y`, then `z`. Corners outside the grid contribute
     * `convert(T{})`, so within half a cell of the boundary the result fades towards that value
     * rather than clamping to the edge sample.
     *
     * @tparam F Callable taking a `T` and returning a type that supports `lerp(Float, U, U)`.
     * @param p Lookup point; the grid covers @f$[0,1]^3@f$.
     * @param convert Functor applied to each of the eight corner samples before interpolation.
     * @return The interpolated converted value.
     */
    template <typename F> SPECULA_CPU_GPU auto lookup(Point3f p, F convert) const {
      Point3f p_samples(p.x * nx - 0.5f, p.y * ny - 0.5f, p.z * nz - 0.5f);
      auto pi = (Point3i)floor(p_samples);
      Vector3f d = p_samples - (Point3f)pi;

      auto d00 = lerp(d.x, lookup(pi, convert), lookup(pi + Vector3i(1, 0, 0), convert));
      auto d10 = lerp(d.x, lookup(pi + Vector3i(0, 1, 0), convert),
                      lookup(pi + Vector3i(1, 1, 0), convert));
      auto d01 = lerp(d.x, lookup(pi + Vector3i(0, 0, 1), convert),
                      lookup(pi + Vector3i(1, 0, 1), convert));
      auto d11 = lerp(d.x, lookup(pi + Vector3i(0, 1, 1), convert),
                      lookup(pi + Vector3i(1, 1, 1), convert));

      return lerp(d.z, lerp(d.y, d00, d10), lerp(d.y, d01, d11));
    }

    /**
     * @brief Trilinearly interpolates the samples at the continuous point `p`.
     *
     * Same mapping and interpolation as the converting overload, with the samples used as-is
     * and out-of-grid corners contributing `T{}`.
     *
     * @param p Lookup point; the grid covers @f$[0,1]^3@f$.
     * @return The interpolated value.
     */
    SPECULA_CPU_GPU T lookup(Point3f p) const {
      Point3f p_samples(p.x * nx - 0.5f, p.y * ny - 0.5f, p.z * nz - 0.5f);
      auto pi = (Point3i)floor(p_samples);
      Vector3f d = p_samples - (Point3f)pi;

      auto d00 = lerp(d.x, lookup(pi), lookup(pi + Vector3i(1, 0, 0)));
      auto d10 = lerp(d.x, lookup(pi + Vector3i(0, 1, 0)), lookup(pi + Vector3i(1, 1, 0)));
      auto d01 = lerp(d.x, lookup(pi + Vector3i(0, 0, 1)), lookup(pi + Vector3i(1, 0, 1)));
      auto d11 = lerp(d.x, lookup(pi + Vector3i(0, 1, 1)), lookup(pi + Vector3i(1, 1, 1)));

      return lerp(d.z, lerp(d.y, d00, d10), lerp(d.y, d01, d11));
    }

    /**
     * @brief Returns the converted sample at integer index `p`, or `convert(T{})` outside the
     * grid.
     * @tparam F Callable taking a `T`.
     * @param p Sample index; valid indices lie in `[(0, 0, 0), (nx, ny, nz))`.
     * @param convert Functor applied to the sample.
     * @return `convert` of the sample, or of `T{}` when `p` is out of range.
     */
    template <typename F> SPECULA_CPU_GPU auto lookup(const Point3i &p, F convert) const {
      Bounds3i sample_bounds(Point3i(0, 0, 0), Point3i(nx, ny, nz));
      if (!inside_exclusive(p, sample_bounds)) {
        return convert(T{});
      }
      return convert(values[(p.z * ny + p.y) * nx + p.x]);
    }

    /**
     * @brief Returns the sample at integer index `p`, or `T{}` outside the grid.
     * @param p Sample index; valid indices lie in `[(0, 0, 0), (nx, ny, nz))`.
     * @return The sample, or `T{}` when `p` is out of range.
     */
    SPECULA_CPU_GPU T lookup(const Point3i &p) const {
      Bounds3i sample_bounds(Point3i(0, 0, 0), Point3i(nx, ny, nz));
      if (!inside_exclusive(p, sample_bounds)) {
        return T{};
      }
      return values[(p.z * ny + p.y) * nx + p.x];
    }

    /**
     * @brief Returns the largest converted sample that can influence a lookup inside `bounds`.
     *
     * The corners of `bounds` are mapped to sample space as in `lookup()`; the inclusive index
     * range from @f$\max(\lfloor p_{s,\min} \rfloor, 0)@f$ to
     * @f$\min(\lfloor p_{s,\max} \rfloor + 1, n - 1)@f$ covers every in-grid sample used by
     * trilinear interpolation anywhere in `bounds`, and the maximum of `convert` over it is
     * returned. Since interpolation is a convex combination, this bounds `lookup(p, convert)`
     * from above for `p` in `bounds`, e.g. a majorant for a density grid, provided the
     * converted values are non-negative (out-of-grid corners contribute `convert(T{})`, which
     * is not included).
     * @note If `bounds` does not overlap the grid the range is empty and the result is the
     * converted sample at the clamped lower corner (or `convert(T{})` if that is out of range).
     *
     * @tparam F Callable taking a `T` and returning a type ordered by `std::max`.
     * @param bounds Region of @f$[0,1]^3@f$ to bound.
     * @param convert Functor applied to each sample.
     * @return The maximum converted sample over the covered index range.
     */
    template <typename F> auto max_value(const Bounds3f &bounds, F convert) const {
      Point3f ps[2] = {
          Point3f(bounds.p_min.x * nx - 0.5f, bounds.p_min.y * ny - 0.5f,
                  bounds.p_min.z * nz - 0.5f),
          Point3f(bounds.p_max.x * nx - 0.5f, bounds.p_max.y * ny - 0.5f,
                  bounds.p_max.z * nz - 0.5f),
      };

      Point3i pi[2] = {
          max(Point3i(floor(ps[0])), Point3i(0, 0, 0)),
          min(Point3i(floor(ps[1])) + Vector3i(1, 1, 1), Point3i(nx - 1, ny - 1, nz - 1)),
      };

      auto max_value = lookup(Point3i(pi[0]), convert);
      for (int z = pi[0].z; z <= pi[1].z; ++z) {
        for (int y = pi[0].y; y <= pi[1].y; ++y) {
          for (int x = pi[0].x; x <= pi[1].x; ++x) {
            max_value = std::max(max_value, lookup(Point3i(x, y, z), convert));
          }
        }
      }

      return max_value;
    }

    /**
     * @brief Returns the largest sample that can influence a lookup inside `bounds`.
     *
     * Same as the converting overload with the identity conversion.
     *
     * @param bounds Region of @f$[0,1]^3@f$ to bound.
     * @return The maximum sample over the covered index range.
     */
    T max_value(const Bounds3f &bounds) const {
      return max_value(bounds, [](T value) { return value; });
    }

  private:
    pstd::vector<T> values;
    int nx{}, ny{}, nz{};

    friend struct fmt::formatter<SampledGrid<T>>;
  };
} // namespace specula

/**
 * @brief Formats a `SampledGrid<T>` as `[ SampledGrid nx=<nx> ny=<ny> nz=<nz> values=<values>]`.
 *
 * The samples are printed with the `pstd::vector` formatter, so `T` needs a `fmt::formatter`.
 * Format specs are not supported.
 *
 * @tparam T Sample type.
 */
template <typename T> struct fmt::formatter<specula::SampledGrid<T>> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  /**
   * @brief Writes the grid dimensions and all samples in storage order.
   * @tparam FormatContext `fmt` format context type.
   * @param v Grid to format.
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  auto format(const specula::SampledGrid<T> &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ SampledGrid nx={} ny={} nz={} values={}]", v.nx, v.ny, v.nz,
                     v.values);
  }
};

#endif // SPECULA_UTIL_CONTAINERS_SAMPLED_GRID_HPP
