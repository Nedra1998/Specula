#ifndef SPECULA_BASE_TEXTURE_HPP
#define SPECULA_BASE_TEXTURE_HPP

#include "specula/macros.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/taggedptr.hpp"

namespace specula {
  struct TextureEvalContext;

  class FloatConstantTexture;
  class FloatBilerpTexture;
  class FloatCheckerboardTexture;
  class FloatDotsTexture;
  class FbmTexture;
  class GpuFloatImageTexture;
  class FloatImageTexture;
  class FloatMixTexture;
  class FloatDirectionMixTexture;
  class FloatPtexTexture;
  class GpuFloatPtexTexture;
  class FloatScaledTexture;
  class WindyTexture;
  class WrinkledTexture;

  class RgbConstantTexture;
  class RgbReflectanceConstantTexture;
  class SpectrumConstantTexture;
  class SpectrumBilerpTexture;
  class SpectrumCheckerboardTexture;
  class SpectrumImageTexture;
  class GpuSpectrumImageTexture;
  class MarbleTexture;
  class SpectrumMixTexture;
  class SpectrumDirectionMixTexture;
  class SpectrumDotsTexture;
  class SpectrumPtexTexture;
  class GpuSpectrumPtexTexture;
  class SpectrumScaledTexture;

  class FloatTexture
      : public TaggedPointer<FloatImageTexture, GpuFloatImageTexture, FloatMixTexture,
                             FloatDirectionMixTexture, FloatScaledTexture, FloatConstantTexture,
                             FloatBilerpTexture, FloatCheckerboardTexture, FloatDotsTexture,
                             FbmTexture, FloatPtexTexture, GpuFloatPtexTexture, WindyTexture,
                             WrinkledTexture> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: implement once we have the parameter dictionary and the FileLoc
    // static FloatTexture create(const std::string &name, const Transform &rander_from_texture,
    //                            const TextureParameterDiectionary &parameters, const FileLoc *loc,
    //                            Allocator alloc, bool gpu);

    SPECULA_CPU_GPU [[nodiscard]] inline Float evaluate(TextureEvalContext ctx) const;
  };

  class SpectrumTexture
      : public TaggedPointer<SpectrumImageTexture, GpuSpectrumImageTexture, SpectrumMixTexture,
                             SpectrumDirectionMixTexture, SpectrumScaledTexture,
                             SpectrumConstantTexture, SpectrumBilerpTexture,
                             SpectrumCheckerboardTexture, MarbleTexture, SpectrumDotsTexture,
                             SpectrumPtexTexture, GpuSpectrumPtexTexture> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: Implement once we have the ParameterDiectionary
    // static SpectrumTexture create(const std::string &name, const Transform &render_from_texture,
    // const TextureParameterDictionary &parameters, SpectrumType spectrum_type, const FileLoc *loc,
    // Allocator alloc, bool gpu);

    SPECULA_CPU_GPU [[nodiscard]] inline SampledSpectrum evaluate(TextureEvalContext ctx,
                                                                  SampledWavelengths lambda) const;
  };

} // namespace specula

template <> struct fmt::formatter<specula::FloatTexture> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::FloatTexture &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

template <> struct fmt::formatter<specula::SpectrumTexture> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::SpectrumTexture &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_TEXTURE_HPP
