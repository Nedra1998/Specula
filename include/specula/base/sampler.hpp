#ifndef SPECULA_BASE_SAMPLER_HPP
#define SPECULA_BASE_SAMPLER_HPP

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/taggedptr.hpp"
#include "specula/util/vecmath.hpp"
namespace specula {
  class HaltonSampler;
  class PaddedSobolSampler;
  class Pmj02bnSampler;
  class IndependentSampler;
  class SobolSampler;
  class StratifiedSampler;
  class ZSobolSampler;
  class MltSampler;
  class DebugMltSampler;

  class Sampler : public TaggedPointer<Pmj02bnSampler, IndependentSampler, StratifiedSampler,
                                       HaltonSampler, PaddedSobolSampler, SobolSampler,
                                       ZSobolSampler, MltSampler, DebugMltSampler> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: Implement once we have Parameter dictonary and file loc
    // static Sampler create(const std::string &name, const ParamaterDictionary &parameters,
    //                       Point2i full_resolution, const FileLoc *loc, Allocator alloc);

    SPECULA_CPU_GPU [[nodiscard]] inline int samples_per_pixel() const;
    SPECULA_CPU_GPU inline void start_pixel_sample(Point2i p, int sample_index, int dimension = 0);

    SPECULA_CPU_GPU inline Float get_1d();
    SPECULA_CPU_GPU inline Point2f get_2d();
    SPECULA_CPU_GPU inline Point2f get_pixel_2d();

    Sampler clone(Allocator alloc = {});
  };

} // namespace specula

template <> struct fmt::formatter<specula::Sampler> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Sampler &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_SAMPLER_HPP
