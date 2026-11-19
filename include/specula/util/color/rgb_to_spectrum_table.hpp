/**
 * @file
 * @brief Precomputed RGB-to-spectrum coefficient tables for the supported color spaces, plus
 * their `fmt` formatter.
 *
 * Part of `specula/util/color.hpp`. Port of pbrt-v4's `RGBToSpectrumTable` (pbrt-v4 section
 * 4.6.6, after Jakob & Hanika 2019, "A Low-Dimensional Function Space for Efficient Spectral
 * Upsampling"). The tables are generated at build time by `tools/rgb2spec.cpp` (one per gamut,
 * at resolution 64) and map an RGB color to the coefficients of an
 * @ref specula::RgbSigmoidPolynomial whose spectrum reproduces that color.
 */

#ifndef SPECULA_UTIL_COLOR_RGB_TO_SPECTRUM_TABLE_HPP
#define SPECULA_UTIL_COLOR_RGB_TO_SPECTRUM_TABLE_HPP

// IWYU pragma: private, include "specula/util/color.hpp"

#include <cstddef>

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/color/rgb.hpp"
#include "specula/util/color/rgb_sigmoid_polynomial.hpp"

namespace specula {
  /**
   * @brief Number of table samples along each axis of a @ref specula::RgbToSpectrumTable.
   * @note Must match the resolution passed to `tool-rgb2spec` in `src/CMakeLists.txt` and the
   * hard-coded `[64]` scale-array declarations in `rgb_to_spectrum_table.cpp`; the generated
   * `*_TO_SPECTRUM_TABLE_RES` constants are declared but never checked against it.
   */
  inline constexpr size_t RGB_TO_SPECTRUM_TABLE_RES = 64;

  /**
   * @brief Lookup table from an in-gamut RGB color to @ref RgbSigmoidPolynomial coefficients.
   *
   * Fitting the sigmoid polynomial to an RGB color is a nonlinear optimisation, too slow to do
   * per lookup, so the coefficients are precomputed offline on a 3D grid and interpolated. The
   * table is parameterised by the largest RGB component and the ratios of the other two to it:
   * for @f$ (r, g, b) @f$ with maximum component index @f$ m @f$,
   * @f[ z = \mathrm{rgb}_m, \quad
   *     x = \frac{\mathrm{rgb}_{(m+1) \bmod 3}}{z} (\mathrm{RES} - 1), \quad
   *     y = \frac{\mathrm{rgb}_{(m+2) \bmod 3}}{z} (\mathrm{RES} - 1). @f]
   * There is one sub-table per choice of @f$ m @f$, so `coeffs` has layout
   * `[m][z][y][x][coefficient]`, with coefficients stored in the order @f$ c_0, c_1, c_2 @f$.
   *
   * @f$ x @f$ and @f$ y @f$ are sampled uniformly. The @f$ z @f$ samples are non-uniform: the
   * node array (the generated `*_TO_SPECTRUM_TABLE_SCALE`) holds
   * @f$ z_k = \mathrm{smoothstep}(\mathrm{smoothstep}(k / (\mathrm{RES} - 1))) @f$ with
   * @f$ \mathrm{smoothstep}(t) = t^2 (3 - 2t) @f$, which concentrates samples near 0 and 1 where
   * the coefficients change fastest. Lookups locate @f$ z @f$ among the nodes by binary search
   * and trilinearly interpolate the eight surrounding coefficient triples.
   *
   * Instances do not own their arrays; the four built-in tables (@ref SRGB, @ref DCI_P3,
   * @ref REC_2020, @ref ACES2065_1) point at static generated data and are created by @ref init.
   */
  class RgbToSpectrumTable {
  public:
    /// @brief Table resolution along each axis (@ref RGB_TO_SPECTRUM_TABLE_RES).
    static constexpr size_t RES = RGB_TO_SPECTRUM_TABLE_RES;

    /// @brief Coefficient storage, indexed `[max component][z][y][x][c0/c1/c2]`.
    using CoefficientArray = float[3][RGB_TO_SPECTRUM_TABLE_RES][RGB_TO_SPECTRUM_TABLE_RES]
                                  [RGB_TO_SPECTRUM_TABLE_RES][3];

    /**
     * @brief Constructs a table view over existing node and coefficient arrays.
     * @param z_nodes `RES` increasing sample positions along @f$ z @f$ in @f$ [0, 1] @f$; not
     * owned, must outlive the table.
     * @param coeffs Coefficient grid; not owned, must outlive the table.
     */
    RgbToSpectrumTable(const float *z_nodes, const CoefficientArray *coeffs)
        : z_nodes(z_nodes), coeffs(coeffs) {}

    /**
     * @brief Returns sigmoid-polynomial coefficients whose spectrum matches `rgb`.
     *
     * Greys (@f$ r = g = b = v @f$) bypass the table and return the constant spectrum
     * @f$ (0, 0, (v - 1/2) / \sqrt{v (1 - v)}) @f$, the inverse of the sigmoid at @f$ v @f$. This
     * gives @f$ c_2 = -\infty @f$ for black and @f$ +\infty @f$ for white, which
     * @ref RgbSigmoidPolynomial evaluates to exactly 0 and 1.
     *
     * Otherwise the maximum component (ties resolved toward the later channel) gives @f$ z @f$
     * and the sub-table, and @f$ x, y @f$ are computed as described on the class. The cell is
     * @f$ x_i = \min(\lfloor x \rfloor, \mathrm{RES} - 2) @f$ (likewise @f$ y_i @f$) and, via
     * `find_interval`, the last @f$ z_i \le \mathrm{RES} - 2 @f$ with `z_nodes[z_i] < z`. The
     * fractional offsets are @f$ x - x_i @f$, @f$ y - y_i @f$ and
     * @f$ (z - z_{z_i}) / (z_{z_i + 1} - z_{z_i}) @f$, and each coefficient is trilinearly
     * interpolated from the eight corners of the cell.
     *
     * @param rgb Color in this table's RGB space.
     * @return Coefficients of the uplifted spectrum.
     * @pre Every component of `rgb` is in @f$ [0, 1] @f$ (checked with `DASSERT` only).
     */
    SPECULA_CPU_GPU RgbSigmoidPolynomial operator()(Rgb rgb) const;

    /**
     * @brief Creates the four built-in tables (@ref SRGB, @ref DCI_P3, @ref REC_2020,
     * @ref ACES2065_1).
     *
     * Called once at start-up from `specula::initialize` (CPU path). The table objects are
     * allocated with `alloc` and never freed; they reference the static generated arrays.
     *
     * @todo When `SPECULA_BUILD_GPU_RENDERER` is defined the body is empty, so all four pointers
     * stay null. pbrt instead copies the tables to device memory there.
     *
     * @param alloc Allocator used for the table objects.
     */
    static void init(Allocator alloc);

    /// @brief Table for linear sRGB (Rec. 709 primaries, D65); null until @ref init.
    static const RgbToSpectrumTable *SRGB;
    /// @brief Table for DCI-P3; null until @ref init.
    static const RgbToSpectrumTable *DCI_P3;
    /// @brief Table for Rec. 2020; null until @ref init.
    static const RgbToSpectrumTable *REC_2020;
    /// @brief Table for ACES2065-1 (AP0 primaries); null until @ref init.
    static const RgbToSpectrumTable *ACES2065_1;

  private:
    const float *z_nodes;
    const CoefficientArray *coeffs;

    friend struct fmt::formatter<RgbToSpectrumTable>;
  };
} // namespace specula

/**
 * @brief Formats an @ref specula::RgbToSpectrumTable as `[ RgbToSpectrumTable res=64 (sRGB) ]`.
 *
 * The color-space label is printed only for the four built-in tables, identified by address;
 * any other table prints just its resolution. Format specs are not supported.
 */
template <> struct fmt::formatter<specula::RgbToSpectrumTable> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }

  /**
   * @brief Writes the table resolution and, for a built-in table, its color-space name.
   * @tparam FormatContext `fmt` format context type.
   * @param v Table to format.
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  inline auto format(const specula::RgbToSpectrumTable &v, FormatContext &ctx) const {
    std::string id;
    if (&v == specula::RgbToSpectrumTable::SRGB) {
      id = "(sRGB) ";
    } else if (&v == specula::RgbToSpectrumTable::DCI_P3) {
      id = "(DCI_P3) ";
    } else if (&v == specula::RgbToSpectrumTable::REC_2020) {
      id = "(Rec2020) ";
    } else if (&v == specula::RgbToSpectrumTable::ACES2065_1) {
      id = "(ACES2065_1) ";
    }
    return format_to(ctx.out(), "[ RgbToSpectrumTable res={} {}]", specula::RgbToSpectrumTable::RES,
                     id);
  }
};

#endif // SPECULA_UTIL_COLOR_RGB_TO_SPECTRUM_TABLE_HPP
