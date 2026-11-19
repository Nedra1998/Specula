/**
 * @file
 * @brief Sigmoid-polynomial spectrum model used for RGB-to-spectrum uplifting, plus its `fmt`
 * formatter.
 *
 * Part of `specula/util/color.hpp`. Port of pbrt-v4's `RGBSigmoidPolynomial` (pbrt-v4 section
 * 4.6.6), which implements the function space of Jakob & Hanika 2019, "A Low-Dimensional Function
 * Space for Efficient Spectral Upsampling". Coefficients are produced by
 * @ref specula::RgbToSpectrumTable.
 */

#ifndef SPECULA_UTIL_COLOR_RGB_SIGMOID_POLYNOMIAL_HPP
#define SPECULA_UTIL_COLOR_RGB_SIGMOID_POLYNOMIAL_HPP

// IWYU pragma: private, include "specula/util/color.hpp"

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/float.hpp"
#include "specula/util/math.hpp"

namespace specula {
  /**
   * @brief Smooth, bounded spectrum @f$ S(\lambda) = s(c_0 \lambda^2 + c_1 \lambda + c_2) @f$
   * parameterised by three coefficients.
   *
   * A quadratic polynomial in wavelength is passed through the sigmoid
   * @f[ s(x) = \frac{1}{2} + \frac{x}{2\sqrt{1 + x^2}}, @f]
   * which maps @f$ \mathbb{R} @f$ smoothly and monotonically onto @f$ (0, 1) @f$. The result is
   * always a valid reflectance, and three coefficients are enough to match any RGB color inside
   * the gamut, which is what makes the model suitable for uplifting RGB albedos and (with an
   * external scale) illuminants to spectra. The coefficients act on @f$ \lambda @f$ in nanometres
   * directly: the table generator fits them on a normalised wavelength in @f$ [0, 1] @f$ and
   * rewrites them for raw @f$ \lambda @f$ before storing them.
   *
   * Infinite coefficients are meaningful: @ref RgbToSpectrumTable returns
   * @f$ c_2 = \pm\infty @f$ for pure black and pure white, and @f$ s(\pm\infty) @f$ is defined as
   * exactly `1` or `0`, giving the constant spectra 0 and 1.
   */
  class RgbSigmoidPolynomial {
  public:
    /// @brief Constructs a polynomial with uninitialised coefficients.
    RgbSigmoidPolynomial() = default;
    /**
     * @brief Constructs the spectrum @f$ s(c_0 \lambda^2 + c_1 \lambda + c_2) @f$.
     * @param c0 Coefficient of @f$ \lambda^2 @f$ (with @f$ \lambda @f$ in nm).
     * @param c1 Coefficient of @f$ \lambda @f$.
     * @param c2 Constant term; may be @f$ \pm\infty @f$ for a constant 1 or 0 spectrum.
     */
    SPECULA_CPU_GPU RgbSigmoidPolynomial(Float c0, Float c1, Float c2) : c0(c0), c1(c1), c2(c2) {}

    /**
     * @brief Evaluates the spectrum at wavelength `lambda`.
     *
     * Computes the polynomial in Horner form with `fma` (`c2 + lambda * (c1 + lambda * c0)`, via
     * `evaluate_polynomial`) and applies the sigmoid @f$ s @f$.
     *
     * @param lambda Wavelength in nanometres.
     * @return Spectrum value in @f$ [0, 1] @f$.
     */
    SPECULA_CPU_GPU Float operator()(Float lambda) const {
      return s(evaluate_polynomial(lambda, c2, c1, c0));
    }

    /**
     * @brief Returns the maximum of the spectrum over the visible range @f$ [360, 830] @f$ nm.
     *
     * Because @f$ s @f$ is monotonic, the maximum is attained where the quadratic is largest:
     * at an endpoint or at the vertex @f$ \lambda = -c_1 / (2 c_0) @f$. The function evaluates
     * both endpoints and, when it lies inside the range, the vertex (which is harmless when it is
     * a minimum). When @f$ c_0 = 0 @f$ the vertex is @f$ \pm\infty @f$ or NaN, the range test
     * fails, and only the endpoints are used. RGB spectra use this to normalise the polynomial
     * so that its peak can be rescaled.
     *
     * @return Largest value of the spectrum at 360 nm, 830 nm and the in-range vertex.
     */
    SPECULA_CPU_GPU [[nodiscard]] Float max_value() const {
      Float result = std::max((*this)(360), (*this)(830));
      Float lambda = -c1 / (2 * c0);
      if (lambda >= 360 && lambda <= 830) {
        result = std::max(result, (*this)(lambda));
      }
      return result;
    }

  private:
    /**
     * @brief Evaluates the sigmoid @f$ s(x) = 1/2 + x / (2\sqrt{1 + x^2}) @f$.
     *
     * Infinite `x` is special-cased to exactly `1` (for @f$ +\infty @f$) or `0` (for
     * @f$ -\infty @f$), since the formula would give @f$ \infty / \infty @f$ = NaN.
     *
     * @todo Finite `x` large enough that `sqr(x)` overflows (about @f$ 1.8 \times 10^{19} @f$ for
     * 32-bit `Float`) gives `x / inf = 0` and so returns `0.5` instead of `~0` or `~1`. Same as
     * pbrt; reachable from the grey case of @ref RgbToSpectrumTable::operator() for denormal
     * inputs.
     *
     * @param x Polynomial value.
     * @return Sigmoid of `x`, in @f$ [0, 1] @f$.
     */
    SPECULA_CPU_GPU static Float s(Float x) {
      if (isinf(x)) {
        return x > 0 ? 1 : 0;
      }
      return 0.5f + x / (2 * std::sqrt(1 + sqr(x)));
    }

    Float c0, c1, c2;

    friend struct fmt::formatter<RgbSigmoidPolynomial>;
  };
} // namespace specula

/**
 * @brief Formats an @ref specula::RgbSigmoidPolynomial as
 * `[ RgbSigmoidPolynomial c0=... c1=... c2=... ]`.
 *
 * Format specs are not supported.
 */
template <> struct fmt::formatter<specula::RgbSigmoidPolynomial> {
  /**
   * @brief Accepts only an empty format spec.
   * @param ctx Parse context positioned at the format spec.
   * @return Iterator to the end of the parsed spec (`ctx.begin()`).
   */
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }

  /**
   * @brief Writes the three coefficients.
   * @tparam FormatContext `fmt` format context type.
   * @param v Polynomial to format.
   * @param ctx Format context whose output iterator is written to.
   * @return Output iterator past the written text.
   */
  template <typename FormatContext>
  inline auto format(const specula::RgbSigmoidPolynomial &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ RgbSigmoidPolynomial c0={} c1={} c2={} ]", v.c0, v.c1, v.c2);
  }
};

#endif // SPECULA_UTIL_COLOR_RGB_SIGMOID_POLYNOMIAL_HPP
