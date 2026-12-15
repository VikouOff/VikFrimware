#if !PLATFORM_DEVICE
#include <stdlib.h>
#endif
#include <escher/glass.h>
#include <escher/rounded.h>
#include <kandinsky/dot.h>

#include <algorithm>

namespace Escher::Glass {

// fillRect, but for [holes]: what is around each is filled, piece by piece
static void fillExcept(KDContext* ctx, KDRect rect, KDColor color,
                       const KDRect* holes, int n) {
  if (rect.isEmpty()) {
    return;
  }
  for (; n > 0; holes++, n--) {
    KDRect h = holes->intersectedWith(rect);
    if (h.isEmpty()) {
      continue;
    }
#if !PLATFORM_DEVICE
    // shortcut: test only, what the views drawn next must cover shows if not
    if (getenv("VIK_HOLES")) {
      ctx->fillRect(h, KDColor::RGB24(0xFF0000));
    }
#endif
    // Above, below, then on its two sides: the next holes may cut them
    fillExcept(ctx, KDRect(rect.x(), rect.y(), rect.width(), h.y() - rect.y()),
               color, holes + 1, n - 1);
    fillExcept(ctx,
               KDRect(rect.x(), h.bottom() + 1, rect.width(),
                      rect.bottom() - h.bottom()),
               color, holes + 1, n - 1);
    fillExcept(ctx, KDRect(rect.x(), h.y(), h.x() - rect.x(), h.height()),
               color, holes + 1, n - 1);
    fillExcept(ctx,
               KDRect(h.right() + 1, h.y(), rect.right() - h.right(),
                      h.height()),
               color, holes + 1, n - 1);
    return;
  }
  ctx->fillRect(rect, color);
}

template <KDCoordinate R>
static void fillRounded(KDContext* ctx, KDRect rect, KDColor color,
                        const KDRect* holes = nullptr, int numberOfHoles = 0) {
  constexpr static KDMask<R> corner = KDMakeRoundedCorner<R>();
  KDCoordinate w = rect.width(), h = rect.height();
  fillExcept(ctx, KDRect(rect.x() + R, rect.y(), w - 2 * R, h), color, holes,
             numberOfHoles);
  fillExcept(ctx, KDRect(rect.x(), rect.y() + R, R, h - 2 * R), color, holes,
             numberOfHoles);
  fillExcept(ctx, KDRect(rect.right() - R + 1, rect.y() + R, R, h - 2 * R),
             color, holes, numberOfHoles);
  // Each corner reads what is under it: the mask is turned to face it
  for (int c = 0; c < 4; c++) {
    bool right = c & 1, bottom = c & 2;
    uint8_t mask[R * R];
    KDColor buffer[R * R];
    for (int j = 0; j < R; j++) {
      for (int i = 0; i < R; i++) {
        mask[j * R + i] =
            corner.m_mask[bottom ? R - 1 - j : j][right ? R - 1 - i : i];
      }
    }
    ctx->blendRectWithMask(
        KDRect(right ? rect.right() - R + 1 : rect.x(),
               bottom ? rect.bottom() - R + 1 : rect.y(), R, R),
        color, mask, buffer);
  }
}

/* Calls [draw] on the parts of [rect] outside the body of [pane], a rounded
 * rectangle of radius R: its cross, the three rectangles fillRounded fills.
 * What a pane will cover need not be drawn under it: each glass pixel costs. */
template <KDCoordinate R, typename F>
static void outsideCross(KDRect rect, KDRect pane, F draw) {
  if (pane.width() < 2 * R || pane.height() < 2 * R) {
    draw(rect);
    return;
  }
  KDCoordinate left = rect.left(), right = rect.right() + 1;
  KDCoordinate top = rect.top(), bottom = rect.bottom() + 1;
  KDCoordinate x0 = pane.left(), x1 = pane.right() + 1;
  KDCoordinate y0 = pane.top(), y1 = pane.bottom() + 1;
  // Bounds are [from, to): the part inside [rect] only, if any
  auto part = [&](KDCoordinate fromX, KDCoordinate fromY, KDCoordinate toX,
                  KDCoordinate toY) {
    fromX = std::max(fromX, left);
    toX = std::min(toX, right);
    fromY = std::max(fromY, top);
    toY = std::min(toY, bottom);
    if (fromX < toX && fromY < toY) {
      draw(KDRect(fromX, fromY, toX - fromX, toY - fromY));
    }
  };
  part(left, top, right, y0);  // above
  // The rows of the corners: outside the vertical bar
  part(left, y0, x0 + R, y0 + R);
  part(x1 - R, y0, right, y0 + R);
  // The rows between: outside the pane
  part(left, y0 + R, x0, y1 - R);
  part(x1, y0 + R, right, y1 - R);
  part(left, y1 - R, x0 + R, y1);
  part(x1 - R, y1 - R, right, y1);
  part(left, y1, right, bottom);  // below
}

// fillRounded, only where it shows outside the body of [pane]
template <KDCoordinate R>
static void fillRoundedOutside(KDContext* ctx, KDRect rect, KDColor color,
                               KDRect pane) {
  KDRect clip = ctx->clippingRect();
  outsideCross<R>(rect, pane, [&](KDRect part) {
    ctx->setClippingRect(
        clip.intersectedWith(part.translatedBy(ctx->origin())));
    fillRounded<R>(ctx, rect, color);
  });
  ctx->setClippingRect(clip);
}

void FillAroundPane(KDContext* ctx, KDRect rect, KDColor color, KDRect pane,
                    bool small) {
  auto fill = [&](KDRect part) { ctx->fillRect(part, color); };
  if (small) {
    outsideCross<5>(rect, pane, fill);
  } else {
    outsideCross<Rounded::k_cornerRadius>(rect, pane, fill);
  }
}

void FillRoundedRectUnder(KDContext* ctx, KDRect rect, KDColor color,
                          KDRect pane, bool small) {
  if (small) {
    fillRoundedOutside<5>(ctx, rect, color, pane);
  } else {
    fillRoundedOutside<Rounded::k_cornerRadius>(ctx, rect, color, pane);
  }
}

void FillRoundedRect(KDContext* ctx, KDRect rect, KDColor color, bool small) {
  if (small) {
    fillRounded<5>(ctx, rect, color);
  } else {
    fillRounded<Rounded::k_cornerRadius>(ctx, rect, color);
  }
}

template <KDCoordinate Radius>
static void drawPane(KDContext* ctx, KDRect rect, KDColor color, KDColor under,
                     uint8_t edges, const KDRect* holes, int numberOfHoles) {
  const GlassTokens& t = Tokens();
  /* The corners are blended over what is drawn: [under] is only there for
   * callers that have not drawn it yet. */
  (void)under;
  if (edges & Drop) {
    // The shadow it casts: the darkest glass, two pixels lower
    fillRoundedOutside<Radius>(ctx, rect.translatedBy(KDPoint(0, 2)),
                               Surface(KDGlass::Surface::Dim), rect);
  }
  fillRounded<Radius>(ctx, rect, color, holes, numberOfHoles);
  KDCoordinate inner = rect.width() - 2 * Radius;
  if (edges & Highlight) {
    ctx->fillRect(KDRect(rect.x() + Radius, rect.y(), inner, 1),
                  Gray(t.edgeHi));
  }
  if (edges & Shadow) {
    ctx->fillRect(KDRect(rect.x() + Radius, rect.bottom(), inner, 1),
                  Gray(t.edgeLo));
  }
}

void DrawPane(KDContext* ctx, KDRect rect, KDGlass::Surface surface,
              KDColor under, uint8_t edges, bool small, const KDRect* holes,
              int numberOfHoles) {
  KDColor color = Surface(surface);
  if (small) {
    drawPane<5>(ctx, rect, color, under, edges, holes, numberOfHoles);
  } else {
    drawPane<Rounded::k_cornerRadius>(ctx, rect, color, under, edges, holes,
                                      numberOfHoles);
  }
}

}  // namespace Escher::Glass
