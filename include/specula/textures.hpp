#ifndef SPECULA_TEXTURES_HPP
#define SPECULA_TEXTURES_HPP

#include <initializer_list>
#include <utility>

#include <fmt/color.h>

#include "specula/base/texture.hpp"
#include "specula/interaction.hpp"
#include "specula/macros.hpp"
#include "specula/types.hpp"
#include "specula/util/color.hpp"
#include "specula/util/colorspace.hpp"
#include "specula/util/image/wrap_mode.hpp"
#include "specula/util/log.hpp"
#include "specula/util/math.hpp"
#include "specula/util/mipmap.hpp"
#include "specula/util/noise.hpp"
#include "specula/util/spectrum.hpp"
#include "specula/util/taggedptr.hpp"
#include "specula/util/transform/transform.hpp"
#include "specula/util/vecmath.hpp"

namespace specula {
  // TODO: Figure out a better location for this (right now defined in paramdict.h from pbrt)
  enum class SpectrumType { ILLUMINANT, ALBEDO, UNBOUNDED };

  struct TextureEvalContext {
    TextureEvalContext() = default;
    SPECULA_CPU_GPU TextureEvalContext(const Interaction &inter) : p(inter.p()), uv(inter.uv) {}
    SPECULA_CPU_GPU TextureEvalContext(const SurfaceInteraction &inter)
        : p(inter.p()), dpdx(inter.dpdx), dpdy(inter.dpdy), n(inter.n), uv(inter.uv),
          dudx(inter.dudx), dudy(inter.dudy), dvdx(inter.dvdx), dvdy(inter.dvdy),
          face_index(inter.face_index) {}
    SPECULA_CPU_GPU TextureEvalContext(Point3f p, Vector3f dpdx, Vector3f dpdy, Normal3f n,
                                       Point2f uv, Float dudx, Float dudy, Float dvdx, Float dvdy,
                                       int face_index)
        : p(p), dpdx(dpdx), dpdy(dpdy), n(n), uv(uv), dudx(dudx), dudy(dudy), dvdx(dvdx),
          dvdy(dvdy), face_index(face_index) {}

    Point3f p;
    Vector3f dpdx, dpdy;
    Normal3f n;
    Point2f uv;
    Float dudx = 0, dudy = 0, dvdx = 0, dvdy = 0;
    int face_index = 0;
  };

  struct TexCoord2D {
    Point2f st;
    Float dsdx, dsdy, dtdx, dtdy;
  };

  struct TexCoord3D {
    Point3f p;
    Vector3f dpdx, dpdy;
  };

  class UvMapping {
  public:
    UvMapping(Float su = 1, Float sv = 1, Float du = 0, Float dv = 0)
        : su(su), sv(sv), du(du), dv(dv) {}

    SPECULA_CPU_GPU [[nodiscard]] TexCoord2D map(TextureEvalContext ctx) const {
      Float dsdx = su * ctx.dudx, dsdy = su * ctx.dudy;
      Float dtdx = sv * ctx.dvdx, dtdy = su * ctx.dvdy;

      Point2f st(su * ctx.uv[0] + du, sv * ctx.uv[1] + dv);
      return {.st = st, .dsdx = dsdx, .dsdy = dsdy, .dtdx = dtdx, .dtdy = dtdy};
    }

  private:
    Float su, sv, du, dv;
  };

  class SphericalMapping {
  public:
    SphericalMapping(const Transform &texture_from_render)
        : texture_from_render(texture_from_render) {}

    SPECULA_CPU_GPU [[nodiscard]] TexCoord2D map(TextureEvalContext ctx) const {
      Point3f pt = texture_from_render(ctx.p);

      Float x2y2 = sqr(pt.x) + sqr(pt.y);
      Float sqrt_x2y2 = std::sqrt(x2y2);
      Vector3f dsdp = Vector3f(-pt.y, pt.x, 0) / (2 * PI * x2y2);
      Vector3f dtdp = 1 / (PI * (x2y2 + sqr(pt.z))) *
                      Vector3f(pt.x * pt.z / sqrt_x2y2, pt.y * pt.z / sqrt_x2y2, -sqrt_x2y2);

      Vector3f dpdx = texture_from_render(ctx.dpdx);
      Vector3f dpdy = texture_from_render(ctx.dpdy);
      Float dsdx = dot(dsdp, dpdx), dsdy = dot(dsdp, dpdy);
      Float dtdx = dot(dtdp, dpdx), dtdy = dot(dtdp, dpdy);

      Vector3f vec = normalize(pt - Point3f(0, 0, 0));
      Point2f st(spherical_theta(vec) * INV_PI, spherical_phi(vec) * INV_2PI);
      return {.st = st, .dsdx = dsdx, .dsdy = dsdy, .dtdx = dtdx, .dtdy = dtdy};
    }

  private:
    Transform texture_from_render;
  };

  class CylindricalMapping {
  public:
    CylindricalMapping(const Transform &texture_from_render)
        : texture_from_render(texture_from_render) {}

    SPECULA_CPU_GPU [[nodiscard]] TexCoord2D map(TextureEvalContext ctx) const {
      Point3f pt = texture_from_render(ctx.p);

      Float x2y2 = sqr(pt.x) + sqr(pt.y);
      Vector3f dsdp = Vector3f(-pt.y, pt.x, 0) / (2 * PI * x2y2);
      Vector3f dtdp = Vector3f(0, 0, 1);

      Vector3f dpdx = texture_from_render(ctx.dpdx);
      Vector3f dpdy = texture_from_render(ctx.dpdy);
      Float dsdx = dot(dsdp, dpdx), dsdy = dot(dsdp, dpdy);
      Float dtdx = dot(dtdp, dpdx), dtdy = dot(dtdp, dpdy);

      Point2f st((PI + std::atan2(pt.y, pt.x)) * INV_PI, pt.z);
      return {.st = st, .dsdx = dsdx, .dsdy = dsdy, .dtdx = dtdx, .dtdy = dtdy};
    }

  private:
    Transform texture_from_render;
  };

  class PlanarMapping {
  public:
    PlanarMapping(const Transform &texture_from_render, Vector3f vs, Vector3f vt, Float ds,
                  Float dt)
        : texture_from_render(texture_from_render), vs(vs), vt(vt), ds(ds), dt(dt) {}

    SPECULA_CPU_GPU [[nodiscard]] TexCoord2D map(TextureEvalContext ctx) const {
      Vector3f vec(texture_from_render(ctx.p));

      Vector3f dpdx = texture_from_render(ctx.dpdx);
      Vector3f dpdy = texture_from_render(ctx.dpdy);
      Float dsdx = dot(vs, dpdx), dsdy = dot(vs, dpdy);
      Float dtdx = dot(vt, dpdx), dtdy = dot(vt, dpdy);

      Point2f st(ds + dot(vec, vs), dt + dot(vec, vt));
      return {.st = st, .dsdx = dsdx, .dsdy = dsdy, .dtdx = dtdx, .dtdy = dtdy};
    }

  private:
    Transform texture_from_render;
    Vector3f vs, vt;
    Float ds, dt;
  };

  class TextureMapping2D
      : public TaggedPointer<UvMapping, SphericalMapping, CylindricalMapping, PlanarMapping> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO uncomment once this has been implemented
    // static TextureMapping2D create(const ParameterDiectionary &parameters, const Transform
    // &render_from_texture, const FileLoc * loc, Allocator alloc);

    SPECULA_CPU_GPU TextureMapping2D(
        TaggedPointer<UvMapping, SphericalMapping, CylindricalMapping, PlanarMapping> tp)
        : TaggedPointer(tp) {}

    SPECULA_CPU_GPU [[nodiscard]] inline TexCoord2D map(TextureEvalContext ctx) const {
      auto map = [&](auto ptr) { return ptr->map(ctx); };
      return dispatch(map);
    }
  };

  class PointTransformMapping {
  public:
    PointTransformMapping(const Transform &texture_from_render)
        : texture_from_render(texture_from_render) {}

    SPECULA_CPU_GPU [[nodiscard]] TexCoord3D map(TextureEvalContext ctx) const {
      return {
          .p = texture_from_render(ctx.p),
          .dpdx = texture_from_render(ctx.dpdx),
          .dpdy = texture_from_render(ctx.dpdy),
      };
    }

  private:
    Transform texture_from_render;
  };

  class TextureMapping3D : public TaggedPointer<PointTransformMapping> {
  public:
    using TaggedPointer::TaggedPointer;

    // TODO uncomment once this has been implemented
    // static TextureMapping3D create(const ParameterDiectionary &parameters, const Transform
    // &render_from_texture, const FileLoc * loc, Allocator alloc);

    SPECULA_CPU_GPU TextureMapping3D(TaggedPointer<PointTransformMapping> tp) : TaggedPointer(tp) {}

    SPECULA_CPU_GPU [[nodiscard]] inline TexCoord3D map(TextureEvalContext ctx) const {
      auto map = [&](auto ptr) { return ptr->map(ctx); };
      return dispatch(map);
    }
  };

  class FloatConstantTexture {
  public:
    // static FloatConstantTexture* create(const Transform &render_from_texture, const
    // TextureParameterDictionary &parameters,const FileLoc *loc, Allocator alloc);

    FloatConstantTexture(Float value) : value(value) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const { return value; }

  private:
    Float value;
  };

  class SpectrumConstantTexture {
  public:
    // static SpectrumConstantTexture* create(const Transform &render_from_texture, const
    // TextureParameterDictionary &parameters, SpectrumType spectrum_type, const FileLoc *loc,
    // Allocator alloc);

    SpectrumConstantTexture(Spectrum value) : value(value) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const {
      return value.sample(lambda);
    }

  private:
    Spectrum value;
  };

  class FloatBilerpTexture {
  public:
    FloatBilerpTexture(TextureMapping2D mapping, Float v00, Float v01, Float v10, Float v11)
        : mapping(mapping), v00(v00), v01(v01), v10(v10), v11(v11) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      TexCoord2D c = mapping.map(ctx);
      return (1 - c.st[0]) * (1 - c.st[1]) * v00 + c.st[0] * (1 - c.st[1]) * v10 +
             (1 - c.st[0]) * c.st[1] * v01 + c.st[0] * c.st[1] * v11;
    }

  private:
    TextureMapping2D mapping;
    Float v00, v01, v10, v11;
  };

  class SpectrumBilerpTexture {
  public:
    SpectrumBilerpTexture(TextureMapping2D mapping, Spectrum v00, Spectrum v01, Spectrum v10,
                          Spectrum v11)
        : mapping(mapping), v00(v00), v01(v01), v10(v10), v11(v11) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const {
      TexCoord2D c = mapping.map(ctx);
      return bilerp({c.st[0], c.st[1]}, {v00.sample(lambda), v10.sample(lambda), v01.sample(lambda),
                                         v11.sample(lambda)});
    }

  private:
    TextureMapping2D mapping;
    Spectrum v00, v01, v10, v11;
  };

  SPECULA_CPU_GPU Float checkerboard(TextureEvalContext ctx, TextureMapping2D map2d,
                                     TextureMapping3D map3d);

  class FloatCheckerboardTexture {
  public:
    FloatCheckerboardTexture(TextureMapping2D map2d, TextureMapping3D map3d, FloatTexture tex1,
                             FloatTexture tex2)
        : map2d(map2d), map3d(map3d), tex{tex1, tex2} {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      Float w = checkerboard(ctx, map2d, map3d);
      Float t0 = 0, t1 = 0;
      if (w != 1) {
        t0 = tex[0].evaluate(ctx);
      }
      if (w != 0) {
        t1 = tex[1].evaluate(ctx);
      }
      return (1 - w) * t0 + w * t1;
    }

  private:
    TextureMapping2D map2d;
    TextureMapping3D map3d;
    FloatTexture tex[2];
  };

  class SpectrumCheckerboardTexture {
  public:
    SpectrumCheckerboardTexture(TextureMapping2D map2d, TextureMapping3D map3d,
                                SpectrumTexture tex1, SpectrumTexture tex2)
        : map2d(map2d), map3d(map3d), tex{tex1, tex2} {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const {
      Float w = checkerboard(ctx, map2d, map3d);
      SampledSpectrum t0, t1;
      if (w != 1) {
        t0 = tex[0].evaluate(ctx, lambda);
      }
      if (w != 0) {
        t1 = tex[1].evaluate(ctx, lambda);
      }
      return (1 - w) * t0 + w * t1;
    }

  private:
    TextureMapping2D map2d;
    TextureMapping3D map3d;
    SpectrumTexture tex[2];
  };

  SPECULA_CPU_GPU bool inside_polka_dot(Point2f st);

  class FloatDotsTexture {
  public:
    FloatDotsTexture(TextureMapping2D mapping, FloatTexture outside, FloatTexture inside)
        : mapping(mapping), outside(outside), inside(inside) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      TexCoord2D c = mapping.map(ctx);
      return inside_polka_dot(c.st) ? inside.evaluate(ctx) : outside.evaluate(ctx);
    }

  private:
    TextureMapping2D mapping;
    FloatTexture outside, inside;
  };

  class SpectrumDotsTexture {
  public:
    SpectrumDotsTexture(TextureMapping2D mapping, SpectrumTexture outside, SpectrumTexture inside)
        : mapping(mapping), outside(outside), inside(inside) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const {
      TexCoord2D c = mapping.map(ctx);
      return inside_polka_dot(c.st) ? inside.evaluate(ctx, lambda) : outside.evaluate(ctx, lambda);
    }

  private:
    TextureMapping2D mapping;
    SpectrumTexture outside, inside;
  };

  class FbmTexture {
  public:
    FbmTexture(TextureMapping3D mapping, int octaves, Float omega)
        : mapping(mapping), omega(omega), octaves(octaves) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      TexCoord3D c = mapping.map(ctx);
      return fbm(c.p, c.dpdx, c.dpdy, omega, octaves);
    }

  private:
    TextureMapping3D mapping;
    Float omega;
    int octaves;
  };

  struct TexInfo {
    TexInfo(std::string filename, MipMapFilterOptions filter_options, WrapMode wrap_mode,
            ColorEncoding encoding)
        : filename(std::move(filename)), filter_options(filter_options), wrap_mode(wrap_mode),
          encoding(encoding) {}

    bool operator<(const TexInfo &other) const {
      return std::tie(filename, filter_options, encoding, wrap_mode) <
             std::tie(other.filename, other.filter_options, other.encoding, other.wrap_mode);
    }

    std::string filename;
    MipMapFilterOptions filter_options;
    WrapMode wrap_mode;
    ColorEncoding encoding;
  };

  class ImageTextureBase {
  public:
    static void clear_cache() { TEXTURE_CACHE.clear(); }

    ImageTextureBase(TextureMapping2D mapping, std::string filename,
                     MipMapFilterOptions filter_options, WrapMode wrap_mode, Float scale,
                     bool invert, ColorEncoding encoding, Allocator alloc)
        : mapping(mapping), filename(filename), scale(scale), invert(invert) {
      TexInfo tex_info(filename, filter_options, wrap_mode, encoding);
      std::unique_lock<std::mutex> lock(TEXTURE_CACHE_MUTEX);
      if (auto iter = TEXTURE_CACHE.find(tex_info); iter != TEXTURE_CACHE.end()) {
        mipmap = iter->second;
        return;
      }
      lock.unlock();

      mipmap = MipMap::create_from_file(filename, filter_options, wrap_mode, encoding, alloc);
      lock.lock();
      ASSERT(!TEXTURE_CACHE.contains(tex_info));
      TEXTURE_CACHE[tex_info] = mipmap;
    }

    void multiply_scale(Float s) { scale *= s; }

  protected:
    TextureMapping2D mapping;
    std::string filename;
    Float scale;
    bool invert;
    MipMap *mipmap;

  private:
    static std::mutex TEXTURE_CACHE_MUTEX;
    static std::map<TexInfo, MipMap *> TEXTURE_CACHE;
  };

  class FloatImageTexture : public ImageTextureBase {
  public:
    FloatImageTexture(TextureMapping2D mapping, const std::string &filename,
                      MipMapFilterOptions filter_options, WrapMode wrap_mode, Float scale,
                      bool invert, ColorEncoding encoding, Allocator alloc)
        : ImageTextureBase(mapping, filename, filter_options, wrap_mode, scale, invert, encoding,
                           alloc) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
#ifdef SPECULA_IS_GPU_CODE
      assert(!"SHould not be called in GPU code");
      return 0;
#else
      TexCoord2D c = mapping.map(ctx);
      c.st[1] = 1 - c.st[1];
      Float v = scale * mipmap->filter<Float>(c.st, {c.dsdx, c.dtdx}, {c.dsdy, c.dtdy});
      return invert ? std::max<Float>(0, 1 - v) : v;
#endif
    }
  };

  class SpectrumImageTexture : public ImageTextureBase {
  public:
    SpectrumImageTexture(TextureMapping2D mapping, const std::string &filename,
                         MipMapFilterOptions filter_options, WrapMode wrap_mode, Float scale,
                         bool invert, ColorEncoding encoding, SpectrumType spectrum_type,
                         Allocator alloc)
        : ImageTextureBase(mapping, filename, filter_options, wrap_mode, scale, invert, encoding,
                           alloc),
          spectrum_type(spectrum_type) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const;

  private:
    SpectrumType spectrum_type;
  };

#if defined(SPECULA_BUILD_GPU_RENDERER) && defined(__NVCC__)

  class GpuFloatImageTexture {
  public:
    GpuFloatImageTexture(std::string filename, TextureMapping2D mapping,
                         cudaTextureObject_t tex_obj, Float scale, bool invert)
        : mapping(mapping), filename(std::move(filename)), tex_obj(tex_obj), scale(scale),
          invert(invert) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
#  ifndef SPECULA_IS_GPU_CODE
      LOG_CRITICAL("GpuFloatImageTexture::evaluate called from CPU");
      return 0;
#  else
      TexCoord2D c = mapping.map(ctx);
      Float v = scale * tex2DGrad<float>(tex_obj, c.st[0], 1 - c.st[1], make_float2(c.dsdx, c.dsdy),
                                         make_float2(c.dtdx, c.dtdy));
      return invert ? std::max<Float>(0, 1 - v) : v;
#  endif
    }

    void multiply_scale(Float s) { scale *= s; }

    TextureMapping2D mapping;
    std::string filename;
    cudaTextureObject_t tex_obj;
    Float scale;
    bool invert;
  };

  class GpuSpectrumImageTexture {
  public:
    GpuSpectrumImageTexture(std::string filename, TextureMapping2D mapping,
                            cudaTextureObject_t tex_obj, Float scale, bool invert,
                            bool is_single_channel, const RgbColorSpace *color_space,
                            SpectrumType spectrum_type)
        : mapping(mapping), filename(std::move(filename)), tex_obj(tex_obj), scale(scale),
          invert(invert), is_single_channel(is_single_channel), color_space(color_space),
          spectrum_type(spectrum_type) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx) const {
#  ifndef SPECULA_IS_GPU_CODE
      LOG_CRITICAL("GpuSpectrumImageTexture::evaluate called from CPU");
      return SampledSpectrum(0);
#  else
      TexCoord2D c = mapping.map(ctx);
      Rgb rgb;

      if (is_single_channel) {
        float tex =
            scale * tex2DGrad<float>(tex_obj, c.st[0], 1 - c.st[1], make_float2(c.dsdx, c.dsdy),
                                     make_float2(c.dtdx, c.dtdy));
        rgb = Rgb(tex, tex, tex);
      } else {
        float4 tex = tex2DGrad<float4>(tex_obj, c.st[0], 1 - c.st[1], make_float2(c.dsdx, c.dsdy),
                                       make_float2(c.dtdx, c.dtdy));
        rgb = scale * Rgb(tex.x, tex.y, tex.z);
      }

      if (invert) {
        rgb = clamp_zero(Rgb(1, 1, 1) - rgb);
      }

      if (spectrum_type == SpectrumType::UNBOUNDED) {
        return RgbUnboundedSpectrum(*color_space, rgb).sample(lambda);
      } else if (spectrum_type == SpectrumType::ALBEDO) {
        rgb = clamp(rgb, 0, 1);
        return RgbAlbedoSpectrum(*color_space, rgb).sample(lambda);
      } else {
        return RgbIlluminantSpectrum(*color_space, rgb).sample(lambda);
      }
#  endif
    }

    void multiply_scale(Float s) { scale *= s; }

    TextureMapping2D mapping;
    std::string filename;
    cudaTextureObject_t tex_obj;
    Float scale;
    bool invert, is_single_channel;
    const RgbColorSpace *color_space;
    SpectrumType spectrum_type
  };

#else

  class GpuFloatImageTexture {
  public:
    [[nodiscard]] Float evaluate(const TextureEvalContext & /*unused*/) const {
      LOG_CRITICAL("GpuFloatImageTexture::evaluate called from CPU");
      return 0;
    }
  };

  class GpuSpectrumImageTexture {
  public:
    [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext /*unused*/,
                                           SampledWavelengths /*unused*/) const {
      LOG_CRITICAL("GpuSpectrumImageTexture::evaluate called from CPU");
      return SampledSpectrum(0);
    }
  };

#endif

  class MarbleTexture {
  public:
    MarbleTexture(TextureMapping3D mapping, int octaves, Float omega, Float scale, Float variation)
        : mapping(mapping), octaves(octaves), omega(omega), scale(scale), variation(variation) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const;

  private:
    TextureMapping3D mapping;
    int octaves;
    Float omega, scale, variation;
  };

  class FloatMixTexture {
  public:
    FloatMixTexture(FloatTexture tex1, FloatTexture tex2, FloatTexture amount)
        : tex1(tex1), tex2(tex2), amount(amount) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      Float amt = amount.evaluate(ctx);
      Float t1 = 0, t2 = 0;
      if (amt != 1) {
        t1 = tex1.evaluate(ctx);
      }
      if (amt != 0) {
        t2 = tex2.evaluate(ctx);
      }
      return (1 - amt) * t1 + amt * t2;
    }

  private:
    FloatTexture tex1, tex2;
    FloatTexture amount;
  };

  class FloatDirectionMixTexture {
  public:
    FloatDirectionMixTexture(FloatTexture tex1, FloatTexture tex2, Vector3f dir)
        : tex1(tex1), tex2(tex2), dir(dir) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      Float amt = abs_dot(ctx.n, dir);
      Float t1 = 0, t2 = 0;
      if (amt != 1) {
        t1 = tex1.evaluate(ctx);
      }
      if (amt != 0) {
        t2 = tex2.evaluate(ctx);
      }
      return (1 - amt) * t2 + amt * t1;
    }

  private:
    FloatTexture tex1, tex2;
    Vector3f dir;
  };

  class SpectrumMixTexture {
  public:
    SpectrumMixTexture(SpectrumTexture tex1, SpectrumTexture tex2, FloatTexture amount)
        : tex1(tex1), tex2(tex2), amount(amount) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const {
      Float amt = amount.evaluate(ctx);
      SampledSpectrum t1, t2;
      if (amt != 1) {
        t1 = tex1.evaluate(ctx, lambda);
      }
      if (amt != 0) {
        t2 = tex2.evaluate(ctx, lambda);
      }
      return (1 - amt) * t1 + amt * t2;
    }

  private:
    SpectrumTexture tex1, tex2;
    FloatTexture amount;
  };

  class SpectrumDirectionMixTexture {
  public:
    SpectrumDirectionMixTexture(SpectrumTexture tex1, SpectrumTexture tex2, Vector3f dir)
        : tex1(tex1), tex2(tex2), dir(dir) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const {
      Float amt = abs_dot(ctx.n, dir);
      SampledSpectrum t1, t2;
      if (amt != 1) {
        t1 = tex1.evaluate(ctx, lambda);
      }
      if (amt != 0) {
        t2 = tex2.evaluate(ctx, lambda);
      }
      return (1 - amt) * t2 + amt * t1;
    }

  private:
    SpectrumTexture tex1, tex2;
    Vector3f dir;
  };

  class PtexTextureBase {
  public:
    static void report_stats();

    PtexTextureBase(const std::string &filename, ColorEncoding encoding, Float scale);

    int sample_texture(TextureEvalContext ctx, float *result) const;

  protected:
  private:
    bool valid;
    std::string filename;
    ColorEncoding encoding;
    Float scale;
  };

  class FloatPtexTexture : public PtexTextureBase {
  public:
    FloatPtexTexture(const std::string &filename, ColorEncoding encoding, Float scale)
        : PtexTextureBase(filename, encoding, scale) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const;
  };

  class SpectrumPtexTexture : public PtexTextureBase {
  public:
    SpectrumPtexTexture(const std::string &filename, ColorEncoding encoding, Float scale,
                        SpectrumType spectrum_type)
        : PtexTextureBase(filename, encoding, scale), spectrum_type(spectrum_type) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const;

  private:
    SpectrumType spectrum_type;
  };

  class GpuFloatPtexTexture {
  public:
    GpuFloatPtexTexture(const std::string &filename, ColorEncoding encoding, Float scale,
                        Allocator alloc);

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      DASSERT(ctx.face_index >= 0 && ctx.face_index < face_values.size());
      return face_values[ctx.face_index];
    }

  private:
    pstd::vector<Float> face_values;
  };

  class GpuSpectrumPtexTexture {
  public:
    GpuSpectrumPtexTexture(const std::string &filename, ColorEncoding encoding, Float scale,
                           SpectrumType spectrum_type, Allocator alloc);

    SPECULA_CPU_GPU SampledSpectrum evaluate(TextureEvalContext ctx,
                                             SampledWavelengths lambda) const {
      ASSERT(ctx.face_index >= 0 && ctx.face_index < face_values.size());

      Rgb rgb = face_values[ctx.face_index];
#ifdef SPECULA_IS_GPU_CODE
      const RgbColorSpace *srgb = RgbColorSpace_SRGB;
#else
      const RgbColorSpace *srgb = RgbColorSpace::SRGB;
#endif

      if (spectrum_type == SpectrumType::UNBOUNDED) {
        return RgbUnboundedSpectrum(*srgb, rgb).sample(lambda);
      } else if (spectrum_type == SpectrumType::ALBEDO) {
        return RgbAlbedoSpectrum(*srgb, clamp(rgb, 0, 1)).sample(lambda);
      } else {
        return RgbIlluminantSpectrum(*srgb, rgb).sample(lambda);
      }
    }

  private:
    SpectrumType spectrum_type;
    pstd::vector<Rgb> face_values;
  };

  class FloatScaledTexture {
  public:
    FloatScaledTexture(FloatTexture tex, FloatTexture scale) : tex(tex), scale(scale) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      Float sc = scale.evaluate(ctx);
      if (sc == 0) {
        return 0;
      }
      return tex.evaluate(ctx) * sc;
    }

  private:
    FloatTexture tex, scale;
  };

  class SpectrumScaledTexture {
  public:
    SpectrumScaledTexture(SpectrumTexture tex, FloatTexture scale) : tex(tex), scale(scale) {}

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum evaluate(TextureEvalContext ctx,
                                                           SampledWavelengths lambda) const {
      Float sc = scale.evaluate(ctx);
      if (sc == 0) {
        return SampledSpectrum(0.0f);
      }
      return tex.evaluate(ctx, lambda) * sc;
    }

  private:
    SpectrumTexture tex;
    FloatTexture scale;
  };

  class WindyTexture {
  public:
    WindyTexture(TextureMapping3D mapping) : mapping(mapping) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      TexCoord3D c = mapping.map(ctx);
      Float wind_strength = fbm(0.1f * c.p, 0.1f * c.dpdx, 0.1f * c.dpdy, 0.5, 3);
      Float wave_height = fbm(c.p, c.dpdx, c.dpdy, 0.5, 6);
      return std::abs(wind_strength) * wave_height;
    }

  private:
    TextureMapping3D mapping;
  };

  class WrinkledTexture {
  public:
    WrinkledTexture(TextureMapping3D mapping, int octaves, Float omega)
        : mapping(mapping), octaves(octaves), omega(omega) {}

    SPECULA_CPU_GPU [[nodiscard]] Float evaluate(TextureEvalContext ctx) const {
      TexCoord3D c = mapping.map(ctx);
      return turbulence(c.p, c.dpdx, c.dpdy, omega, octaves);
    }

  private:
    TextureMapping3D mapping;
    int octaves;
    Float omega;
  };

  inline Float FloatTexture::evaluate(TextureEvalContext ctx) const {
    auto eval = [&](auto ptr) { return ptr->evaluate(ctx); };
    return dispatch(eval);
  }

  inline SampledSpectrum SpectrumTexture::evaluate(TextureEvalContext ctx,
                                                   SampledWavelengths lambda) const {
    auto eval = [&](auto ptr) { return ptr->evaluate(ctx, lambda); };
    return dispatch(eval);
  }

  class UniversalTextureEvaluator {
  public:
    SPECULA_CPU_GPU [[nodiscard]] bool
    can_evaluate(std::initializer_list<FloatTexture> /*unused*/,
                 std::initializer_list<SpectrumTexture> /*unused*/) const {
      return true;
    }

    SPECULA_CPU_GPU [[nodiscard]] Float operator()(FloatTexture tex, TextureEvalContext ctx);
    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum
    operator()(SpectrumTexture tex, TextureEvalContext ctx, SampledWavelengths lambda);
  };

  class BasicTextureEvaluator {
  public:
    SPECULA_CPU_GPU [[nodiscard]] bool
    can_evaluate(std::initializer_list<FloatTexture> ftex,
                 std::initializer_list<SpectrumTexture> stex) const {
      for (FloatTexture f : ftex) {
        if (f && !f.is<FloatConstantTexture>() && !f.is<FloatImageTexture>() &&
            !f.is<GpuFloatPtexTexture>() && !f.is<GpuFloatImageTexture>()) {
          return false;
        }
      }

      for (SpectrumTexture s : stex) {
        if (s && !s.is<SpectrumConstantTexture>() && !s.is<SpectrumImageTexture>() &&
            !s.is<GpuSpectrumPtexTexture>() && !s.is<GpuSpectrumImageTexture>()) {
          return false;
        }
      }

      return true;
    }

    SPECULA_CPU_GPU [[nodiscard]] Float operator()(FloatTexture tex, TextureEvalContext ctx) {
      if (tex.is<FloatConstantTexture>()) {
        return tex.cast<FloatConstantTexture>()->evaluate(ctx);
      } else if (tex.is<FloatImageTexture>()) {
        return tex.cast<FloatImageTexture>()->evaluate(ctx);
      } else if (tex.is<GpuFloatImageTexture>()) {
        return tex.cast<GpuFloatImageTexture>()->evaluate(ctx);
      } else if (tex.is<GpuFloatPtexTexture>()) {
        return tex.cast<GpuFloatPtexTexture>()->evaluate(ctx);
      } else {
        if (tex) {
          LOG_CRITICAL("BasicTextureEvaluator::operator() called with {}", tex);
        }
        return 0.0f;
      }
    }

    SPECULA_CPU_GPU [[nodiscard]] SampledSpectrum
    operator()(SpectrumTexture tex, TextureEvalContext ctx, SampledWavelengths lambda) {
      if (tex.is<SpectrumConstantTexture>()) {
        return tex.cast<SpectrumConstantTexture>()->evaluate(ctx, lambda);
      } else if (tex.is<SpectrumImageTexture>()) {
        return tex.cast<SpectrumImageTexture>()->evaluate(ctx, lambda);
      } else if (tex.is<GpuSpectrumImageTexture>()) {
        return tex.cast<GpuSpectrumImageTexture>()->evaluate(ctx, lambda);
      } else if (tex.is<GpuSpectrumPtexTexture>()) {
        return tex.cast<GpuSpectrumPtexTexture>()->evaluate(ctx, lambda);
      } else {
        if (tex) {
          LOG_CRITICAL("BasicTextureEvaluator::operator() called with {}", tex);
        }
        return SampledSpectrum(0.0f);
      }
    }
  };

} // namespace specula

#endif // SPECULA_TEXTURES_HPP
