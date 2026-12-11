#ifndef SPECULA_OPTIONS_HPP
#define SPECULA_OPTIONS_HPP

#include <cstdint>

#include "macros.hpp"

namespace specula {
  enum class RenderingCoordinateSystem : uint8_t { CAMERA, CAMERA_WORLD, WORLD };

  struct BasicSpeculaOptions {
    int seed = 0;
    bool quiet = false;
    bool disable_pixel_jitter = false;
    bool disable_wavelength_jitter = false;
    bool disable_texture_filtering = false;
    bool disable_image_textures = false;
    bool force_diffuse = false;
    bool use_gpu = false;
    bool wavefront = false;
    bool interactive = false;
    bool fullscreen = false;
    RenderingCoordinateSystem rendering_space = RenderingCoordinateSystem::CAMERA_WORLD;
  };

  struct SpeculaOptions : BasicSpeculaOptions {
    unsigned n_threads = 0;
  };

  extern SpeculaOptions *OPTIONS;

  SPECULA_CPU_GPU inline const BasicSpeculaOptions &get_options() { return *OPTIONS; }
} // namespace specula

#endif // SPECULA_OPTIONS_HPP
