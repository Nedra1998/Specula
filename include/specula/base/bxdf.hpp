#ifndef SPECULA_BASE_BXDF_HPP
#define SPECULA_BASE_BXDF_HPP

#include <cstdint>

#include <fmt/base.h>
#include <magic_enum/magic_enum.hpp>
#include <magic_enum/magic_enum_bitwise.hpp>
#include <magic_enum/magic_enum_flags.hpp>

#include "specula/macros.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  struct MeasuredBxdfData;

  class DiffuseBxdf;
  class DiffuseTransmissionBxdf;
  class DielectricBxdf;
  class ThinDielectricBxdf;
  class HairBxdf;
  class MeasuredBxdf;
  class ConductorBxdf;
  class NormalizedFresnelBxdf;
  class CoatedDiffuseBxdf;
  class CoatedConductorBxdf;

  enum class BxdfReflTransFlags : uint8_t {
    UNSET = 0,
    REFLECTION = 1 << 0,
    TRANSMISSION = 1 << 1,
    ALL = REFLECTION | TRANSMISSION,
  };

  MAGIC_ENUM_DEFINE_BITWISE_OPERATORS(BxdfReflTransFlags);

  enum class BxdfFlags : uint8_t {
    UNSET = 0,
    REFLECTION = 1 << 0,
    TRANSMISSION = 1 << 1,
    DIFFUSE = 1 << 2,
    GLOSSY = 1 << 3,
    SPECULAR = 1 << 4,
    DIFFUSE_REFLECTION = DIFFUSE | REFLECTION,
    DIFFUSE_TRANSMISSION = DIFFUSE | TRANSMISSION,
    GLOSSY_REFLECTION = GLOSSY | REFLECTION,
    GLOSSY_TRANSMISSION = GLOSSY | TRANSMISSION,
    SPECULAR_REFLECTION = SPECULAR | REFLECTION,
    SPECULA_TRANSMISSION = SPECULAR | TRANSMISSION,
    ALL = DIFFUSE | GLOSSY | SPECULAR | REFLECTION | TRANSMISSION,
  };

  MAGIC_ENUM_DEFINE_BITWISE_OPERATORS(BxdfFlags);

  SPECULA_CPU_GPU inline int operator&(BxdfFlags a, BxdfReflTransFlags b) {
    return (int)a & (int)b;
  }

  SPECULA_CPU_GPU inline bool is_reflective(BxdfFlags f) {
    return (f & BxdfFlags::REFLECTION) != BxdfFlags::UNSET;
  }
  SPECULA_CPU_GPU inline bool is_transmissive(BxdfFlags f) {
    return (f & BxdfFlags::TRANSMISSION) != BxdfFlags::UNSET;
  }
  SPECULA_CPU_GPU inline bool is_diffuse(BxdfFlags f) {
    return (f & BxdfFlags::DIFFUSE) != BxdfFlags::UNSET;
  }
  SPECULA_CPU_GPU inline bool is_glossy(BxdfFlags f) {
    return (f & BxdfFlags::GLOSSY) != BxdfFlags::UNSET;
  }
  SPECULA_CPU_GPU inline bool is_specular(BxdfFlags f) {
    return (f & BxdfFlags::SPECULAR) != BxdfFlags::UNSET;
  }
  SPECULA_CPU_GPU inline bool is_non_specular(BxdfFlags f) {
    return (f & (BxdfFlags::DIFFUSE | BxdfFlags::GLOSSY)) != BxdfFlags::UNSET;
  }

  enum class TransportMode : uint8_t { RADIANCE, IMPORTANCE };

  SPECULA_CPU_GPU inline TransportMode operator!(TransportMode mode) {
    return (mode == TransportMode::RADIANCE) ? TransportMode::IMPORTANCE : TransportMode::RADIANCE;
  }

  struct BsdfSample {
    BsdfSample() = default;

    SPECULA_CPU_GPU BsdfSample(SampledSpectrum f, Vector3f wi, Float pdf, BxdfFlags flags,
                               Float eta = 1, bool pdf_is_proportional = false)
        : f(f), wi(wi), pdf(pdf), flags(flags), eta(eta), pdf_is_proportional(pdf_is_proportional) {
    }

    SPECULA_CPU_GPU inline bool is_reflection() const { return specula::is_reflective(flags); }
    SPECULA_CPU_GPU inline bool is_transmission() const { return specula::is_transmissive(flags); }
    SPECULA_CPU_GPU inline bool is_diffuse() const { return specula::is_diffuse(flags); }
    SPECULA_CPU_GPU inline bool is_glossy() const { return specula::is_glossy(flags); }
    SPECULA_CPU_GPU inline bool is_specular() const { return specula::is_specular(flags); }

    SampledSpectrum f;
    Vector3f wi;
    Float pdf = 0;
    BxdfFlags flags;
    Float eta = 1;
    bool pdf_is_proportional = false;
  };

  class Bxdf : public TaggedPointer<DiffuseTransmissionBxdf, DiffuseBxdf, CoatedDiffuseBxdf,
                                    CoatedConductorBxdf, DielectricBxdf, ThinDielectricBxdf,
                                    HairBxdf, MeasuredBxdf, ConductorBxdf, NormalizedFresnelBxdf> {
  public:
    using TaggedPointer::TaggedPointer;

    SPECULA_CPU_GPU inline BxdfFlags flags() const;
    SPECULA_CPU_GPU inline SampledSpectrum f(Vector3f wo, Vector3f wi, TransportMode mode) const;

    SPECULA_CPU_GPU inline pstd::optional<BsdfSample>
    sample_f(Vector3f wo, Float uc, Point2f u, TransportMode mode = TransportMode::RADIANCE,
             BxdfReflTransFlags sample_flags = BxdfReflTransFlags::ALL) const;
    SPECULA_CPU_GPU inline Float
    pdf(Vector3f wo, Vector3f wi, TransportMode mode,
        BxdfReflTransFlags sample_flags = BxdfReflTransFlags::ALL) const;

    SPECULA_CPU_GPU SampledSpectrum rho(Vector3f wo, pstd::span<const Float> uc,
                                        pstd::span<const Point2f> u2) const;
    SampledSpectrum rho(pstd::span<const Point2f> u1, pstd::span<const Float> uc2,
                        pstd::span<const Point2f> u2) const;

    SPECULA_CPU_GPU inline void regularize();
  };

} // namespace specula

template <> struct fmt::formatter<specula::BxdfReflTransFlags> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::BxdfReflTransFlags &v, FormatContext &ctx) const {
    return format_to(ctx.out(), magic_enum::enum_flags_name(v));
  }
};

template <> struct fmt::formatter<specula::BxdfFlags> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::BxdfFlags &v, FormatContext &ctx) const {
    return format_to(ctx.out(), magic_enum::enum_flags_name(v));
  }
};

template <> struct fmt::formatter<specula::TransportMode> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::TransportMode &v, FormatContext &ctx) const {
    return format_to(ctx.out(), magic_enum::enum_name(v));
  }
};

template <> struct fmt::formatter<specula::BsdfSample> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::BsdfSample &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ BsdfSample f={} wi={} pdf={} flags={} ]", v.f, v.wi, v.pdf,
                     v.flags);
  }
};

template <> struct fmt::formatter<specula::Bxdf> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Bxdf &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_BXDF_HPP
