#pragma once

#include <escher/theme/components.h>

#include "themed_image_view.h"

namespace Escher {

/* An image with transparency holds the colors of its pixels, then one byte of
 * transparency per pixel. The transparencies may be missing: an image then
 * holds its colors only, and is drawn opaque. Anything else is drawn as the
 * background. */
class TransparentThemedImageView : public ThemedImageView {
 public:
  using ThemedImageView::ThemedImageView;
  ThemeComponent backgroundColor() const { return m_backgroundColor; }
  void setBackgroundColor(ThemeComponent backgroundColor) {
    m_backgroundColor = backgroundColor;
  }
  /* Cooki: blend the image over what is already on screen under it (a
   * wallpaper, a card being animated) rather than over a uniform color. What
   * is under it must then be redrawn whenever the image is. */
  void setBlendsOverScreen(bool blends) { m_blendsOverScreen = blends; }
  void drawRect(KDContext* ctx, KDRect rect) const override;
  bool preventRightAlignedSubLabel(Type type) const override {
    return type == Type::Label;
  }
  void setHighlighted(bool highlighted) override;

 private:
  // App icon images are 55 x 56 = 3080
  constexpr static int k_maxTransparentImageSize = 55 * 56;
  constexpr static int k_maxImageWidth = 55;

  void blendInPlace(KDContext* ctx, KDColor* colorBuffer,
                    uint8_t* alphaBuffer) const;
  ThemeComponent m_backgroundColor = ThemeComponent::DefaultBackground;
  bool m_blendsOverScreen = false;
};

}  // namespace Escher
