/**
 * @file
 * @brief CIE 1931 XYZ tristimulus triple (`specula::Xyz`) with component-wise arithmetic and xy
 * chromaticity conversions, plus its `fmt` formatter.
 *
 * Port of pbrt-v4's `XYZ` class (pbrt-v4 section 4.6.1). XYZ is the device-independent color
 * space that every `RgbColorSpace` is defined against; spectra are reduced to it by
 * `spectrum_to_xyz`. IWYU-private; include `specula/util/color.hpp`.
 */

#ifndef SPECULA_UTIL_COLOR_XYZ_HPP
#define SPECULA_UTIL_COLOR_XYZ_HPP

// IWYU pragma: private, include "specula/util/color.hpp"

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/float.hpp"
#include "specula/util/math.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  /**
   * @brief CIE 1931 XYZ tristimulus values of a color.
   *
   * The tristimulus values of a spectral distribution @f$ S(\lambda) @f$ are its projections onto
   * the CIE matching functions,
   * @f[
   *   X = \int S(\lambda)\,\bar{x}(\lambda)\,d\lambda, \quad
   *   Y = \int S(\lambda)\,\bar{y}(\lambda)\,d\lambda, \quad
   *   Z = \int S(\lambda)\,\bar{z}(\lambda)\,d\lambda,
   * @f]
   * which `spectrum_to_xyz` evaluates and divides by `CIE_Y_INTEGRAL`. Because
   * @f$ \bar{y} @f$ is the photopic luminous efficiency curve, `y` is the (relative) luminance.
   * The chromaticity of a color, independent of its brightness, is given by the projection
   * @f[
   *   x = \frac{X}{X + Y + Z}, \quad y = \frac{Y}{X + Y + Z}, \quad z = 1 - x - y,
   * @f]
   * so a color can be stored as @f$ xyY @f$ (see `xy()` and `from_xyY()`).
   *
   * All arithmetic is component-wise. The `DASSERT` checks on scalar operands are active only in
   * debug builds (`SPECULA_DEBUG_BUILD`); component-wise `Xyz` division is unchecked, as in pbrt.
   */
  class Xyz {
  public:
    /// @brief Constructs `(0, 0, 0)`.
    Xyz() = default;
    /**
     * @brief Constructs the tristimulus values `(x, y, z)`.
     * @param x X tristimulus value.
     * @param y Y tristimulus value (luminance).
     * @param z Z tristimulus value.
     */
    SPECULA_CPU_GPU Xyz(Float x, Float y, Float z) : x(x), y(y), z(z) {}

    /**
     * @brief Returns the unweighted mean of the components.
     * @return @f$ (X + Y + Z) / 3 @f$.
     */
    SPECULA_CPU_GPU [[nodiscard]] Float average() const { return (x + y + z) / 3; }
    /**
     * @brief Returns the xy chromaticity coordinates.
     *
     * Computes @f$ (X, Y) / (X + Y + Z) @f$, discarding luminance; recover the color with
     * `from_xyY(xy(), y)`.
     * @note As in pbrt, the sum is not checked: when @f$ X + Y + Z = 0 @f$ (e.g. black) the result
     * is NaN (or infinite if the sum is zero but the components are not).
     *
     * @return The chromaticity @f$ (x, y) @f$.
     */
    SPECULA_CPU_GPU [[nodiscard]] Point2f xy() const { return {x / (x + y + z), y / (x + y + z)}; }

    /**
     * @brief Constructs tristimulus values from xy chromaticity and luminance @f$ Y @f$.
     *
     * Inverts the chromaticity projection:
     * @f[
     *   X = \frac{x\,Y}{y}, \quad Z = \frac{(1 - x - y)\,Y}{y}.
     * @f]
     * Used, e.g., by `RgbColorSpace` to turn the primaries' chromaticities into XYZ.
     * @note If `xy.y == 0` the result is `(0, 0, 0)` rather than a division by zero (pbrt does
     * the same).
     *
     * @param xy Chromaticity coordinates @f$ (x, y) @f$.
     * @param y Luminance @f$ Y @f$ of the result; the default `1` gives unit luminance.
     * @return The tristimulus values, or `(0, 0, 0)` if `xy.y == 0`.
     */
    SPECULA_CPU_GPU static Xyz from_xyY(Point2f xy, Float y = 1) {
      if (xy.y == 0) {
        return {0, 0, 0};
      }
      return {xy.x * y / xy.y, y, (1 - xy.x - xy.y) * y / xy.y};
    }

    /**
     * @brief Adds `s` component-wise.
     * @param s Value to add.
     * @return `*this`.
     */
    SPECULA_CPU_GPU Xyz &operator+=(Xyz s) {
      x += s.x;
      y += s.y;
      z += s.z;
      return *this;
    }

    /**
     * @brief Component-wise sum.
     * @param s Right-hand operand.
     * @return `(x + s.x, y + s.y, z + s.z)`.
     */
    SPECULA_CPU_GPU Xyz operator+(Xyz s) const { return {x + s.x, y + s.y, z + s.z}; }

    /**
     * @brief Subtracts `s` component-wise.
     * @param s Value to subtract.
     * @return `*this`.
     */
    SPECULA_CPU_GPU Xyz &operator-=(Xyz s) {
      x -= s.x;
      y -= s.y;
      z -= s.z;
      return *this;
    }

    /**
     * @brief Component-wise difference.
     * @param s Right-hand operand.
     * @return `(x - s.x, y - s.y, z - s.z)`.
     */
    SPECULA_CPU_GPU Xyz operator-(Xyz s) const { return {x - s.x, y - s.y, z - s.z}; }

    /**
     * @brief Subtracts each component of `s` from the scalar `a`.
     * @param a Scalar minuend.
     * @param s Subtrahend.
     * @return `(a - s.x, a - s.y, a - s.z)`.
     */
    SPECULA_CPU_GPU friend Xyz operator-(Float a, Xyz s) { return {a - s.x, a - s.y, a - s.z}; }

    /**
     * @brief Multiplies by `s` component-wise.
     * @param s Value to multiply by.
     * @return `*this`.
     */
    SPECULA_CPU_GPU Xyz &operator*=(Xyz s) {
      x *= s.x;
      y *= s.y;
      z *= s.z;
      return *this;
    }

    /**
     * @brief Component-wise product.
     * @param s Right-hand operand.
     * @return `(x * s.x, y * s.y, z * s.z)`.
     */
    SPECULA_CPU_GPU Xyz operator*(Xyz s) const { return {x * s.x, y * s.y, z * s.z}; }

    /**
     * @brief Scales every component by `a`.
     * @param a Scale factor.
     * @return `*this`.
     * @pre `a` is not NaN (checked in debug builds).
     */
    SPECULA_CPU_GPU Xyz &operator*=(Float a) {
      DASSERT(!isnan(a));
      x *= a;
      y *= a;
      z *= a;
      return *this;
    }

    /**
     * @brief Scales every component by `a`.
     * @param a Scale factor.
     * @return `(a * x, a * y, a * z)`.
     * @pre `a` is not NaN (checked in debug builds).
     */
    SPECULA_CPU_GPU Xyz operator*(Float a) const {
      DASSERT(!isnan(a));
      return {a * x, a * y, a * z};
    }

    /**
     * @brief Scales every component of `s` by `a` (scalar on the left).
     * @param a Scale factor.
     * @param s Value to scale.
     * @return `s * a`.
     * @pre `a` is not NaN (checked in debug builds).
     */
    SPECULA_CPU_GPU friend Xyz operator*(Float a, Xyz s) { return s * a; }

    /**
     * @brief Divides by `s` component-wise.
     * @param s Divisor; a zero component yields an infinite or NaN result (unchecked).
     * @return `*this`.
     */
    SPECULA_CPU_GPU Xyz &operator/=(Xyz s) {
      x /= s.x;
      y /= s.y;
      z /= s.z;
      return *this;
    }

    /**
     * @brief Component-wise quotient.
     * @param s Divisor; a zero component yields an infinite or NaN result (unchecked).
     * @return `(x / s.x, y / s.y, z / s.z)`.
     */
    SPECULA_CPU_GPU Xyz operator/(Xyz s) const { return {x / s.x, y / s.y, z / s.z}; }

    /**
     * @brief Divides every component by `a`.
     * @param a Divisor.
     * @return `*this`.
     * @pre `a` is neither NaN nor zero (checked in debug builds).
     */
    SPECULA_CPU_GPU Xyz &operator/=(Float a) {
      DASSERT(!isnan(a));
      DASSERT_NE(a, 0);
      x /= a;
      y /= a;
      z /= a;
      return *this;
    }

    /**
     * @brief Divides every component by `a`.
     * @param a Divisor.
     * @return `(x / a, y / a, z / a)`.
     * @pre `a` is neither NaN nor zero (checked in debug builds).
     */
    SPECULA_CPU_GPU Xyz operator/(Float a) const {
      DASSERT(!isnan(a));
      DASSERT_NE(a, 0);
      return {x / a, y / a, z / a};
    }

    /**
     * @brief Negation.
     * @return `(-x, -y, -z)`.
     */
    SPECULA_CPU_GPU Xyz operator-() const { return {-x, -y, -z}; }

    /**
     * @brief Exact component-wise equality.
     * @param s Value to compare with.
     * @return `true` if all three components compare equal.
     */
    SPECULA_CPU_GPU bool operator==(Xyz s) const { return x == s.x && y == s.y && z == s.z; }
    /**
     * @brief Exact component-wise inequality.
     * @param s Value to compare with.
     * @return `true` if any component differs.
     */
    SPECULA_CPU_GPU bool operator!=(Xyz s) const { return x != s.x || y != s.y || z != s.z; }

    /**
     * @brief Returns a reference to component `c` (`0` = X, `1` = Y, `2` = Z).
     * @param c Component index.
     * @return Reference to the selected component; any index other than `0` or `1` selects `z`
     * when the precondition is not checked.
     * @pre `0 <= c < 3` (checked in debug builds).
     */
    SPECULA_CPU_GPU Float &operator[](int c) {
      DASSERT(c >= 0 && c < 3);
      if (c == 0) {
        return x;
      } else if (c == 1) {
        return y;
      }
      return z;
    }
    /**
     * @brief Returns component `c` (`0` = X, `1` = Y, `2` = Z).
     * @param c Component index.
     * @return Value of the selected component; any index other than `0` or `1` selects `z` when
     * the precondition is not checked.
     * @pre `0 <= c < 3` (checked in debug builds).
     */
    SPECULA_CPU_GPU Float operator[](int c) const {
      DASSERT(c >= 0 && c < 3);
      if (c == 0) {
        return x;
      } else if (c == 1) {
        return y;
      }
      return z;
    }

    /// @brief X tristimulus value (zero by default).
    Float x = 0;
    /// @brief Y tristimulus value, the luminance (zero by default).
    Float y = 0;
    /// @brief Z tristimulus value (zero by default).
    Float z = 0;
  };

  /**
   * @brief Linearly interpolates between `s1` and `s2`.
   * @param t Interpolation parameter (`0` gives `s1`, `1` gives `s2`; not clamped).
   * @param s1 Value at `t = 0`.
   * @param s2 Value at `t = 1`.
   * @return @f$ (1 - t)\,s_1 + t\,s_2 @f$.
   */
  SPECULA_CPU_GPU inline Xyz lerp(Float t, Xyz s1, Xyz s2) { return (1 - t) * s1 + t * s2; }

  /**
   * @brief Clamps every component of `xyz` to `[min, max]`.
   * @tparam U Type of the lower bound.
   * @tparam V Type of the upper bound.
   * @param xyz Value to clamp.
   * @param min Lower bound.
   * @param max Upper bound.
   * @return The clamped value.
   */
  template <typename U, typename V> SPECULA_CPU_GPU inline Xyz clamp(Xyz xyz, U min, V max) {
    return {
        clamp(xyz.x, min, max),
        clamp(xyz.y, min, max),
        clamp(xyz.z, min, max),
    };
  }

  /**
   * @brief Clamps negative components of `xyz` to zero.
   * @param xyz Value to clamp.
   * @return `(max(0, x), max(0, y), max(0, z))`.
   */
  SPECULA_CPU_GPU inline Xyz clamp_zero(Xyz xyz) {
    return {
        std::max<Float>(0, xyz.x),
        std::max<Float>(0, xyz.y),
        std::max<Float>(0, xyz.z),
    };
  }

} // namespace specula

/**
 * @brief Formats a `specula::Xyz` as `[ x y z ]`.
 *
 * Format specs are not supported.
 */
template <> struct fmt::formatter<specula::Xyz> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  /**
   * @brief Writes `[ x y z ]`.
   * @tparam FormatContext `fmt` format context type.
   * @param v Value to format.
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  inline auto format(const specula::Xyz &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ {} {} {} ]", v.x, v.y, v.z);
  }
};

#endif // SPECULA_UTIL_COLOR_XYZ_HPP
