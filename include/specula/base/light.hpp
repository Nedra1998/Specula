#ifndef SPECULA_BASE_LIGHT_HPP
#define SPECULA_BASE_LIGHT_HPP

#include <cstdint>

#include "specula/base/camera.hpp"
#include "specula/macros.hpp"
#include "specula/util/pstd.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/taggedptr.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  enum class LightType : uint8_t { DELTA_POSITION, DELTA_DIRECTION, AREA, INFINITE };

  class PointLight;
  class DistantLight;
  class ProjectionLight;
  class GoniometricLight;
  class DiffuseAreaLight;
  class UniformInfiniteLight;
  class ImageInfiniteLight;
  class PortlalImageInfiniteLight;
  class SpotLight;

  class LightSampleContext;
  class LightBounds;
  class CompactLightBOunds;
  struct LightLiSample;
  struct LightLeSample;

  class Light : public TaggedPointer<PointLight, DistantLight, ProjectionLight, GoniometricLight,
                                     SpotLight, DiffuseAreaLight, UniformInfiniteLight,
                                     ImageInfiniteLight, PortlalImageInfiniteLight> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: uncomment once the arguments are implemented
    // static Light create(const std::string &name, const ParameterDictionary &parameters,
    //                     const Transform &render_from_light, const CameraTransform
    //                     &camera_transform, Medium outside_medium, const FileLoc *loc, Allocator
    //                     alloc);
    // static Light create_area(const std::string &name, const ParameterDictionary &parameters,
    //                          const Transform &render_from_light,
    //                          const CameraTransform &camera_transform,
    //                          const MediaumInterface &medium_interface, const Shape &shape,
    //                          FloatTexture alpha, const FileLoc *loc, Allocator alloc);

    [[nodiscard]] SampledSpectrum phi(SampledWavelengths lambda) const;
    SPECULA_CPU_GPU [[nodiscard]] inline LightType type() const;

    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<LightLiSample>
    sample_li(LightSampleContext ctx, Point2f u, SampledWavelengths lambda,
              bool allow_incomplete_pdf = false) const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float pdf_li(LightSampleContext ctx, Vector3f wi,
                                                      bool allow_incomplete_pdf = false) const;

    SPECULA_CPU_GPU [[nodiscard]] inline SampledSpectrum
    l(Point2f p, Normal3f n, Point2f uv, Vector3f w, const SampledWavelengths &lambda) const;
    SPECULA_CPU_GPU [[nodiscard]] inline SampledSpectrum ll(const Ray &ray,
                                                            const SampledWavelengths &lambda) const;

    void preprocess(const Bounds3f &scene_bounds);
    [[nodiscard]] pstd::optional<LightBounds> bounds() const;

    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<LightLeSample>
    sample_le(Point2f u1, Point2f u2, SampledWavelengths lambda, Float time) const;
    SPECULA_CPU_GPU void pdf_le(const Ray &ray, Float *pdf_pos, Float *pdf_dir) const;

    SPECULA_CPU_GPU void pdf_le(const Interaction *inter, Vector3f w, Float *pdf_pos,
                                Float *pdf_dir) const;
  };
} // namespace specula

template <> struct fmt::formatter<specula::Light> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Light &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_LIGHT_HPP
