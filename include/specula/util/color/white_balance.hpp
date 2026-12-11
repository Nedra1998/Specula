/**
 * @file
 * @brief Bradford chromatic adaptation: the white-balance matrix between two white points.
 *
 * Provides the Bradford XYZ-to-LMS cone-response matrices and `white_balance`, which builds the
 * XYZ-space matrix that maps colors seen under a source white point to a target white point.
 *
 * @see https://en.wikipedia.org/wiki/Chromatic_adaptation
 */

#ifndef SPECULA_UTIL_COLOR_WHITE_BALANCE_HPP
#define SPECULA_UTIL_COLOR_WHITE_BALANCE_HPP

// IWYU pragma: private, include "specula/util/color.hpp"

#include "specula/util/color/xyz.hpp"
#include "specula/util/math.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {

  /**
   * @brief Bradford matrix from CIE XYZ to the Bradford "LMS" cone-response space.
   *
   * The linearised Bradford transform (no non-linearity on the short-wavelength channel), whose
   * rows are sharpened cone responses @f$ (\rho, \gamma, \beta) @f$.
   * @note Defined `const` in the header (internal linkage, one copy per translation unit, not
   * device accessible); pbrt declares it `extern` and defines it in `color.cpp`.
   */
  const SquareMatrix<3> LMS_FROM_XYZ{0.8951, 0.2664, -0.1614, -0.7502, 1.7135,
                                     0.0367, 0.0389, -0.0685, 1.0296};
  /**
   * @brief Inverse of @ref specula::LMS_FROM_XYZ, from Bradford LMS back to CIE XYZ.
   *
   * Stored rounded to six significant digits, so `XYZ_FROM_LMS * LMS_FROM_XYZ` is the identity
   * only to about @f$ 10^{-6} @f$.
   */
  const SquareMatrix<3> XYZ_FROM_LMS{0.986993,  -0.147054,   0.159963,  0.432305, 0.51836,
                                     0.0492912, -0.00852866, 0.0400428, 0.968487};

  /**
   * @brief Returns the XYZ-to-XYZ matrix that adapts colors from white point `src_white` to
   * `target_white`.
   *
   * A von Kries-style adaptation performed in the Bradford cone space. Both white points are lifted
   * to XYZ with luminance @f$ Y = 1 @f$, mapped to LMS by @f$ M = @f$ @ref specula::LMS_FROM_XYZ,
   * and each cone response is scaled independently by the ratio of the target to the source white:
   * @f[
   *   W = M^{-1}\, \operatorname{diag}\!\left(\frac{L_t}{L_s}, \frac{M_t}{M_s},
   *       \frac{S_t}{S_s}\right) M,
   * @f]
   * so that @f$ W\, \text{XYZ}_s = \text{XYZ}_t @f$. Intended for the film's pixel sensor,
   * to white balance captured XYZ values to the output color space's white point.
   *
   * @param src_white Source white point as CIE xy chromaticity.
   * @param target_white Target white point as CIE xy chromaticity.
   * @return The 3x3 adaptation matrix, applied to XYZ column vectors.
   * @pre Both white points have `y != 0` (otherwise `Xyz::from_xyY` returns black and the
   * division by the source LMS response is by zero).
   */
  inline SquareMatrix<3> white_balance(Point2f src_white, Point2f target_white) {
    Xyz src_xyz = Xyz::from_xyY(src_white), dst_xyz = Xyz::from_xyY(target_white);
    auto src_lms = LMS_FROM_XYZ * src_xyz, dst_lms = LMS_FROM_XYZ * dst_xyz;

    SquareMatrix<3> lms_correct = SquareMatrix<3>::diag(
        dst_lms[0] / src_lms[0], dst_lms[1] / src_lms[1], dst_lms[2] / src_lms[2]);
    return XYZ_FROM_LMS * lms_correct * LMS_FROM_XYZ;
  }
} // namespace specula

#endif // SPECULA_UTIL_COLOR_WHITE_BALANCE_HPP
