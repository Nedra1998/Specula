#ifndef SPECULA_BASE_MEDIUM_HPP
#define SPECULA_BASE_MEDIUM_HPP

#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/memory.hpp"
#include "specula/util/pstd.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/taggedptr.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  class Ray;

  class HgPhaseFunction;

  class HomogeneousMedium;
  class GridMedium;
  class RgbGridMedium;
  class CloudMedium;
  class NanoVdbMedium;

  struct MediumProperties;

  class HomogeneousMajorantIterator;
  class DdaMajorantIterator;

  struct PhaseFunctionSample {
    Float p{};
    Vector3f wi;
    Float pdf{};
  };

  struct RayMajorantSegment {
    Float tmin{}, tmax{};
    SampledSpectrum sigma_maj;
  };

  class PhaseFunction : public TaggedPointer<HgPhaseFunction> {
  public:
    using TaggedPointer::TaggedPointer;

    SPECULA_CPU_GPU [[nodiscard]] inline Float p(Vector3f wo, Vector3f wi) const;
    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<PhaseFunctionSample>
    sample_p(Vector3f wo, Point2f u) const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float pdf(Vector3f wo, Vector3f wi) const;
  };

  class RayMajorantIterator
      : public TaggedPointer<HomogeneousMajorantIterator, DdaMajorantIterator> {
  public:
    using TaggedPointer::TaggedPointer;

    SPECULA_CPU_GPU pstd::optional<RayMajorantSegment> next();
  };

  class Medium : public TaggedPointer<HomogeneousMedium, GridMedium, RgbGridMedium, CloudMedium,
                                      NanoVdbMedium> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: Implement once we3 have Parameter dictonary and file loc
    // static Medium create(const std::string &name, const ParamterDictonary &parameters,
    //                      const Transform &render_from_medium, const FileLoc *loc, Allocator
    //                      alloc);

    SPECULA_CPU_GPU [[nodiscard]] bool is_emissive() const;
    SPECULA_CPU_GPU [[nodiscard]] MediumProperties
    sample_point(Point3f p, const SampledWavelengths &lambda) const;
    RayMajorantIterator sample_ray(Ray ray, Float tmax, const SampledWavelengths &lambda,
                                   ScratchBuffer &buf) const;
  };

  struct MediumInterface {
    MediumInterface() = default;

    SPECULA_CPU_GPU MediumInterface(Medium medium) : inside(medium), outside(medium) {}
    SPECULA_CPU_GPU MediumInterface(Medium inside, Medium outside)
        : inside(inside), outside(outside) {}

    SPECULA_CPU_GPU [[nodiscard]] bool is_medium_transition() const { return inside != outside; }

    Medium inside, outside;
  };
} // namespace specula

template <> struct fmt::formatter<specula::RayMajorantSegment> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::RayMajorantSegment &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ RayMajorantSegment tMin={} tMax={} sigmaMaj={} ]", v.tmin,
                     v.tmax, v.sigma_maj);
  }
};

template <> struct fmt::formatter<specula::PhaseFunction> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::PhaseFunction &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

template <> struct fmt::formatter<specula::RayMajorantIterator> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::RayMajorantIterator &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

template <> struct fmt::formatter<specula::Medium> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Medium &v, FormatContext &ctx) const {
    // TODO: Uncomment formatting for medium types once they are implemented
    return format_to(ctx.out(), "(nullptr)");
    // if (!v.ptr()) {
    //   return format_to(ctx.out(), "(nullptr)");
    // }
    // auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    // return v.dispatch_cpu(ts);
  }
};

template <> struct fmt::formatter<specula::MediumInterface> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::MediumInterface &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ MediumInterface inside={} outside={} ]", v.inside, v.outside);
  }
};

#endif // SPECULA_BASE_MEDIUM_HPP
