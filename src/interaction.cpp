#include "specula/interaction.hpp"

#include "specula/base/bxdf.hpp"
#include "specula/base/texture.hpp"
#include "specula/bsdf.hpp"
#include "specula/macros.hpp"
#include "specula/ray.hpp"
#include "specula/util/image/image.hpp"
#include "specula/util/math.hpp"
#include "specula/util/pstd.hpp"
#include "specula/util/vecmath.hpp"

// SPECULA_CPU_GPU void specula::SurfaceInteraction::compute_differentials(const RayDifferential
// &ray,
//                                                                         Camera camera,
//                                                                         int samples_per_pixel) {
//   // TODO: Uncomment when options have been implemented
//   // if (get_options().disable_texture_filtering) {
//   //   dudx = dudy = dvdx = dvdy = 0;
//   //   dpdx = dpdy = Vector3f(0, 0, 0);
//   //   return;
//   // }
//
//   if (ray.has_differentials && dot(n, ray.rx_direction) != 0 && dot(n, ray.ry_direction) != 0) {
//     Float d = -dot(n, Vector3f(p()));
//     Float tx = (-dot(n, Vector3f(ray.rx_origin)) - d) / dot(n, ray.rx_direction);
//     DASSERT(!isinf(tx) && !isnan(tx));
//     Point3f px = ray.rx_origin + tx * ray.rx_direction;
//
//     Float ty = (-dot(n, Vector3f(ray.ry_origin)) - d) / dot(n, ray.ry_direction);
//     DASSERT(!isinf(ty) && !isnan(ty));
//     Point3f py = ray.ry_origin + ty * ray.ry_direction;
//
//     dpdx = px - p();
//     dpdy = py - p();
//   } else {
//     // TODO: uncomment when the camera interfaces have been implemented
//     // camera.approximate_dp_dxy(p(), n, time, samples_per_pixel, &dpdx, &dpdy);
//   }
//
//   Float ata00 = dot(dpdu, dpdu), ata01 = dot(dpdu, dpdv), ata11 = dot(dpdv, dpdv);
//   Float inv_det = 1 / difference_of_products(ata00, ata11, ata01, ata01);
//   inv_det = isfinite(inv_det) ? inv_det : 0.0f;
//
//   Float atb0x = dot(dpdu, dpdx), atb1x = dot(dpdv, dpdx);
//   Float atb0y = dot(dpdu, dpdy), atb1y = dot(dpdv, dpdy);
//
//   dudx = difference_of_products(ata11, atb0x, ata01, atb1x) * inv_det;
//   dvdx = difference_of_products(ata00, atb1x, ata01, atb0x) * inv_det;
//   dudy = difference_of_products(ata11, atb0y, ata01, atb1y) * inv_det;
//   dvdy = difference_of_products(ata00, atb1y, ata01, atb0y) * inv_det;
//
//   dudx = isfinite(dudx) ? clamp(dudx, -1e8f, 1e8f) : 0.0f;
//   dvdx = isfinite(dvdx) ? clamp(dvdx, -1e8f, 1e8f) : 0.0f;
//   dudy = isfinite(dudy) ? clamp(dudy, -1e8f, 1e8f) : 0.0f;
//   dvdy = isfinite(dvdy) ? clamp(dvdy, -1e8f, 1e8f) : 0.0f;
// }
//
// SPECULA_CPU_GPU void specula::SurfaceInteraction::skip_intersection(RayDifferential *ray,
//                                                                     Float t) const {
//   *((Ray *)ray) = spawn_ray(ray->d);
//   if (ray->has_differentials) {
//     ray->rx_origin = ray->rx_origin + t * ray->rx_direction;
//     ray->ry_origin = ray->ry_origin + t * ray->ry_direction;
//   }
// }
//
// SPECULA_CPU_GPU [[nodiscard]] specula::RayDifferential
// specula::SurfaceInteraction::spawn_ray(const RayDifferential &rayi, Vector3f wi, BxdfFlags flags,
//                                        Float eta) const {
//   RayDifferential rd(spawn_ray(wi));
//   if (rayi.has_differentials) {
//     Normal3f n = shading.n;
//     Normal3f dndx = shading.dndu * dudx + shading.dndv * dvdx;
//     Normal3f dndy = shading.dndu * dudy + shading.dndv * dvdy;
//     Vector3f dwodx = -rayi.rx_direction - wo, dwody = -rayi.ry_direction - wo;
//
//     if (flags == BxdfFlags::SPECULAR_REFLECTION) {
//       rd.has_differentials = true;
//       rd.rx_origin = p() + dpdx;
//       rd.ry_origin = p() + dpdy;
//
//       Float dwo_dotn_dx = dot(dwodx, n) + dot(wo, dndx);
//       Float dwo_dotn_dy = dot(dwody, n) + dot(wo, dndy);
//
//       rd.rx_direction = wi - dwodx + 2 * Vector3f(dot(wo, n) * dndx + dwo_dotn_dx * n);
//       rd.ry_direction = wi - dwody + 2 * Vector3f(dot(wo, n) * dndy + dwo_dotn_dy * n);
//     } else if (flags == BxdfFlags::SPECULA_TRANSMISSION) {
//       rd.has_differentials = true;
//       rd.rx_origin = p() + dpdx;
//       rd.ry_origin = p() + dpdy;
//
//       if (dot(wo, n) < 0) {
//         n = -n;
//         dndx = -dndx;
//         dndy = -dndy;
//       }
//
//       Float dwo_dotn_dx = dot(dwodx, n) + dot(wo, dndx);
//       Float dwo_dotn_dy = dot(dwody, n) + dot(wo, dndy);
//       Float mu = dot(wo, n) / eta - abs_dot(wi, n);
//       Float dmudx = dwo_dotn_dx * (1 / eta + 1 / sqr(eta) * dot(wo, n) / dot(wi, n));
//       Float dmudy = dwo_dotn_dy * (1 / eta + 1 / sqr(eta) * dot(wo, n) / dot(wi, n));
//
//       rd.rx_direction = wi - eta * dwodx + Vector3f(mu * dndx + dmudx * n);
//       rd.ry_direction = wi - eta * dwody + Vector3f(mu * dndy + dmudy * n);
//     }
//   }
//
//   if (length_squared(rd.rx_direction) > 1e16f || length_squared(rd.ry_direction) > 1e16f ||
//       length_squared(Vector3f(rd.rx_origin)) > 1e16f ||
//       length_squared(Vector3f(rd.ry_origin)) > 1e16f) {
//     rd.has_differentials = false;
//   }
//
//   return rd;
// }
//
// specula::Bsdf specula::SurfaceInteraction::get_bsdf(const RayDifferential &ray,
//                                                     SampledWavelengths &lambda, Camera camera,
//                                                     ScratchBuffer &scratch_buffer,
//                                                     Sampler sampler) {
//   compute_differentials(ray, camera, sampler.samples_per_pixel());
//
//   // TODO: uncomment when materials are implemented
//   // while (material.is<MixMaterial>()) {
//   //   MixMaterial *mix = material.cast<MixMaterial>();
//   //   material = mix->choose_material(UniversalTextureEvaluator(), *this);
//   // }
//
//   if (!material) {
//     return {};
//   }
//
//   FloatTexture displacement = material.get_displacement();
//   const Image *normal_map = material.get_normal_map();
//   if (displacement || normal_map) {
//     Vector3f dpdu, dpdv;
//     if (normal_map) {
//       // NormalMap(*normal_map, *this, &dpdu, &dpdv);
//     } else {
//       // bump_map(UniversalTextureEvaluator(), displacement, *this, &dpdu, &dpdv)
//     }
//
//     Normal3f ns(normalize(cross(dpdu, dpdv)));
//     set_shading_geometry(ns, dpdu, dpdv, shading.dndu, shading.dndv, false);
//   }
//
//   // Bsdf bsdf = material.get_bsdf(UniversalTextureEvaluator(), *this, lambda, scratch_buffer);
//   // if (bsdf && get_options().force_diffuse) {
//   //   SampledSpectrum r = bsdf.rho(wo, {sampler.get_1d()}, {sampler.get_1d()});
//   //   bsdf = Bsdf(shading.n, shading.dpdu, scratch_buffer.alloc<DiffuseBxdf>(r));
//   // }
//
//   return Bsdf{};
// }
// //
// // specula::Bssrdf specula::SurfaceInteraction::get_bssrdf(const RayDifferential &ray,
// //                                                         SampledWavelengths &lambda, Camera
// //                                                         camera, ScratchBuffer &scratch_buffer)
// {}
// //
// // SPECULA_CPU_GPU [[nodiscard]] specula::SampledSpectrum
// // specula::SurfaceInteraction::le(Vector3f w, const SampledWavelengths &lambda) const {}
