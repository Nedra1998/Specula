#ifndef SPECULA_BASE_CAMERA_HPP
#define SPECULA_BASE_CAMERA_HPP

#include "specula/base/film.hpp"
#include "specula/macros.hpp"
#include "specula/util/image/image_metadata.hpp"
#include "specula/util/pstd.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/taggedptr.hpp"

namespace specula {
  struct CameraRay;
  struct CameraRayDifferential;
  struct CameraWiSample;

  class CameraTransform;

  class PerspectiveCamera;
  class OrthogrpahicCamera;
  class SphericalCamera;
  class RealisticCamera;

  class Ray;
  class Interaction;

  struct CameraSample {
    Point2f pfilm;
    Point2f plense;
    Float time = 0;
    Float filter_weight = 1;
  };

  class Camera : public TaggedPointer<PerspectiveCamera, OrthogrpahicCamera, SphericalCamera,
                                      RealisticCamera> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: Uncomment once the ParamterDictionary and the FileLoc are implemented
    // static Camera create(const std::string &name, const ParameterDictionary &parameters, Mediaum
    // media, const CameraTransform & camera_transform, Film film, const FileLoc*loc, Allocator
    // alloc);

    SPECULA_CPU_GPU inline pstd::optional<CameraRay> generate_ray(CameraSample sample,
                                                                  SampledWavelengths &lambda) const;
    SPECULA_CPU_GPU pstd::optional<CameraRayDifferential>
    generate_ray_differential(CameraSample sample, SampledWavelengths &lambda) const;

    SPECULA_CPU_GPU [[nodiscard]] inline Film get_film() const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float sample_time(Float u) const;

    void init_metadata(ImageMetadata *metadata) const;
    SPECULA_CPU_GPU [[nodiscard]] inline const CameraTransform &get_camera_transform() const;

    SPECULA_CPU_GPU void approximate_dp_dxy(Point3f p, Normal3f n, Float time,
                                            int samples_per_pixel, Vector3f *dpdx,
                                            Vector3f *dpdy) const;
    SPECULA_CPU_GPU SampledSpectrum we(const Ray &ray, SampledWavelengths &lambda,
                                       Point2f *praster_out = nullptr) const;

    SPECULA_CPU_GPU void pdf_we(const Ray &ray, Float *pdf_pos, Float *pdf_dir) const;

    SPECULA_CPU_GPU pstd::optional<CameraWiSample> sample_wi(const Interaction &ref, Point2f u,
                                                             SampledWavelengths &lambda) const;
  };
} // namespace specula

template <> struct fmt::formatter<specula::CameraSample> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::CameraSample &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ CameraSample pFilm={} pLense={} time={} filterWeight={} ]",
                     v.pfilm, v.plense, v.time, v.filter_weight);
  }
};

template <> struct fmt::formatter<specula::Camera> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Camera &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_CAMERA_HPP
