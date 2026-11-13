#ifndef SPECULA_BASE_SHAPE_HPP
#define SPECULA_BASE_SHAPE_HPP

#include "specula/macros.hpp"
#include "specula/util/float.hpp"
#include "specula/util/taggedptr.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  class Ray;
  class Interaction;

  class Triangle;
  class BIlinearPatch;
  class Curve;
  class Sphere;
  class Cylinder;
  class Disk;

  struct ShapeSample;
  struct ShapeIntersection;
  struct ShapeSampleContext;

  class Shape : public TaggedPointer<Sphere, Cylinder, Disk, Triangle, BIlinearPatch, Curve> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: Implement once we have Parameter dictonary and file loc
    // static pstd::vector<Shape> create(const std::string &name, const Transform
    // *render_from_object,
    //                                   const Transform *object_from_render, bool
    //                                   reverse_orientation, const ParameterDictonary &parameters,
    //                                   const std::map<std::string, FloatTexture> &float_textures,
    //                                   const FileLoc *loc, Allocator alloc);

    SPECULA_CPU_GPU [[nodiscard]] inline Bounds3f bounds() const;
    SPECULA_CPU_GPU [[nodiscard]] inline DirectionCone normal_bounds() const;
    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<ShapeIntersection>
    intersect(const Ray &ray, Float tmax = INFINITY) const;
    SPECULA_CPU_GPU [[nodiscard]] inline bool intersect_p(const Ray &ray,
                                                          Float tmax = INFINITY) const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float area() const;
    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<ShapeSample> sample(Point2f u) const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float pdf(const Interaction &) const;
    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<ShapeSample>
    sample(const ShapeSampleContext &ctx, Point2f u) const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float pdf(const ShapeSampleContext &ctx,
                                                   Vector3f wi) const;
  };
} // namespace specula

template <> struct fmt::formatter<specula::Shape> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Shape &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_SHAPE_HPP
