/**
 * @file
 * @brief Umbrella header for Specula's colour types: RGB, XYZ, colour encodings, white balance and
 * RGB-to-spectrum uplifting.
 *
 * Include this rather than the individual `color/` headers (they are IWYU-private).
 */

#ifndef SPECULA_UTIL_COLOR_HPP
#define SPECULA_UTIL_COLOR_HPP

// IWYU pragma: begin_exports
#include "specula/util/color/color_encoding.hpp"
#include "specula/util/color/rgb.hpp"
#include "specula/util/color/rgb_sigmoid_polynomial.hpp"
#include "specula/util/color/rgb_to_spectrum_table.hpp"
#include "specula/util/color/white_balance.hpp"
#include "specula/util/color/xyz.hpp"
// IWYU pragma: end_exports

#endif // SPECULA_UTIL_COLOR_HPP
