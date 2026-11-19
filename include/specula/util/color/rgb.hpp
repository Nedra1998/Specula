/**
 * @file
 * @brief RGB color triple (`specula::Rgb`) with component-wise arithmetic, plus its `fmt`
 * formatter.
 *
 * Port of pbrt-v4's `RGB` class (pbrt-v4 section 4.6.2). An `Rgb` is only three numbers: it
 * carries no color space, so its meaning (linear sRGB, ACES, a texture value, ...) is defined by
 * whoever produced it, usually an `RgbColorSpace`. IWYU-private; include
 * `specula/util/color.hpp`.
 */

#ifndef SPECULA_UTIL_COLOR_RGB_HPP
#define SPECULA_UTIL_COLOR_RGB_HPP

// IWYU pragma: private, include "specula/util/color.hpp"

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/float.hpp"
#include "specula/util/math.hpp"

namespace specula {
  /**
   * @brief Red, green and blue components of a color in an implicit RGB colour space.
   *
   * All arithmetic is component-wise. Components are not restricted to @f$ [0, 1] @f$: they may
   * be negative (out-of-gamut colors after a colour-space conversion) or greater than one
   * (emission, HDR images); use `clamp` or `clamp_zero` where a bounded value is needed.
   * Conversion to and from XYZ, and uplifting to a spectrum, go through an `RgbColorSpace`.
   *
   * The `DASSERT` checks on scalar operands are active only in debug builds
   * (`SPECULA_DEBUG_BUILD`); component-wise `Rgb` division is unchecked, as in pbrt.
   */
  class Rgb {
  public:
    /// @brief Constructs black, `(0, 0, 0)`.
    Rgb() = default;
    /**
     * @brief Constructs the color `(r, g, b)`.
     * @param r Red component.
     * @param g Green component.
     * @param b Blue component.
     */
    SPECULA_CPU_GPU Rgb(Float r, Float g, Float b) : r(r), g(g), b(b) {}

    /**
     * @brief Adds `s` component-wise.
     * @param s Color to add.
     * @return `*this`.
     */
    SPECULA_CPU_GPU Rgb &operator+=(Rgb s) {
      r += s.r;
      g += s.g;
      b += s.b;
      return *this;
    }

    /**
     * @brief Component-wise sum.
     * @param s Right-hand operand.
     * @return `(r + s.r, g + s.g, b + s.b)`.
     */
    SPECULA_CPU_GPU Rgb operator+(Rgb s) const { return {r + s.r, g + s.g, b + s.b}; }

    /**
     * @brief Subtracts `s` component-wise.
     * @param s Color to subtract.
     * @return `*this`.
     */
    SPECULA_CPU_GPU Rgb &operator-=(Rgb s) {
      r -= s.r;
      g -= s.g;
      b -= s.b;
      return *this;
    }

    /**
     * @brief Component-wise difference.
     * @param s Right-hand operand.
     * @return `(r - s.r, g - s.g, b - s.b)`.
     */
    SPECULA_CPU_GPU Rgb operator-(Rgb s) const { return {r - s.r, g - s.g, b - s.b}; }

    /**
     * @brief Subtracts each component of `s` from the scalar `a`, e.g. `1 - rgb`.
     * @param a Scalar minuend.
     * @param s Color subtrahend.
     * @return `(a - s.r, a - s.g, a - s.b)`.
     */
    SPECULA_CPU_GPU friend Rgb operator-(Float a, Rgb s) { return {a - s.r, a - s.g, a - s.b}; }

    /**
     * @brief Multiplies by `s` component-wise.
     * @param s Color to multiply by.
     * @return `*this`.
     */
    SPECULA_CPU_GPU Rgb &operator*=(Rgb s) {
      r *= s.r;
      g *= s.g;
      b *= s.b;
      return *this;
    }

    /**
     * @brief Component-wise product.
     * @param s Right-hand operand.
     * @return `(r * s.r, g * s.g, b * s.b)`.
     */
    SPECULA_CPU_GPU Rgb operator*(Rgb s) const { return {r * s.r, g * s.g, b * s.b}; }

    /**
     * @brief Scales every component by `a`.
     * @param a Scale factor.
     * @return `*this`.
     * @pre `a` is not NaN (checked in debug builds).
     */
    SPECULA_CPU_GPU Rgb &operator*=(Float a) {
      DASSERT(!isnan(a));
      r *= a;
      g *= a;
      b *= a;
      return *this;
    }

    /**
     * @brief Scales every component by `a`.
     * @param a Scale factor.
     * @return `(a * r, a * g, a * b)`.
     * @pre `a` is not NaN (checked in debug builds).
     */
    SPECULA_CPU_GPU Rgb operator*(Float a) const {
      DASSERT(!isnan(a));
      return {a * r, a * g, a * b};
    }

    /**
     * @brief Scales every component of `s` by `a` (scalar on the left).
     * @param a Scale factor.
     * @param s Color to scale.
     * @return `s * a`.
     * @pre `a` is not NaN (checked in debug builds).
     */
    SPECULA_CPU_GPU friend Rgb operator*(Float a, Rgb s) { return s * a; }

    /**
     * @brief Divides by `s` component-wise.
     * @param s Divisor; a zero component yields an infinite or NaN result (unchecked).
     * @return `*this`.
     */
    SPECULA_CPU_GPU Rgb &operator/=(Rgb s) {
      r /= s.r;
      g /= s.g;
      b /= s.b;
      return *this;
    }

    /**
     * @brief Component-wise quotient.
     * @param s Divisor; a zero component yields an infinite or NaN result (unchecked).
     * @return `(r / s.r, g / s.g, b / s.b)`.
     */
    SPECULA_CPU_GPU Rgb operator/(Rgb s) const { return {r / s.r, g / s.g, b / s.b}; }

    /**
     * @brief Divides every component by `a`.
     * @param a Divisor.
     * @return `*this`.
     * @pre `a` is neither NaN nor zero (checked in debug builds).
     */
    SPECULA_CPU_GPU Rgb &operator/=(Float a) {
      DASSERT(!isnan(a));
      DASSERT_NE(a, 0);
      r /= a;
      g /= a;
      b /= a;
      return *this;
    }

    /**
     * @brief Divides every component by `a`.
     * @param a Divisor.
     * @return `(r / a, g / a, b / a)`.
     * @pre `a` is neither NaN nor zero (checked in debug builds).
     */
    SPECULA_CPU_GPU Rgb operator/(Float a) const {
      DASSERT(!isnan(a));
      DASSERT_NE(a, 0);
      return {r / a, g / a, b / a};
    }

    /**
     * @brief Negation.
     * @return `(-r, -g, -b)`.
     */
    SPECULA_CPU_GPU Rgb operator-() const { return {-r, -g, -b}; }

    /**
     * @brief Returns the unweighted mean of the components.
     * @note This is not luminance: the components are not weighted by the color space's `Y`
     * coefficients.
     *
     * @return @f$ (r + g + b) / 3 @f$.
     */
    SPECULA_CPU_GPU [[nodiscard]] Float average() const { return (r + g + b) / 3; }

    /**
     * @brief Exact component-wise equality.
     * @param s Color to compare with.
     * @return `true` if all three components compare equal.
     */
    SPECULA_CPU_GPU bool operator==(Rgb s) const { return r == s.r && g == s.g && b == s.b; }
    /**
     * @brief Exact component-wise inequality.
     * @param s Color to compare with.
     * @return `true` if any component differs.
     */
    SPECULA_CPU_GPU bool operator!=(Rgb s) const { return r != s.r || g != s.g || b != s.b; }

    /**
     * @brief Returns a reference to component `c` (`0` = r, `1` = g, `2` = b).
     * @param c Component index.
     * @return Reference to the selected component; any index other than `0` or `1` selects `b`
     * when the precondition is not checked.
     * @pre `0 <= c < 3` (checked in debug builds).
     */
    SPECULA_CPU_GPU Float &operator[](int c) {
      DASSERT(c >= 0 && c < 3);
      if (c == 0) {
        return r;
      } else if (c == 1) {
        return g;
      }
      return b;
    }
    /**
     * @brief Returns component `c` (`0` = r, `1` = g, `2` = b).
     * @param c Component index.
     * @return Value of the selected component; any index other than `0` or `1` selects `b` when
     * the precondition is not checked.
     * @pre `0 <= c < 3` (checked in debug builds).
     */
    SPECULA_CPU_GPU Float operator[](int c) const {
      DASSERT(c >= 0 && c < 3);
      if (c == 0) {
        return r;
      } else if (c == 1) {
        return g;
      }
      return b;
    }

    /// @brief Red component (zero by default).
    Float r = 0;
    /// @brief Green component (zero by default).
    Float g = 0;
    /// @brief Blue component (zero by default).
    Float b = 0;
  };

  /**
   * @brief Returns the component-wise maximum of two colors.
   * @param a First color.
   * @param b Second color.
   * @return `(max(a.r, b.r), max(a.g, b.g), max(a.b, b.b))`.
   */
  SPECULA_CPU_GPU inline Rgb max(Rgb a, Rgb b) {
    return {std::max(a.r, b.r), std::max(a.g, b.g), std::max(a.b, b.b)};
  }
  /**
   * @brief Linearly interpolates between `s1` and `s2`.
   * @param t Interpolation parameter (`0` gives `s1`, `1` gives `s2`; not clamped).
   * @param s1 Color at `t = 0`.
   * @param s2 Color at `t = 1`.
   * @return @f$ (1 - t)\,s_1 + t\,s_2 @f$.
   */
  SPECULA_CPU_GPU inline Rgb lerp(Float t, Rgb s1, Rgb s2) { return (1 - t) * s1 + t * s2; }

  /**
   * @brief Clamps every component of `rgb` to `[min, max]`.
   * @tparam U Type of the lower bound.
   * @tparam V Type of the upper bound.
   * @param rgb Color to clamp.
   * @param min Lower bound.
   * @param max Upper bound.
   * @return The clamped color.
   */
  template <typename U, typename V> SPECULA_CPU_GPU inline Rgb clamp(Rgb rgb, U min, V max) {
    return {
        clamp(rgb.r, min, max),
        clamp(rgb.g, min, max),
        clamp(rgb.b, min, max),
    };
  }

  /**
   * @brief Clamps negative components of `rgb` to zero.
   *
   * Used, e.g., before looking up an `RgbToSpectrumTable`, which only accepts non-negative
   * colors.
   *
   * @param rgb Color to clamp.
   * @return `(max(0, r), max(0, g), max(0, b))`.
   */
  SPECULA_CPU_GPU inline Rgb clamp_zero(Rgb rgb) {
    return {
        std::max<Float>(0, rgb.r),
        std::max<Float>(0, rgb.g),
        std::max<Float>(0, rgb.b),
    };
  }
} // namespace specula

/**
 * @brief Formats a `specula::Rgb` as `[ r g b ]`.
 *
 * Format specs are not supported.
 */
template <> struct fmt::formatter<specula::Rgb> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  /**
   * @brief Writes `[ r g b ]`.
   * @tparam FormatContext `fmt` format context type.
   * @param v Color to format.
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  inline auto format(const specula::Rgb &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ {} {} {} ]", v.r, v.g, v.b);
  }
};

#endif // SPECULA_UTIL_COLOR_RGB_HPP
