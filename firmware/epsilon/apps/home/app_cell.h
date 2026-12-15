#pragma once

#include <apps/i18n.h>
#include <escher/app.h>
#include <escher/highlight_cell.h>
#include <escher/transparent_themed_image_view.h>
#include <ion/external_apps.h>
#include <kandinsky/dot.h>
#include <kandinsky/framebuffer.h>

namespace Home {

/* Keep screen coordinates in the context so wallpaper sampling stays fixed
 * while the cell moves. Only the framebuffer uses coordinates local to the
 * dirty rectangle. All blending reads RAM through this context. */
class CellContext : public KDContext {
 public:
  CellContext(KDColor* pixels, KDPoint origin, KDRect rect)
      : KDContext(origin, rect.translatedBy(origin)),
        m_framebuffer(pixels, rect.size()),
        m_bufferOrigin(clippingRect().origin()) {}

 private:
  void pushRect(KDRect rect, const KDColor* pixels) override {
    m_framebuffer.pushRect(rect.relativeTo(m_bufferOrigin), pixels);
  }
  void pushRectUniform(KDRect rect, KDColor color) override {
    m_framebuffer.pushRectUniform(rect.relativeTo(m_bufferOrigin), color);
  }
  void pullRect(KDRect rect, KDColor* pixels) override {
    m_framebuffer.pullRect(rect.relativeTo(m_bufferOrigin), pixels);
  }
  KDFrameBuffer m_framebuffer;
  KDPoint m_bufferOrigin;
};

/* Calls draw(), which draws an icon over [icon], then, for a game
 * ([external]), puts back what was under its rounded corners: games made for
 * older firmwares have square icons with white corners baked in. */
template <typename Draw>
void DrawRoundedIcon(KDContext* ctx, KDRect icon, bool external, Draw draw) {
  if (!external) {
    draw();
    return;
  }
  // The white corners of the games' icons reach 7 pixels: a radius of 12 covers them
  constexpr KDCoordinate R = 12;
  constexpr static KDMask<R> corner = KDMakeRoundedCorner<R>();
  KDColor under[4][R * R];
  auto cornerRect = [&](int c) {
    return KDRect(c & 1 ? icon.right() - R + 1 : icon.x(),
                  c & 2 ? icon.bottom() - R + 1 : icon.y(), R, R);
  };
  for (int c = 0; c < 4; c++) {
    ctx->getPixels(cornerRect(c), under[c]);
  }
  draw();
  for (int c = 0; c < 4; c++) {
    KDColor drawn[R * R];
    ctx->getPixels(cornerRect(c), drawn);
    for (int j = 0; j < R; j++) {
      for (int i = 0; i < R; i++) {
        // 255 outside the circle: there, what was under it
        uint8_t outside = corner.m_mask[c & 2 ? R - 1 - j : j][c & 1 ? R - 1 - i : i];
        drawn[j * R + i] = KDColor::Blend(under[c][j * R + i], drawn[j * R + i], outside);
      }
    }
    ctx->fillRectWithPixels(cornerRect(c), drawn, nullptr);
  }
}


/* A cell composes its wallpaper, card, name and icon in Home's scratch buffer
 * before sending the dirty rectangle to the display. */
class AppCell : public Escher::HighlightCell {
 public:
  AppCell();
  void drawRect(KDContext* ctx, KDRect rect) const override;

  void setVisible(bool visible) override;
  void reloadCell() override { markWholeFrameAsDirty(); }
  void setBuiltinAppDescriptor(const Escher::App::Descriptor* appDescriptor);
  void setExternalApp(Ion::ExternalApps::App app);

  // How far the card of the highlighted cell has appeared, 0 to 255
  void setCardProgress(uint8_t progress);
  // The card of an application being moved is outlined more thickly
  void setMoving(bool moving);
  /* While OK is held, how close the menu is to opening, 0 to 255, drawn as a
   * bar at the bottom of the card. 0 draws nothing. */
  void setHoldProgress(uint8_t progress);

 private:
  /* The icon is centered above the name. The highlighted cell is drawn as a
   * rounded card, outlined with the accent color. The card spans the whole
   * width of the cell so that the name of an application never covers its
   * outline. While it appears, the card grows from k_cardGrowth pixels
   * inside its frame and its colors fade in. */
  constexpr static KDCoordinate k_cardVerticalInset = 2;
  constexpr static KDCoordinate k_cardGrowth = 6;
  constexpr static KDCoordinate k_iconMargin = 12;
  constexpr static KDCoordinate k_iconWidth = 55;
  constexpr static KDCoordinate k_iconHeight = 56;
  constexpr static KDCoordinate k_nameMargin = 7;
  constexpr static KDCoordinate k_holdBarHeight = 3;
  constexpr static KDCoordinate k_holdBarMargin = 6;
  constexpr static KDFont::Size k_font = KDFont::Size::Small;
  constexpr static KDCoordinate k_platePadding = 3;
  constexpr static uint8_t k_plateOpacity = 170;
  KDRect cardFrame() const;
  KDRect iconFrame() const;
  KDRect holdBarFrame() const;
  void drawBackground(KDContext* ctx, KDRect rect) const;
  const char* name() const;
  Escher::TransparentThemedImageView m_iconView;
  Escher::Image m_image;
  I18n::Message m_message;
  const char* m_externalName;
  uint8_t m_cardProgress;
  uint8_t m_holdProgress;
  bool m_moving;
};

}  // namespace Home
