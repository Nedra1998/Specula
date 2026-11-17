#ifndef SPECULA_INTERACTION_HPP
#define SPECULA_INTERACTION_HPP

#include "specula/base/bssrdf.hpp"
#include "specula/base/bxdf.hpp"
#include "specula/base/camera.hpp"
#include "specula/base/light.hpp"
#include "specula/base/material.hpp"
#include "specula/base/medium.hpp"
#include "specula/base/sampler.hpp"
#include "specula/macros.hpp"
#include "specula/ray.hpp"
#include "specula/util/memory.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  class SurfaceInteraction;
  class MediumInteraction;

  class Interaction {
  public:
    Interaction() = default;

    SPECULA_CPU_GPU Interaction(Point3fi pi, Normal3f n, Point2f uv, Vector3f wo, Float time)
        : pi(pi), n(n), uv(uv), wo(normalize(wo)), time(time) {}

    SPECULA_CPU_GPU Interaction(Point3f p, Vector3f wo, Float time, Medium medium)
        : pi(p), time(time), wo(wo), medium(medium) {}
    SPECULA_CPU_GPU Interaction(Point3f p, Normal3f n, Float time, Medium medium)
        : pi(p), time(time), n(n), medium(medium) {}
    SPECULA_CPU_GPU Interaction(Point3f p, Point2f uv) : pi(p), uv(uv) {}
    SPECULA_CPU_GPU Interaction(const Point3fi &pi, Normal3f n, Float time = 0, Point2f uv = {})
        : pi(pi), n(n), uv(uv), time(time) {}
    SPECULA_CPU_GPU Interaction(const Point3fi &pi, Normal3f n, Point2f uv)
        : pi(pi), n(n), uv(uv) {}
    SPECULA_CPU_GPU Interaction(Point3f p, Float time, Medium medium)
        : pi(p), time(time), medium(medium) {}
    SPECULA_CPU_GPU Interaction(Point3f p, const MediumInterface *medium_interface)
        : pi(p), medium_interface(medium_interface) {}
    SPECULA_CPU_GPU Interaction(Point3f p, Float time, const MediumInterface *medium_interface)
        : pi(p), time(time), medium_interface(medium_interface) {}

    SPECULA_CPU_GPU [[nodiscard]] Point3f p() const { return Point3f(pi); }
    SPECULA_CPU_GPU [[nodiscard]] bool is_surface_interaction() const {
      return n != Normal3f(0, 0, 0);
    }
    SPECULA_CPU_GPU [[nodiscard]] bool is_medium_interaction() const {
      return !is_surface_interaction();
    }

    SPECULA_CPU_GPU [[nodiscard]] const SurfaceInteraction &as_surface() const {
      ASSERT(is_surface_interaction());
      return (const SurfaceInteraction &)*this;
    }

    SPECULA_CPU_GPU SurfaceInteraction &as_surface() {
      ASSERT(is_surface_interaction());
      return (SurfaceInteraction &)*this;
    }

    SPECULA_CPU_GPU [[nodiscard]] const MediumInteraction &as_medium() const {
      ASSERT(is_medium_interaction());
      return (const MediumInteraction &)*this;
    }

    SPECULA_CPU_GPU MediumInteraction &as_medium() {
      ASSERT(is_medium_interaction());
      return (MediumInteraction &)*this;
    }

    SPECULA_CPU_GPU [[nodiscard]] Medium get_medium(Vector3f w) const {
      if (medium_interface != nullptr) {
        return dot(w, n) > 0 ? medium_interface->outside : medium_interface->inside;
      }
      return medium;
    }

    SPECULA_CPU_GPU [[nodiscard]] Medium get_medium() const {
      if (medium_interface != nullptr) {
        DASSERT_EQ(medium_interface->inside, medium_interface->outside);
      }
      return (medium_interface != nullptr) ? medium_interface->inside : medium;
    }

    SPECULA_CPU_GPU [[nodiscard]] Point3f offset_ray_origin(Vector3f w) const {
      return specula::offset_ray_origin(pi, n, w);
    }
    SPECULA_CPU_GPU [[nodiscard]] Point3f offset_ray_origin(Point3f pt) const {
      return offset_ray_origin(pt - p());
    }

    SPECULA_CPU_GPU [[nodiscard]] RayDifferential spawn_ray(Vector3f d) const {
      return {offset_ray_origin(d), d, time, get_medium(d)};
    }

    SPECULA_CPU_GPU [[nodiscard]] Ray spawn_ray_to(Point3f pto) const {
      Ray r = specula::spawn_ray_to(pi, n, time, pto);
      r.medium = get_medium(r.d);
      return r;
    }
    SPECULA_CPU_GPU [[nodiscard]] Ray spawn_ray_to(const Interaction &it) const {
      Ray r = specula::spawn_ray_to(pi, n, time, it.pi, it.n);
      r.medium = get_medium(r.d);
      return r;
    }

    Point3fi pi;
    Float time = 0;
    Vector3f wo;
    Normal3f n;
    Point2f uv;
    const MediumInterface *medium_interface = nullptr;
    Medium medium = nullptr;
  };

  class MediumInteraction : public Interaction {
  public:
    SPECULA_CPU_GPU MediumInteraction() : phase(nullptr) {}
    SPECULA_CPU_GPU MediumInteraction(Point3f p, Vector3f wo, Float time, Medium medium,
                                      PhaseFunction phase)
        : Interaction(p, wo, time, medium), phase(phase) {}

    PhaseFunction phase;
  };

  class SurfaceInteraction : public Interaction {
  public:
    using Interaction::spawn_ray;

    SurfaceInteraction() = default;

    SPECULA_CPU_GPU SurfaceInteraction(Point3fi pi, Point2f uv, Vector3f wo, Vector3f dpdu,
                                       Vector3f dpdv, Normal3f dndu, Normal3f dndv, Float time,
                                       bool flip_normal)
        : Interaction(pi, Normal3f(normalize(cross(dpdu, dpdv))), uv, wo, time), dpdu(dpdu),
          dpdv(dpdv), dndu(dndu), dndv(dndv) {
      shading = {.n = n, .dpdu = dpdu, .dpdv = dpdv, .dndu = dndu, .dndv = dndv};
      if (flip_normal) {
        n *= -1;
        shading.n *= -1;
      }
    }

    SPECULA_CPU_GPU SurfaceInteraction(Point3fi pi, Point2f uv, Vector3f wo, Vector3f dpdu,
                                       Vector3f dpdv, Normal3f dndu, Normal3f dndv, Float time,
                                       bool flip_normal, int face_index)
        : SurfaceInteraction(pi, uv, wo, dpdu, dpdv, dndu, dndv, time, flip_normal) {
      this->face_index = face_index;
    }

    SPECULA_CPU_GPU void set_shading_geometry(Normal3f ns, Vector3f dpdus, Vector3f dpdvs,
                                              Normal3f dndus, Normal3f dndvs,
                                              bool orientation_is_authoritative) {
      shading.n = ns;
      DASSERT_NE(shading.n, Normal3f(0, 0, 0));
      if (orientation_is_authoritative) {
        n = face_forward(n, shading.n);
      } else {
        shading.n = face_forward(shading.n, n);
      }

      shading.dpdu = dpdus;
      shading.dpdv = dpdvs;
      shading.dndu = dndus;
      shading.dndv = dndvs;
      while (length_squared(shading.dpdu) > 1e16f || length_squared(shading.dpdv) > 1e16f) {
        shading.dpdu /= 1e8f;
        shading.dpdv /= 1e8f;
      }
    }

    void sest_intersection_properties(Material material, Light area_light,
                                      const MediumInterface *prim_medium_interface,
                                      Medium ray_medium) {
      this->material = material;
      this->area_light = area_light;
      ASSERT_GE(dot(n, shading.n), 0.0);
      if ((prim_medium_interface != nullptr) && prim_medium_interface->is_medium_transition()) {
        medium_interface = prim_medium_interface;
      } else {
        medium = ray_medium;
      }
    }

    SPECULA_CPU_GPU void compute_differentials(const RayDifferential &ray, Camera camera,
                                               int samples_per_pixel);
    SPECULA_CPU_GPU void skip_intersection(RayDifferential *ray, Float t) const;

    SPECULA_CPU_GPU [[nodiscard]] RayDifferential spawn_ray(const RayDifferential &rayi,
                                                            const Bsdf &bsdf, Vector3f wi,
                                                            BxdfFlags flags, Float eta) const;

    Bsdf get_bsdf(const RayDifferential &ray, SampledWavelengths &lambda, Camera camera,
                  ScratchBuffer &scratch_buffer, Sampler sampler);
    Bssrdf get_bssrdf(const RayDifferential &ray, SampledWavelengths &lambda, Camera camera,
                      ScratchBuffer &scratch_buffer);

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum le(Vector3f w,
                                                     const SampledWavelengths &lambda) const;

    Vector3f dpdu, dpdv;
    Normal3f dndu, dndv;

    struct {
      Normal3f n;
      Vector3f dpdu, dpdv;
      Normal3f dndu, dndv;
    } shading;

    int face_index = 0;
    Material material;
    Light area_light;
    Vector3f dpdx, dpdy;
    Float dudx = 0, dvdx = 0, dudy = 0, dvdy = 0;
  };
} // namespace specula

template <> struct fmt::formatter<specula::Interaction> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Interaction &v, FormatContext &ctx) const {
    return format_to(ctx.out(),
                     "[ Interaction pi={} n={} uv={} wo={} time={} medium={} mediumInterface={} ]",
                     v.pi, v.n, v.uv, v.wo, v.time, v.medium,
                     v.medium_interface ? fmt::format("{}", *v.medium_interface) : "(nullptr)");
  }
};

template <> struct fmt::formatter<specula::MediumInteraction> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::MediumInteraction &v, FormatContext &ctx) const {
    return format_to(ctx.out(),
                     "[ MediumInteraction pi={} n={} uv={} wo={} time={} medium={} "
                     "mediumInterface={} phase={} ]",
                     v.pi, v.n, v.uv, v.wo, v.time, v.medium,
                     v.medium_interface ? fmt::format("{}", *v.medium_interface) : "(nullptr)",
                     v.phase);
  }
};

template <> struct fmt::formatter<specula::SurfaceInteraction> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::SurfaceInteraction &v, FormatContext &ctx) const {
    return format_to(ctx.out(),
                     "[ SurfaceInteraction pi={} n={} uv={} wo={} time={} medium={} "
                     "mediumInterface={} dpdu={} dpdv={} dndu={} dndv={} shading={{ n={} dpdu={} "
                     "dpdv={} dndu={} dndv={} }} material={} areaLight={} dpdx={} dpdy={} dudx={} "
                     "dvdx={} dudy={} dvdy={} faceIndex={} ]",
                     v.pi, v.n, v.uv, v.wo, v.time, v.medium,
                     v.medium_interface ? fmt::format("{}", *v.medium_interface) : "(nullptr)",
                     v.dpdu, v.dpdv, v.dndu, v.dndv, v.shading.n, v.shading.dpdu, v.shading.dpdv,
                     v.shading.dndu, v.shading.dndv, v.material, v.area_light, v.dpdx, v.dpdy,
                     v.dudx, v.dvdx, v.dudy, v.dvdy, v.face_index);
  }
};

#endif // SPECULA_INTERACTION_HPP
