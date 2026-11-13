#ifndef SPECULA_BASE_LIGHT_SAMPLER_HPP
#define SPECULA_BASE_LIGHT_SAMPLER_HPP

#include "specula/base/light.hpp"
#include "specula/macros.hpp"
#include "specula/util/taggedptr.hpp"
namespace specula {
  class UniformLightSampler;
  class PowerLightSampler;
  class BvhLightSampler;
  class ExhaustiveLightSampler;

  struct SampledLight {
    Light light;
    Float p = 0;
  };

  class LightSampler : public TaggedPointer<UniformLightSampler, PowerLightSampler,
                                            ExhaustiveLightSampler, BvhLightSampler> {
  public:
    using TaggedPointer::TaggedPointer;

    static LightSampler create(const std::string &name, pstd::span<const Light> lights,
                               Allocator alloc);

    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<SampledLight>
    sample(const LightSampleContext &ctx, Float u) const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float pmf(const LightSampleContext &ctx,
                                                   Light light) const;
    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<SampledLight> sample(Float u) const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float pmf(Light light) const;
  };
} // namespace specula

template <> struct fmt::formatter<specula::SampledLight> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::SampledLight &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ SampledLight light={} p={} ]", v.light, v.p);
  }
};

template <> struct fmt::formatter<specula::LightSampler> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::LightSampler &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_LIGHT_SAMPLER_HPP
