#ifndef SPECULA_BASE_MATERIAL_HPP
#define SPECULA_BASE_MATERIAL_HPP

#include "specula/base/bssrdf.hpp"
#include "specula/base/texture.hpp"
#include "specula/macros.hpp"
#include "specula/util/image/image.hpp"
#include "specula/util/memory.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/taggedptr.hpp"

namespace specula {
  struct MaterialEvalContext;

  class CoatedDiffuseMaterial;
  class CoatedConductorMaterial;
  class ConductorMaterial;
  class DielectricMaterial;
  class DiffuseMaterial;
  class DiffuseTransmissionMaterial;
  class HairMaterial;
  class MeasuredMaterial;
  class SubsurfaceMaterial;
  class ThinDielectricMaterial;
  class MixMaterial;

  class Bsdf;

  class Material : public TaggedPointer<CoatedDiffuseMaterial, CoatedConductorMaterial,
                                        ConductorMaterial, DielectricMaterial, DiffuseMaterial,
                                        DiffuseTransmissionMaterial, HairMaterial, MeasuredMaterial,
                                        SubsurfaceMaterial, ThinDielectricMaterial, MixMaterial> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO: uncomment once the arguments are implemented
    // static Material create(const std::string &name, const TextureParameterDictionary &parameters,
    //                        Image *normal_map,
    //                        const std::map<std::string, Material> &named_materials,
    //                        const FileLoc *loc, Allocator alloc);

    template <typename TextureEvaluator>
    inline Bsdf get_bsdf(TextureEvaluator tex_eval, MaterialEvalContext ctx,
                         SampledWavelengths &lambda, ScratchBuffer &buf) const;

    template <typename TextureEvaluator>
    inline Bssrdf get_bssrdf(TextureEvaluator tex_eval, MaterialEvalContext ctx,
                             SampledWavelengths &lambda, ScratchBuffer &buf) const;

    template <typename TextureEvaluator>
    SPECULA_CPU_GPU inline bool can_evaluate_texture(TextureEvaluator tex_eval) const;

    SPECULA_CPU_GPU [[nodiscard]] inline const Image *get_normal_map() const;
    SPECULA_CPU_GPU [[nodiscard]] inline FloatTexture get_displacement() const;
    SPECULA_CPU_GPU [[nodiscard]] inline bool has_subsurface_scattering() const;
  };
} // namespace specula

template <> struct fmt::formatter<specula::Material> {
  constexpr auto parse(format_parse_context &ctx) { return ctx.begin(); }
  template <typename FormatContext>
  inline auto format(const specula::Material &v, FormatContext &ctx) const {
    if (!v.ptr()) {
      return format_to(ctx.out(), "(nullptr)");
    }
    auto ts = [&](auto ptr) { return format_to(ctx.out(), "{}", *ptr); };
    return v.dispatch_cpu(ts);
  }
};

#endif // SPECULA_BASE_MATERIAL_HPP
