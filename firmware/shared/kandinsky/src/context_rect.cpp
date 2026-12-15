#include <assert.h>
#include <kandinsky/context.h>
#include <kandinsky/glass.h>
#if !PLATFORM_DEVICE
#include <stdio.h>
#include <stdlib.h>
#endif

KDRect KDContext::relativeRect(KDRect rect) {
  return rect.intersectedWith(m_clippingRect).relativeTo(m_origin);
}

KDRect KDContext::absoluteFillRect(KDRect rect) {
  // If rect is huge, it is safer to intersect it first and then translate it
  return rect.intersectedWith(m_clippingRect.relativeTo(m_origin))
      .translatedBy(m_origin);
}

void KDContext::fillRect(KDRect rect, KDColor color) {
  KDRect absoluteRect = absoluteFillRect(rect);
  if (absoluteRect.isEmpty()) {
    return;
  }
  if (KDGlass::IsSurface(color)) {
    /* Cooki glass: the surface is painted where it lands, a row at a time, as
     * many rows as the buffer holds sent at once. They are grays already. */
#if !PLATFORM_DEVICE
    if (getenv("VIK_FILLS")) fprintf(stderr, "FILL kind %d %d,%d %dx%d\n", (uint16_t)color & 7, absoluteRect.x(), absoluteRect.y(), absoluteRect.width(), absoluteRect.height());
#endif
    constexpr KDCoordinate k_chunk = 320;
    KDColor rows[k_chunk];
    for (KDCoordinate x = absoluteRect.left(); x <= absoluteRect.right();
         x += k_chunk) {
      KDCoordinate width =
          std::min<KDCoordinate>(k_chunk, absoluteRect.right() - x + 1);
      KDCoordinate count = k_chunk / width;
      for (KDCoordinate y = absoluteRect.top(); y <= absoluteRect.bottom();
           y += count) {
        KDCoordinate n =
            std::min<KDCoordinate>(count, absoluteRect.bottom() - y + 1);
        KDGlass::Block(color, x, y, width, n, rows);
        pushGrays(KDRect(x, y, width, n), rows);
      }
    }
    return;
  }
  pushRectUniform(absoluteRect, color);
}

/* Note: we support the case where workingBuffer IS equal to pixels */
void KDContext::fillRectWithPixels(KDRect rect, const KDColor* pixels,
                                   KDColor* workingBuffer, bool grays) {
  // Cooki glass: pixels already among the 16 grays are sent as they are
  auto push = [&](KDRect r, const KDColor* p) {
    if (grays) {
      pushGrays(r, p);
    } else {
      pushRect(r, p);
    }
  };
  KDRect absoluteRect = absoluteFillRect(rect);

  if (absoluteRect.isEmpty()) {
    return;
  }

  /* Caution:
   * The absoluteRect may have a SMALLER size than the original rect because it
   * has been clipped. Therefore we cannot assume that the mask can be read as a
   * continuous area. */

  if (absoluteRect.width() == rect.width() &&
      absoluteRect.height() == rect.height()) {
    push(absoluteRect, pixels);
    return;
  }

  KDCoordinate startingI = m_clippingRect.x() - rect.translatedBy(m_origin).x();
  KDCoordinate startingJ = m_clippingRect.y() - rect.translatedBy(m_origin).y();
  startingI = std::max<KDCoordinate>(0, startingI);
  startingJ = std::max<KDCoordinate>(0, startingJ);

  /* If the rect has indeed been clipped, we only want to push the correct
   * discontinuous extract of pixels. We want also to minimize calls to pushRect
   * (time consuming). If a working buffer is available, we can fill it by
   * concatenating extracted rows of 'pixels' to call pushRect only once on the
   * absoluteRect. However, if we do not have a working buffer, we push row by
   * row extracts of 'pixels' calling pushRect multiple times. */

  if (workingBuffer == nullptr) {
    for (KDCoordinate j = 0; j < absoluteRect.height(); j++) {
      KDRect absoluteRow = KDRect(absoluteRect.x(), absoluteRect.y() + j,
                                  absoluteRect.width(), 1);
      KDColor* rowPixels =
          (KDColor*)pixels + startingI + rect.width() * (startingJ + j);
      push(absoluteRow, rowPixels);
    }
  } else {
    for (KDCoordinate j = 0; j < absoluteRect.height(); j++) {
      for (KDCoordinate i = 0; i < absoluteRect.width(); i++) {
        workingBuffer[i + absoluteRect.width() * j] =
            pixels[startingI + i + rect.width() * (startingJ + j)];
      }
    }
    push(absoluteRect, workingBuffer);
  }
}

void KDContext::fillRectWithMask(KDRect rect, KDColor color, KDColor background,
                                 const uint8_t* mask, KDColor* workingBuffer,
                                 bool horizontalFlip, bool verticalFlip) {
  KDRect absoluteRect = absoluteFillRect(rect);

  /* Caution:
   * The absoluteRect may have a SMALLER size than the original rect because it
   * has been clipped. Therefore we cannot assume that the mask can be read as a
   * continuous area. */

  KDCoordinate startingI =
      horizontalFlip
          ? rect.translatedBy(m_origin).right() - m_clippingRect.right()
          : m_clippingRect.x() - rect.translatedBy(m_origin).x();
  KDCoordinate startingJ =
      verticalFlip
          ? rect.translatedBy(m_origin).bottom() - m_clippingRect.bottom()
          : m_clippingRect.y() - rect.translatedBy(m_origin).y();
  startingI = std::max<KDCoordinate>(0, startingI);
  startingJ = std::max<KDCoordinate>(0, startingJ);
  KDColor* currentPixelAddress = workingBuffer;
  int deltaCol = 1;
  int deltaRow = 0;  // columns increment rows naturally
  if (horizontalFlip) {
    currentPixelAddress += absoluteRect.width() - 1;
    deltaCol = -1;
    deltaRow = 2;
  }
  if (verticalFlip) {
    currentPixelAddress += absoluteRect.width() * (absoluteRect.height() - 1);
    deltaRow -= 2;
  }
  deltaRow *= absoluteRect.width();
  const uint8_t* currentMaskAddress =
      mask + startingI + rect.width() * startingJ;
  // Cooki glass: either color may be a surface, painted where it lands
  bool glass = KDGlass::IsSurface(color) || KDGlass::IsSurface(background);
  for (KDCoordinate j = 0; j < absoluteRect.height(); j++) {
    for (KDCoordinate i = 0; i < absoluteRect.width(); i++) {
      if (glass) {
        int offset = currentPixelAddress - workingBuffer;
        int x = absoluteRect.x() + offset % absoluteRect.width();
        int y = absoluteRect.y() + offset / absoluteRect.width();
        *currentPixelAddress =
            KDColor::Blend(KDGlass::Pixel(background, x, y),
                           KDGlass::Pixel(color, x, y), *currentMaskAddress);
      } else {
        *currentPixelAddress =
            KDColor::Blend(background, color, *currentMaskAddress);
      }
      currentMaskAddress++;
      currentPixelAddress += deltaCol;
    }
    currentMaskAddress += rect.width() - absoluteRect.width();
    currentPixelAddress += deltaRow;
  }
  pushRect(absoluteRect, workingBuffer);
}

/* [workingBuffer] must be at least rect.size. Same for [mask] size, unless
 * maskIsUniform is true. In that case only *mask will be used.
 * TODO: should we avoid pullRect by giving a 'memory' working buffer? */
void KDContext::privateBlendRectWithMask(KDRect rect, KDColor color,
                                         const uint8_t* mask,
                                         KDColor* workingBuffer,
                                         bool maskIsUniform) {
  KDRect absoluteRect = absoluteFillRect(rect);
  // Cooki glass: nothing to read nor send (a corner clipped away)
  if (absoluteRect.isEmpty()) {
    return;
  }

  /* Caution:
   * The absoluteRect may have a SMALLER size than the original rect because it
   * has been clipped. Therefore we cannot assume that the mask can be read as a
   * continuous area. */

  pullRect(absoluteRect, workingBuffer);
  /* Cooki glass: what [color] is under the rect, worked out at once when it is
   * small (corners), else a row at a time */
  KDCoordinate w = absoluteRect.width();
  constexpr int k_blockPixels = 256;
  bool block = w * absoluteRect.height() <= k_blockPixels;
  KDColor colors[320];  // a row of the screen, or a block
  if (block) {
    KDGlass::Block(color, absoluteRect.x(), absoluteRect.y(), w,
                   absoluteRect.height(), colors);
  }
  KDCoordinate startingI = m_clippingRect.x() - rect.translatedBy(m_origin).x();
  KDCoordinate startingJ = m_clippingRect.y() - rect.translatedBy(m_origin).y();
  startingI = std::max<KDCoordinate>(0, startingI);
  startingJ = std::max<KDCoordinate>(0, startingJ);
  for (KDCoordinate j = 0; j < absoluteRect.height(); j++) {
    if (!block) {
      KDGlass::Row(color, absoluteRect.x(), absoluteRect.y() + j, w, colors);
    }
    const KDColor* row = block ? colors + j * w : colors;
    for (KDCoordinate i = 0; i < absoluteRect.width(); i++) {
      KDColor* currentPixelAddress =
          workingBuffer + i + absoluteRect.width() * j;
      const uint8_t* currentMaskAddress =
          mask +
          (maskIsUniform ? 0 : i + startingI + rect.width() * (j + startingJ));
      *currentPixelAddress = KDColor::Blend(
          *currentPixelAddress,
          row[i],
          *currentMaskAddress);
    }
  }
  pushRect(absoluteRect, workingBuffer);
}

void KDContext::strokeRect(KDRect rect, KDColor color) {
  fillRect(KDRect(rect.origin(), rect.width(), 1), color);
  fillRect(KDRect(KDPoint(rect.x(), rect.bottom()), rect.width(), 1), color);
  fillRect(KDRect(rect.origin(), 1, rect.height()), color);
  fillRect(KDRect(KDPoint(rect.right(), rect.y()), 1, rect.height()), color);
}
