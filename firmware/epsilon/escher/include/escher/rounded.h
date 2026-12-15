#pragma once

#include <assert.h>
#include <kandinsky/context.h>
#include <kandinsky/dot.h>

namespace Escher {

class Rounded {
 public:
  // Radius of the rounded corners drawn in the UI
  constexpr static KDCoordinate k_cornerRadius = 8;

  /* Fills a rounded rectangle. The corners are blended with [background],
   * which must be the uniform color found behind them. */
  template <KDCoordinate Radius = k_cornerRadius>
  static void FillRect(KDContext* ctx, KDRect rect, KDColor color,
                       KDColor background) {
    assert(rect.width() > 2 * Radius && rect.height() > 2 * Radius);
    constexpr static const KDMask<Radius> corner =
        KDMakeRoundedCorner<Radius>();
    KDCoordinate width = rect.width();
    KDCoordinate height = rect.height();
    KDCoordinate radius = Radius;
    // The cross covering everything but the corners
    ctx->fillRect(
        KDRect(rect.x() + radius, rect.y(), width - 2 * radius, height), color);
    ctx->fillRect(
        KDRect(rect.x(), rect.y() + radius, radius, height - 2 * radius),
        color);
    ctx->fillRect(KDRect(rect.x() + width - radius, rect.y() + radius, radius,
                         height - 2 * radius),
                  color);
    // The corners
    const uint8_t* mask = &corner.m_mask[0][0];
    KDColor workingBuffer[Radius * Radius];
    ctx->fillRectWithMask(KDRect(rect.x(), rect.y(), radius, radius), color,
                          background, mask, workingBuffer);
    ctx->fillRectWithMask(
        KDRect(rect.x() + width - radius, rect.y(), radius, radius), color,
        background, mask, workingBuffer, true, false);
    ctx->fillRectWithMask(
        KDRect(rect.x(), rect.y() + height - radius, radius, radius), color,
        background, mask, workingBuffer, false, true);
    ctx->fillRectWithMask(KDRect(rect.x() + width - radius,
                                 rect.y() + height - radius, radius, radius),
                          color, background, mask, workingBuffer, true, true);
  }

  /* Fills a rounded rectangle with [fillColor] inside a one pixel [color]
   * outline. */
  static void StrokeAndFillRect(KDContext* ctx, KDRect rect, KDColor color,
                                KDColor fillColor, KDColor background) {
    FillRect(ctx, rect, color, background);
    FillRect(ctx, rect.trimmedBy(1), fillColor, color);
  }
};

}  // namespace Escher
