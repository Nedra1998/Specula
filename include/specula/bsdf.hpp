#ifndef SPECULA_BSDF_HPP
#define SPECULA_BSDF_HPP

#include "specula/base/bxdf.hpp"
#include "specula/macros.hpp"
#include "specula/util/pstd.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/vecmath.hpp"
namespace specula {
  class Bsdf {
  public:
    Bsdf() = default;
    SPECULA_CPU_GPU Bsdf(Normal3f ns, Vector3f dpdus, Bxdf bxdf)
        : bxdf(bxdf), shading_frame(Frame::from_xy(normalize(dpdus), Vector3f(ns))) {}

    SPECULA_CPU_GPU operator bool() const { return (bool)bxdf; }
    SPECULA_CPU_GPU [[nodiscard]] BxdfFlags flags() const { return bxdf.flags(); }

    SPECULA_CPU_GPU [[nodiscard]] Vector3f render_to_local(Vector3f v) const {
      return shading_frame.to_local(v);
    }
    SPECULA_CPU_GPU [[nodiscard]] Vector3f local_to_render(Vector3f v) const {
      return shading_frame.from_local(v);
    }

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum
    f(Vector3f wo_render, Vector3f wi_render, TransportMode mode = TransportMode::RADIANCE) const {
      Vector3f wi = render_to_local(wi_render), wo = render_to_local(wo_render);
      if (wo.z == 0) {
        return {};
      }
      return bxdf.f(wo, wi, mode);
    }

    template <typename Bxdf>
    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum
    f(Vector3f wo_render, Vector3f wi_render, TransportMode mode = TransportMode::RADIANCE) const {
      Vector3f wi = render_to_local(wi_render), wo = render_to_local(wo_render);
      if (wo.z == 0) {
        return {};
      }
      const Bxdf *specific_bxdf = bxdf.cast_or_nullptr<Bxdf>();
      return specific_bxdf->f(wo, wi, mode);
    }

    SPECULA_CPU_GPU [[nodiscard]] pstd::optional<BsdfSample>
    sample_f(Vector3f wo_render, Float u, Point2f u2, TransportMode mode = TransportMode::RADIANCE,
             BxdfReflTransFlags sample_flags = BxdfReflTransFlags::ALL) const {
      Vector3f wo = render_to_local(wo_render);
      if (wo.z == 0 || ((bxdf.flags() & sample_flags) == 0)) {
        return {};
      }

      pstd::optional<BsdfSample> bs = bxdf.sample_f(wo, u, u2, mode, sample_flags);
      if (!bs || !bs->f || bs->pdf == 0 || bs->wi.z == 0) {
        return {};
      }
      DASSERT_GE(bs->pdf, 0);
      LOG_DEBUG("For wo={}, ns={}, sampled f = {}, pdf = {}, ratio[0] = {}, wi = {}", wo,
                shading_frame.z, bs->f, bs->pdf, (bs->pdf > 0) ? (bs->f[0] / bs->pdf) : 0, bs->wi);
      bs->wi = local_to_render(bs->wi);
      return bs;
    }

    SPECULA_CPU_GPU [[nodiscard]] Float
    pdf(Vector3f wo_render, Vector3f wi_render, TransportMode mode = TransportMode::RADIANCE,
        BxdfReflTransFlags sample_flags = BxdfReflTransFlags::ALL) const {
      Vector3f wi = render_to_local(wi_render), wo = render_to_local(wo_render);
      if (wo.z == 0) {
        return 0;
      }
      return bxdf.pdf(wo, wi, mode, sample_flags);
    }

    template <typename Bxdf>
    SPECULA_CPU_GPU [[nodiscard]] pstd::optional<BsdfSample>
    sample_f(Vector3f wo_render, Float u, Point2f u2, TransportMode mode = TransportMode::RADIANCE,
             BxdfReflTransFlags sample_flags = BxdfReflTransFlags::ALL) const {
      Vector3f wo = render_to_local(wo_render);
      if (wo.z == 0) {
        return {};
      }

      const Bxdf *specific_bxdf = bxdf.cast<Bxdf>();
      if (!(specific_bxdf->flags() & sample_flags)) {
        return {};
      }

      pstd::optional<BsdfSample> bs = specific_bxdf->sample_f(wo, u, u2, mode, sample_flags);
      if (!bs || !bs->f || bs->pdf == 0 || bs->wi.z == 0) {
        return {};
      }
      DASSERT_GE(bs->pdf, 0);
      LOG_DEBUG("For wo={}, ns={}, sampled f = {}, pdf = {}, ratio[0] = {}, wi = {}", wo,
                shading_frame.z, bs->f, bs->pdf, (bs->pdf > 0) ? (bs->f[0] / bs->pdf) : 0, bs->wi);
      bs->wi = local_to_render(bs->wi);
      return bs;
    }

    template <typename Bxdf>
    SPECULA_CPU_GPU [[nodiscard]] Float
    pdf(Vector3f wo_render, Vector3f wi_render, TransportMode mode = TransportMode::RADIANCE,
        BxdfReflTransFlags sample_flags = BxdfReflTransFlags::ALL) const {
      Vector3f wi = render_to_local(wi_render), wo = render_to_local(wo_render);
      if (wo.z == 0) {
        return 0;
      }
      const Bxdf *specific_bxdf = bxdf.cast<Bxdf>();
      return specific_bxdf->pdf(wo, wi, mode, sample_flags);
    }

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum rho(pstd::span<const Point2f> u1,
                                                      pstd::span<const Float> uc,
                                                      pstd::span<const Point2f> u2) const {
      return bxdf.rho(u1, uc, u2);
    }
    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum
    rho(Vector3f wo_render, pstd::span<const Float> uc, pstd::span<const Point2f> u) const {
      Vector3f wo = render_to_local(wo_render);
      return bxdf.rho(wo, uc, u);
    }

    SPECULA_CPU_GPU void regularize() { bxdf.regularize(); }

  private:
    Bxdf bxdf;
    Frame shading_frame;

    friend struct fmt::formatter<Bsdf>;
  };
} // namespace specula

template <> struct fmt::formatter<specula::Bsdf> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Bsdf &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ Bsdf bxdf={} shadingFrame={} ]", v.bxdf, v.shading_frame);
  }
};

#endif // SPECULA_BSDF_HPP
