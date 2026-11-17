#ifndef SPECULA_RAY_HPP
#define SPECULA_RAY_HPP

#include "specula/base/medium.hpp"
#include "specula/macros.hpp"
#include "specula/util/float.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  class Ray {
  public:
    Ray() = default;
    SPECULA_CPU_GPU Ray(Point3f o, Vector3f d, Float time = 0.0f, Medium medium = nullptr)
        : o(o), d(d), time(time), medium(medium) {}

    SPECULA_CPU_GPU [[nodiscard]] inline bool has_nan() const { return o.has_nan() || d.has_nan(); }

    SPECULA_CPU_GPU inline Point3f operator()(Float t) const { return o + d * t; }

    Point3f o;
    Vector3f d;
    Float time = 0;
    Medium medium = nullptr;
  };

  class RayDifferential : public Ray {
  public:
    RayDifferential() = default;
    SPECULA_CPU_GPU RayDifferential(Point3f o, Vector3f d, Float time = 0.0f,
                                    Medium medium = nullptr)
        : Ray(o, d, time, medium) {}

    SPECULA_CPU_GPU explicit RayDifferential(const Ray &ray) : Ray(ray) {}

    SPECULA_CPU_GPU [[nodiscard]] inline bool has_nan() const {
      return Ray::has_nan() ||
             (has_differentials && (rx_origin.has_nan() || ry_origin.has_nan() ||
                                    rx_direction.has_nan() || ry_direction.has_nan()));
    }

    inline void scale_differentials(Float s) {
      rx_origin = o + (rx_origin - o) * s;
      ry_origin = o + (ry_origin - o) * s;
      rx_direction = d + (rx_direction - d) * s;
      ry_direction = d + (ry_direction - d) * s;
    }

    bool has_differentials = false;
    Point3f rx_origin, ry_origin;
    Vector3f rx_direction, ry_direction;
  };

  SPECULA_CPU_GPU inline Point3f offset_ray_origin(Point3fi pi, Normal3f n, Vector3f w) {
    Float d = dot(abs(n), pi.error());
    Vector3f offset = d * Vector3f(n);
    if (dot(w, n) < 0) {
      offset = -offset;
    }
    Point3f po = Point3f(pi) + offset;

    for (int i = 0; i < 3; ++i) {
      if (offset[i] > 0) {
        po[i] = next_float_up(po[i]);
      } else if (offset[i] < 0) {
        po[i] = next_float_down(po[i]);
      }
    }

    return po;
  }

  SPECULA_CPU_GPU inline Ray spawn_ray(Point3fi pi, Normal3f n, Float time, Vector3f d) {
    return {offset_ray_origin(pi, n, d), d, time};
  }

  SPECULA_CPU_GPU inline Ray spawn_ray_to(Point3fi pfrom, Normal3f n, Float time, Point3f pto) {
    Vector3f d = pto - Point3f(pfrom);
    return spawn_ray(pfrom, n, time, d);
  }

  SPECULA_CPU_GPU inline Ray spawn_ray_to(Point3fi pfrom, Normal3f nfrom, Float time, Point3fi pto,
                                          Normal3f nto) {
    Point3f pf = offset_ray_origin(pfrom, nfrom, Point3f(pto) - Point3f(pfrom));
    Point3f pt = offset_ray_origin(pto, nto, pf - Point3f(pto));
    return {pf, pt - pf, time};
  }
} // namespace specula

template <> struct fmt::formatter<specula::Ray> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Ray &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ o={} d={} time={} medium={} ]", v.o, v.d, v.time, v.medium);
  }
};

template <> struct fmt::formatter<specula::RayDifferential> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::RayDifferential &v, FormatContext &ctx) const {
    return format_to(ctx.out(), "[ ray={} differentials={} xo={} xd={} yo={} yd={} ]",
                     (const specula::Ray &)v, v.has_differentials, v.rx_origin, v.rx_direction,
                     v.ry_origin, v.ry_direction);
  }
};

#endif // SPECULA_RAY_HPP
