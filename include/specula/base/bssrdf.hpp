#ifndef SPECULA_BASE_BSSRDF_HPP
#define SPECULA_BASE_BSSRDF_HPP

#include "specula/macros.hpp"
#include "specula/util/memory.hpp"
#include "specula/util/taggedptr.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  struct BssrdfSample;
  struct BssrdfProbeSegment;
  struct SubsurfaceInteraction;
  struct BssrdfTable;

  class TabulatedBssrdf;

  class Bssrdf : public TaggedPointer<TabulatedBssrdf> {
  public:
    using TaggedPointer::TaggedPointer;

    SPECULA_CPU_GPU [[nodiscard]] inline pstd::optional<BssrdfProbeSegment>
    sample_sp(Float u1, Point2f u2) const;

    inline BssrdfSample probe_intersection_to_sample(const SubsurfaceInteraction &si,
                                                     ScratchBuffer &scratch_buffer) const;
  };
} // namespace specula

template <> struct fmt::formatter<specula::Bssrdf> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Bssrdf &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_BSSRDF_HPP
