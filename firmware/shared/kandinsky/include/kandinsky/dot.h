#pragma once

#include <kandinsky/coordinate.h>

#include <algorithm>

template <KDCoordinate Size>
struct KDMask {
  uint8_t m_mask[Size][Size];
};

/* Each pixel is evaluated in 32*32 points, we could increase this number but
 * there is a limit on constexpr evaluations and it will be rounded to 256
 * values anyway. */
constexpr static int k_nbSubdivisions = 32;
constexpr static int k_scale = (k_nbSubdivisions * k_nbSubdivisions) / 256;

/* Creates an antialiased grayscale ring, centered in a buffer of Size×Size,
 * composed of all the points such that minRadius <= radius <= maxRadius.
 *
 *       XX##XX
 *     ##XXxxXX##
 *   XXXX      XXXX
 *   ##xx      xx##
 *   XXXX      XXXX
 *     ##XXxxXX##
 *       XX##XX
 *          <-->      minRadius
 *          <----->   maxRadius
 */
template <KDCoordinate Size>
constexpr KDMask<Size> KDMakeRing(float minRadius, float maxRadius) {
  /* We compute the grayscale value of each pixel of the mask by subdividing it
   * into nbSubdivisions^2 sub-pixels and testing if they belong to the ring. */
  KDMask<Size> result = {};
  float minRadius2 = minRadius * minRadius;
  float maxRadius2 = maxRadius * maxRadius;
  for (unsigned i = 0; i < Size; i++) {
    float x = i - Size / 2.0;
    for (unsigned j = 0; j < Size; j++) {
      float y = j - Size / 2.0;
      int n = 0;
      for (int pi = 0; pi < k_nbSubdivisions; pi++) {
        // (px,py) is the center of the sub-pixel (pi,pj) in the pixel (i,j)
        float px = x + (0.5 + pi) / static_cast<float>(k_nbSubdivisions);
        for (int pj = 0; pj < k_nbSubdivisions; pj++) {
          float py = y + (0.5 + pj) / static_cast<float>(k_nbSubdivisions);
          float r = px * px + py * py;
          if (minRadius2 <= r && r <= maxRadius2) {
            n++;
          }
        }
      }
      n = std::min(n / k_scale, 0xff);
      result.m_mask[i][j] = 0xff - n;
    }
  }
  return result;
}

template <KDCoordinate Size>
constexpr KDMask<Size> KDMakeDot(float radius) {
  return KDMakeRing<Size>(0.0f, radius);
}

/* Creates the antialiased mask of the top-left corner of a rounded rectangle,
 * whose corner circle is centered on the bottom-right pixel of the mask: the
 * quarter of disk is opaque (0x00), the rest is background (0xFF). Flip the
 * mask for the other corners.
 *
 *   XXXX###
 *   XXX#####
 *   XX######
 *   X#######
 *   X#######
 *   X#######  <-- center of the corner circle
 */
template <KDCoordinate Radius>
constexpr KDMask<Radius> KDMakeRoundedCorner() {
  KDMask<Radius> result = {};
  for (unsigned i = 0; i < Radius; i++) {
    for (unsigned j = 0; j < Radius; j++) {
      int n = 0;
      for (int pi = 0; pi < k_nbSubdivisions; pi++) {
        // (px,py) is the center of the sub-pixel (pi,pj) in the pixel (i,j)
        float px = i + (0.5 + pi) / static_cast<float>(k_nbSubdivisions);
        for (int pj = 0; pj < k_nbSubdivisions; pj++) {
          float py = j + (0.5 + pj) / static_cast<float>(k_nbSubdivisions);
          float x = Radius - px;
          float y = Radius - py;
          if (x * x + y * y <= Radius * Radius) {
            n++;
          }
        }
      }
      // The mask is read row by row: m_mask[row][column]
      result.m_mask[j][i] = 0xff - std::min(n / k_scale, 0xff);
    }
  }
  return result;
}
