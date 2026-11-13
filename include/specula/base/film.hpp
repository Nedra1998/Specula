#ifndef SPECULA_BASE_FILM_HPP
#define SPECULA_BASE_FILM_HPP

#include "specula/base/filter.hpp"
#include "specula/macros.hpp"
#include "specula/util/color.hpp"
#include "specula/util/image/image.hpp"
#include "specula/util/image/image_metadata.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/taggedptr.hpp"
namespace specula {
  class VisibleSurface;
  class RgbFilm;
  class GBufferFilm;
  class SpectralFilm;
  class PixelSensor;

  class Film : public TaggedPointer<RgbFilm, GBufferFilm, SpectralFilm> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: Uncomment once the ParamterDictionary and the FileLoc are implemented
    // static Film create(const std::string &name, const ParameterDirectory &parameters, Float
    // exposure_time, const CameraTransform &camera_transform, Filter filter, const FileLoc *loc,
    // Allocator alloc);

    SPECULA_CPU_GPU inline void add_sample(Point2i pfilm, SampledSpectrum l,
                                           const SampledWavelengths &lambda,
                                           const VisibleSurface &visible_surface, Float weight);
    SPECULA_CPU_GPU [[nodiscard]] inline Bounds2f sample_bounds() const;
    SPECULA_CPU_GPU [[nodiscard]] bool use_visible_surface() const;
    SPECULA_CPU_GPU void add_splat(Point2f p, SampledSpectrum v, const SampledWavelengths &lambda);
    SPECULA_CPU_GPU [[nodiscard]] inline SampledWavelengths sample_wavelengths(Float u) const;

    SPECULA_CPU_GPU [[nodiscard]] inline Point2i full_resolution() const;
    SPECULA_CPU_GPU [[nodiscard]] inline Bounds2i pixel_bounds() const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float diagonal() const;

    void write_image(ImageMetadata metadata, Float splat_scale = 1);
    SPECULA_CPU_GPU [[nodiscard]] inline Rgb to_output_rgb(SampledSpectrum l,
                                                           const SampledWavelengths &lambda) const;
    Image get_image(ImageMetadata *metadata, Float splat_scale = 1);

    SPECULA_CPU_GPU [[nodiscard]] Rgb get_pixel_rgb(Point2i p, Float splat_scale = 1) const;

    SPECULA_CPU_GPU [[nodiscard]] inline Filter get_filter() const;
    SPECULA_CPU_GPU [[nodiscard]] inline const PixelSensor *get_pixel_sensor() const;

    SPECULA_CPU_GPU inline void reset_pixel(Point2i p);

    [[nodiscard]] std::string get_filename() const;
  };
} // namespace specula

template <> struct fmt::formatter<specula::Film> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Film &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_FILM_HPP
