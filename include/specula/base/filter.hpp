#ifndef SPECULA_BASE_FILTER_HPP
#define SPECULA_BASE_FILTER_HPP

#include "specula/util/taggedptr.hpp"

namespace specula {
  struct FilterSample;
  class BoxFilter;
  class GaussianFilter;
  class MitchellFilter;
  class LanczosSincFilter;
  class TriangleFilter;

  class Filter : public TaggedPointer<BoxFilter, GaussianFilter, MitchellFilter, LanczosSincFilter,
                                      TriangleFilter> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: Implement once we3 have Parameter dictonary and file loc
    // static Filter create(const std::string& name, const ParamaterDitionary & parameters, const
    // FileLoc*loc, Allocator alloc);

    SPECULA_CPU_GPU [[nodiscard]] inline Vector2f radius() const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float evaluate(Point2f p) const;
    SPECULA_CPU_GPU [[nodiscard]] inline Float integral() const;
    SPECULA_CPU_GPU [[nodiscard]] inline FilterSample sample(Point2f u) const;
  };
} // namespace specula

template <> struct fmt::formatter<specula::Filter> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Filter &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_FILTER_HPP
