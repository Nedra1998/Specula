#include "specula/interaction.hpp"

#include "specula/macros.hpp"
#include "specula/util/math.hpp"

SPECULA_CPU_GPU void specula::SurfaceInteraction::compute_differentials(const RayDifferential &ray,
                                                                        Camera camera,
                                                                        int samples_per_pixel) {
  // TODO: Uncomment when options have been implemented
  // if (get_options().disable_texture_filtering) {
  //   dudx = dudy = dvdx = dvdy = 0;
  //   dpdx = dpdy = Vector3f(0, 0, 0);
  //   return;
  // }

  if (ray.has_differentials && dot(n, ray.rx_direction) != 0 && dot(n, ray.ry_direction) != 0) {
    Float d = -dot(n, Vector3f(p()));
    Float tx = (-dot(n, Vector3f(ray.rx_origin)) - d) / dot(n, ray.rx_direction);
    DASSERT(!isinf(tx) && !isnan(tx));
    Point3f px = ray.rx_origin + tx * ray.rx_direction;

    Float ty = (-dot(n, Vector3f(ray.ry_origin)) - d) / dot(n, ray.ry_direction);
    DASSERT(!isinf(ty) && !isnan(ty));
    Point3f py = ray.ry_origin + ty * ray.ry_direction;

    dpdx = px - p();
    dpdy = py - p();
  } else {
    // TODO: uncomment when the camera interfaces have been implemented
    // camera.approximate_dp_dxy(p(), n, time, samples_per_pixel, &dpdx, &dpdy);
  }

  Float ata00 = dot(dpdu, dpdu), ata01 = dot(dpdu, dpdv), ata11 = dot(dpdv, dpdv);
  Float inv_det = 1 / difference_of_products(ata00, ata11, ata01, ata01);
  inv_det = isfinite(inv_det) ? inv_det : 0.0f;

  Float atb0x = dot(dpdu, dpdx), atb1x = dot(dpdv, dpdx);
  Float atb0y = dot(dpdu, dpdy), atb1y = dot(dpdv, dpdy);

  dudx = difference_of_products(ata11, atb0x, ata01, atb1x) * inv_det;
  dvdx = difference_of_products(ata00, atb1x, ata01, atb0x) * inv_det;
  dudy = difference_of_products(ata11, atb0y, ata01, atb1y) * inv_det;
  dvdy = difference_of_products(ata00, atb1y, ata01, atb0y) * inv_det;

  dudx = isfinite(dudx) ? clamp(dudx, -1e8f, 1e8f) : 0.0f;
  dvdx = isfinite(dvdx) ? clamp(dvdx, -1e8f, 1e8f) : 0.0f;
  dudy = isfinite(dudy) ? clamp(dudy, -1e8f, 1e8f) : 0.0f;
  dvdy = isfinite(dvdy) ? clamp(dvdy, -1e8f, 1e8f) : 0.0f;
}
