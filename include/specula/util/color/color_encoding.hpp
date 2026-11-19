/**
 * @file
 * @brief Transfer functions between 8-bit encoded pixel values and linear values (linear, sRGB
 * and gamma encodings), plus their `fmt` formatters.
 *
 * Port of the color-encoding part of pbrt-v4's `util/color.h` / `util/color.cpp`. Image files often
 * store 8-bit values in a non-linear encoding; the renderer works in linear values. A
 * @ref specula::ColorEncoding is a tagged pointer to one of three concrete encodings and is
 * attached to 8-bit @ref specula::Image data so pixel reads and writes convert through it. The
 * free functions implement the sRGB transfer curve directly, for callers that know the encoding
 * statically. Part of `specula/util/color.hpp`.
 *
 * @see https://en.wikipedia.org/wiki/SRGB#Transfer_function_(%22gamma%22)
 */

#ifndef SPECULA_UTIL_COLOR_COLOR_ENCODING_HPP
#define SPECULA_UTIL_COLOR_COLOR_ENCODING_HPP

// IWYU pragma: private, include "specula/util/color.hpp"

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/check.hpp"
#include "specula/util/math.hpp"
#include "specula/util/pstd.hpp"
#include "specula/util/taggedptr.hpp"

namespace specula {
  class LinearColorEncoding;
  class sRgbColorEncoding;
  class GammaColorEncoding;

  /**
   * @brief Lookup table of the sRGB decoding curve for every 8-bit value.
   *
   * Entry `i` holds the linear value of the sRGB-encoded value @f$ i / 255 @f$ (see
   * @ref srgb_to_linear), precomputed to 10 decimal places. Placed in device constant memory on
   * GPU builds (`SPECULA_CONST`); defined in `src/util/color/color_encoding.cpp`.
   */
  extern SPECULA_CONST Float SRGB8_TO_LINEAR_LUT[256];

  /**
   * @brief Tagged pointer to a color encoding: linear, sRGB or gamma.
   *
   * Port of pbrt's `ColorEncoding`. Each member dispatches on the tag to the concrete encoding,
   * so it can be called from CPU and GPU code without virtual functions. The encodings
   * themselves are immutable and shared: @ref LINEAR and @ref SRGB are created once by
   * @ref init, and @ref get caches one @ref GammaColorEncoding per gamma value. A
   * default-constructed `ColorEncoding` is null; calling any conversion on it fails a `DASSERT`.
   */
  class ColorEncoding
      : public TaggedPointer<LinearColorEncoding, sRgbColorEncoding, GammaColorEncoding> {
  public:
    /// @brief Inherits the `TaggedPointer` constructors (null, or from an encoding pointer).
    using TaggedPointer::TaggedPointer;

    /// @brief Shared @ref LinearColorEncoding; null until @ref init has run.
    static ColorEncoding LINEAR;
    /// @brief Shared @ref sRgbColorEncoding; null until @ref init has run.
    static ColorEncoding SRGB;

    /**
     * @brief Decodes 8-bit encoded values to linear values.
     *
     * @param vin Encoded input values.
     * @param vout Output linear values, nominally in @f$ [0, 1] @f$.
     * @pre `vin.size() == vout.size()` (checked with `DASSERT_EQ`), and the encoding is not null.
     */
    SPECULA_CPU_GPU inline void to_linear(pstd::span<const uint8_t> vin,
                                          pstd::span<Float> vout) const;
    /**
     * @brief Encodes linear values to 8-bit values, clamping to @f$ [0, 255] @f$.
     *
     * @param vin Input linear values.
     * @param vout Output encoded values.
     * @pre `vin.size() == vout.size()` (checked with `DASSERT_EQ`), and the encoding is not null.
     */
    SPECULA_CPU_GPU inline void from_linear(pstd::span<const Float> vin,
                                            pstd::span<uint8_t> vout) const;
    /**
     * @brief Decodes a single encoded value given as a float in @f$ [0, 1] @f$.
     *
     * Used when an image file stores encoded values at higher than 8-bit precision (e.g. 16-bit
     * PNG), so the 8-bit lookup tables do not apply.
     *
     * @param v Encoded value, normalised to @f$ [0, 1] @f$.
     * @return The linear value.
     * @pre The encoding is not null.
     */
    SPECULA_CPU_GPU [[nodiscard]] inline Float to_float_linear(Float v) const;

    /**
     * @brief Returns the encoding named by `name`.
     *
     * Accepted names are `"linear"`, `"sRGB"` (returning @ref LINEAR and @ref SRGB) and
     * `"gamma <value>"` (split on whitespace, so exactly two tokens). Gamma encodings are
     * allocated from `alloc` on first request and cached in a mutex-guarded static map keyed by
     * the gamma value, so repeated lookups return the same pointer. Any other name, or a gamma
     * that parses as `0`, logs a critical error and terminates the process with
     * `std::quick_exit(1)` (pbrt calls `ErrorExit`).
     * @note `"linear"` and `"sRGB"` return null if @ref init has not run.
     *
     * @param name Encoding name, case sensitive.
     * @param alloc Allocator for a newly created @ref GammaColorEncoding (otherwise unused).
     * @return The requested encoding.
     */
    static const ColorEncoding get(const std::string &name, Allocator alloc);
    /**
     * @brief Creates the shared @ref LINEAR and @ref SRGB encodings.
     *
     * Called once at startup by `specula::init` with a default (new/delete) allocator. Calling
     * it again allocates new objects and replaces the statics without freeing the old ones.
     *
     * @param alloc Allocator the two encodings are allocated from; must outlive their use.
     */
    static void init(Allocator alloc);
  };

  /**
   * @brief Identity encoding: 8-bit values are linear values scaled by 255.
   *
   * Used for 8-bit data that is already linear, e.g. QOI images tagged `QOI_LINEAR`.
   */
  class LinearColorEncoding {
  public:
    /**
     * @brief Converts 8-bit values to linear values as @f$ v / 255 @f$.
     *
     * @param vin Input 8-bit values.
     * @param vout Output linear values in @f$ [0, 1] @f$.
     * @pre `vin.size() == vout.size()` (checked with `DASSERT_EQ`).
     */
    SPECULA_CPU_GPU inline void to_linear(pstd::span<const uint8_t> vin,
                                          pstd::span<Float> vout) const {
      DASSERT_EQ(vin.size(), vout.size());
      for (size_t i = 0; i < vin.size(); ++i) {
        vout[i] = static_cast<Float>(vin[i]) / 255.0f;
      }
    }

    /**
     * @brief Converts linear values to 8-bit values, rounding @f$ 255 v @f$ to nearest and
     * clamping to @f$ [0, 255] @f$.
     *
     * @param vin Input linear values.
     * @param vout Output 8-bit values.
     * @pre `vin.size() == vout.size()` (checked with `DASSERT_EQ`).
     */
    SPECULA_CPU_GPU inline void from_linear(pstd::span<const Float> vin,
                                            pstd::span<uint8_t> vout) const {
      DASSERT_EQ(vin.size(), vout.size());
      for (size_t i = 0; i < vin.size(); ++i) {
        vout[i] = uint8_t(clamp(vin[i] * 255.0f + 0.5f, 0, 255));
      }
    }

    /**
     * @brief Returns `v` unchanged.
     * @param v Value normalised to @f$ [0, 1] @f$.
     * @return `v`.
     */
    SPECULA_CPU_GPU [[nodiscard]] inline Float to_float_linear(Float v) const { return v; }
  };

  /**
   * @brief The sRGB (IEC 61966-2-1) encoding.
   *
   * Decoding uses @ref srgb8_to_linear (the lookup table) and encoding uses
   * @ref linear_to_srgb8 (round to nearest, no dither); see @ref linear_to_srgb for the curve.
   */
  class sRgbColorEncoding {
  public:
    /**
     * @brief Decodes 8-bit sRGB values to linear values via @ref SRGB8_TO_LINEAR_LUT.
     *
     * @param vin Input sRGB-encoded values.
     * @param vout Output linear values in @f$ [0, 1] @f$.
     * @pre `vin.size() == vout.size()` (checked with `DASSERT_EQ`).
     */
    SPECULA_CPU_GPU void to_linear(pstd::span<const uint8_t> vin, pstd::span<Float> vout) const;
    /**
     * @brief Encodes linear values to 8-bit sRGB with @ref linear_to_srgb8 (no dither).
     *
     * @param vin Input linear values; values outside @f$ (0, 1) @f$ saturate to 0 or 255.
     * @param vout Output sRGB-encoded values.
     * @pre `vin.size() == vout.size()` (checked with `DASSERT_EQ`).
     */
    SPECULA_CPU_GPU void from_linear(pstd::span<const Float> vin, pstd::span<uint8_t> vout) const;
    /**
     * @brief Decodes one sRGB value with @ref srgb_to_linear.
     * @param v sRGB-encoded value normalised to @f$ [0, 1] @f$.
     * @return The linear value.
     */
    SPECULA_CPU_GPU [[nodiscard]] Float to_float_linear(Float v) const;
  };

  /**
   * @brief Pure power-law encoding: @f$ \text{linear} = \text{encoded}^{\gamma} @f$.
   *
   * `gamma` is the decoding exponent (e.g. 2.2 for a classic display gamma); encoding applies
   * @f$ 1/\gamma @f$. Both directions use lookup tables built by the constructor: a 256-entry
   * table for decoding every 8-bit value, and a 1024-entry table of 8-bit results for encoding
   * linear values sampled uniformly on @f$ [0, 1] @f$. Created through @ref ColorEncoding::get
   * with a name of the form `"gamma <value>"`.
   */
  class GammaColorEncoding {
  public:
    /**
     * @brief Constructs the encoding and fills its lookup tables.
     * @todo Marked `SPECULA_CPU_GPU` but calls `std::pow`, which is not device safe (same in
     * pbrt); also not `explicit`, so a `Float` converts implicitly.
     *
     * @param gamma Decoding exponent @f$ \gamma @f$; must be non-zero.
     */
    SPECULA_CPU_GPU GammaColorEncoding(Float gamma);

    /**
     * @brief Decodes 8-bit values as @f$ (v / 255)^{\gamma} @f$, via the 256-entry table.
     *
     * @param vin Input encoded values.
     * @param vout Output linear values in @f$ [0, 1] @f$.
     * @pre `vin.size() == vout.size()` (checked with `DASSERT_EQ`).
     */
    SPECULA_CPU_GPU void to_linear(pstd::span<const uint8_t> vin, pstd::span<Float> vout) const;
    /**
     * @brief Encodes linear values as @f$ \operatorname{round}(255\, v^{1/\gamma}) @f$, via the
     * 1024-entry table.
     *
     * Each input is clamped to @f$ [0, 1] @f$, scaled by 1023 and **truncated** to a table index,
     * so the result is that of the nearest table sample at or below `v` rather than an exact
     * evaluation (matches pbrt).
     *
     * @param vin Input linear values.
     * @param vout Output encoded values.
     * @pre `vin.size() == vout.size()` (checked with `DASSERT_EQ`).
     */
    SPECULA_CPU_GPU void from_linear(pstd::span<const Float> vin, pstd::span<uint8_t> vout) const;
    /**
     * @brief Decodes one value exactly as @f$ v^{\gamma} @f$ with `std::pow` (no table).
     * @param v Encoded value normalised to @f$ [0, 1] @f$.
     * @return The linear value.
     */
    SPECULA_CPU_GPU [[nodiscard]] Float to_float_linear(Float v) const;

  private:
    /// @brief Decoding exponent @f$ \gamma @f$.
    Float gamma;
    /// @brief `apply_lut[i]` is @f$ (i / 255)^{\gamma} @f$.
    pstd::array<Float, 256> apply_lut;
    /// @brief `inverse_lut[i]` is @f$ 255\,(i / 1023)^{1/\gamma} + 0.5 @f$ clamped to `[0, 255]`.
    pstd::array<Float, 1024> inverse_lut;

    friend struct fmt::formatter<GammaColorEncoding>;
  };

  inline void ColorEncoding::to_linear(pstd::span<const uint8_t> vin,
                                       pstd::span<Float> vout) const {
    auto to_lin = [&](auto ptr) { return ptr->to_linear(vin, vout); };
    dispatch(to_lin);
  }
  inline void ColorEncoding::from_linear(pstd::span<const Float> vin,
                                         pstd::span<uint8_t> vout) const {
    auto from_lin = [&](auto ptr) { return ptr->from_linear(vin, vout); };
    dispatch(from_lin);
  }

  inline Float ColorEncoding::to_float_linear(Float v) const {
    auto to_flin = [&](auto ptr) { return ptr->to_float_linear(v); };
    return dispatch(to_flin);
  }

  /**
   * @brief Applies the sRGB encoding curve to a linear value.
   *
   * The sRGB transfer function is
   * @f[
   *   \text{srgb}(L) = \begin{cases}
   *     12.92\, L & L \le 0.0031308 \\
   *     1.055\, L^{1/2.4} - 0.055 & \text{otherwise.}
   *   \end{cases}
   * @f]
   * The linear segment is evaluated exactly. For the power segment, as in pbrt, the code avoids
   * `pow` by evaluating a rational approximation @f$ L \cdot P(\sqrt{L}) / Q(\sqrt{L}) @f$
   * with degree-5 polynomials @f$ P @f$ and @f$ Q @f$, fitted on @f$ [0, 1] @f$.
   * @note Inputs are not clamped: negative values stay on the linear segment, and values above
   * 1 extrapolate the fit.
   *
   * @param value Linear value, nominally in @f$ [0, 1] @f$.
   * @return The sRGB-encoded value, in @f$ [0, 1] @f$ for inputs in @f$ [0, 1] @f$.
   * @see srgb_to_linear
   */
  SPECULA_CPU_GPU inline Float linear_to_srgb(Float value) {
    if (value <= 0.0031308f) {
      return 12.92f * value;
    }

    Float sqrt_value = safe_sqrt(value);
    Float p = evaluate_polynomial(sqrt_value, -0.0016829072605308378f, 0.03453868659826638f,
                                  0.7642611304733891f, 2.0041169284241644f, 0.7551545191665577f,
                                  -0.016202083165206348f);
    Float q =
        evaluate_polynomial(sqrt_value, 4.178892964897981e-7f, -0.00004375359692957097f,
                            0.03467195408529984f, 0.6085338522168684f, 1.8970238036421054f, 1.f);
    return p / q * value;
  }

  /**
   * @brief Encodes a linear value to an 8-bit sRGB value.
   *
   * Computes @f$ \text{round}(255\, \text{srgb}(L) + \text{dither}) @f$ clamped to
   * @f$ [0, 255] @f$, with inputs @f$ \le 0 @f$ and @f$ \ge 1 @f$ mapped straight to 0 and 255.
   *
   * @param value Linear value.
   * @param dither Offset added before rounding, in 8-bit units (e.g. a small random value to
   * break up banding); `0` gives plain round-to-nearest.
   * @return The 8-bit sRGB value.
   */
  SPECULA_CPU_GPU inline uint8_t linear_to_srgb8(Float value, Float dither = 0) {
    if (value <= 0) {
      return 0;
    }
    if (value >= 1) {
      return 255;
    }
    return static_cast<uint8_t>(clamp(pstd::round(255.f * linear_to_srgb(value) + dither), 0, 255));
  }

  /**
   * @brief Applies the sRGB decoding curve to an encoded value.
   *
   * Inverse of the curve in @ref linear_to_srgb, namely
   * @f[
   *   \text{linear}(v) = \begin{cases}
   *     v / 12.92 & v \le 0.04045 \\
   *     \left(\frac{v + 0.055}{1.055}\right)^{2.4} & \text{otherwise.}
   *   \end{cases}
   * @f]
   * As in pbrt, the power segment is a rational approximation @f$ v \cdot P(v) / Q(v) @f$ with
   * degree-4 polynomials, fitted on @f$ [0, 1] @f$; the tests check it against
   * @ref SRGB8_TO_LINEAR_LUT to within @f$ 10^{-5} @f$.
   * @note Inputs are not clamped; values outside @f$ [0, 1] @f$ extrapolate the fit.
   *
   * @param value sRGB-encoded value, nominally in @f$ [0, 1] @f$.
   * @return The linear value.
   * @see linear_to_srgb
   */
  SPECULA_CPU_GPU inline Float srgb_to_linear(Float value) {
    if (value <= 0.04045f) {
      return value * (1 / 12.92f);
    }

    Float p = evaluate_polynomial(value, -0.0163933279112946f, -0.7386328024653209f,
                                  -11.199318357635072f, -47.46726633009393f, -36.04572663838034f);
    Float q = evaluate_polynomial(value, -0.004261480793199332f, -19.140923959601675f,
                                  -59.096406619244426f, -18.225745396846637f, 1.f);
    return p / q * value;
  }

  /**
   * @brief Decodes an 8-bit sRGB value with a lookup in @ref SRGB8_TO_LINEAR_LUT.
   * @param value 8-bit sRGB-encoded value.
   * @return The linear value in @f$ [0, 1] @f$.
   */
  SPECULA_CPU_GPU inline Float srgb8_to_linear(uint8_t value) { return SRGB8_TO_LINEAR_LUT[value]; }
} // namespace specula

/**
 * @brief Formats a `sRgbColorEncoding` as `[ sRgbColorEncoding ]`.
 *
 * Format specs are not supported.
 */
template <> struct fmt::formatter<specula::sRgbColorEncoding> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  /**
   * @brief Writes `[ sRgbColorEncoding ]`.
   * @tparam FormatContext `fmt` format context type.
   * @param v Encoding to format (ignored).
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  inline auto format(const specula::sRgbColorEncoding &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ sRgbColorEncoding ]");
  }
};

/**
 * @brief Formats a `LinearColorEncoding` as `[ LinearColorEncoding ]`.
 *
 * Format specs are not supported.
 */
template <> struct fmt::formatter<specula::LinearColorEncoding> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  /**
   * @brief Writes `[ LinearColorEncoding ]`.
   * @tparam FormatContext `fmt` format context type.
   * @param v Encoding to format (ignored).
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  inline auto format(const specula::LinearColorEncoding &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ LinearColorEncoding ]");
  }
};

/**
 * @brief Formats a `GammaColorEncoding` as `[ GammaColorEncoding gamma=<gamma> ]`.
 *
 * Format specs are not supported.
 */
template <> struct fmt::formatter<specula::GammaColorEncoding> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  /**
   * @brief Writes `[ GammaColorEncoding gamma=<gamma> ]`.
   * @tparam FormatContext `fmt` format context type.
   * @param v Encoding to format.
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  inline auto format(const specula::GammaColorEncoding &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ GammaColorEncoding gamma={} ]", v.gamma);
  }
};

/**
 * @brief Formats a `ColorEncoding` as its concrete encoding, or `(nullptr)` when null.
 *
 * Host only: dispatches with `dispatch_cpu`. Format specs are not supported.
 */
template <> struct fmt::formatter<specula::ColorEncoding> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  /**
   * @brief Writes the concrete encoding's formatted text, or `(nullptr)`.
   * @tparam FormatContext `fmt` format context type.
   * @param v Encoding to format.
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  inline auto format(const specula::ColorEncoding &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_UTIL_COLOR_COLOR_ENCODING_HPP
