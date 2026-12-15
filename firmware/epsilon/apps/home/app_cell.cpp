#include "app_cell.h"

#include <assert.h>
#include <escher/rounded.h>
#include <escher/theme/color_picker.h>
#include <kandinsky/framebuffer.h>

#include <algorithm>

#include "app.h"
#include "wallpaper.h"

using namespace Escher;

namespace Home {

AppCell::AppCell()
    : HighlightCell(),
      m_image(0, 0, nullptr, 0),
      m_message((I18n::Message)0),
      m_externalName(nullptr),
      m_cardProgress(255),
      m_holdProgress(0),
      m_moving(false) {
  m_iconView.setBlendsOverScreen(true);
  m_iconView.setSize(KDSize(k_iconWidth, k_iconHeight));
}

void AppCell::drawRect(KDContext* ctx, KDRect rect) const {
  rect = rect.intersectedWith(bounds()).intersectedWith(
      ctx->clippingRect().relativeTo(ctx->origin()));
  if (rect.isEmpty()) {
    return;
  }
  assert(rect.width() <= Wallpaper::State::k_cellWidth &&
         rect.height() <= Wallpaper::State::k_cellHeight);
  KDColor* pixels = App::app()->wallpaperState().cellPixels;
  CellContext buffer(pixels, ctx->origin(), rect);
  drawBackground(&buffer, rect);
  KDRect icon = iconFrame();
  KDRect visibleIcon = rect.intersectedWith(icon);
  if (isVisible() && !visibleIcon.isEmpty()) {
    buffer.setClippingRect(visibleIcon.translatedBy(ctx->origin()));
    buffer.setOrigin(icon.origin().translatedBy(ctx->origin()));
    DrawRoundedIcon(&buffer, KDRect(KDPointZero, icon.size()),
                    m_externalName != nullptr, [&] {
      m_iconView.drawRect(&buffer, visibleIcon.relativeTo(icon.origin()));
    });
  }
  ctx->fillRectWithPixels(rect, pixels, nullptr);
}

void AppCell::drawBackground(KDContext* ctx, KDRect rect) const {
  KDColor background = ColorPicker::Resolve(ThemeComponent::DefaultBackground);
  if (!Wallpaper::Draw(ctx, rect)) {
    ctx->fillRect(rect, background);
  }
  if (!isVisible()) {
    return;
  }
  KDColor nameBackground = background;
  if (isHighlighted()) {
    uint8_t p = m_cardProgress;
    KDColor accent = ColorPicker::Resolve(ThemeComponent::TokenMainColor);
    KDColor outline = KDColor::Blend(accent, background, p);
    KDColor fill = KDColor::Blend(
        ColorPicker::Resolve(ThemeComponent::SurfaceSelectApps), background, p);
    KDRect card = cardFrame().trimmedBy(k_cardGrowth * (255 - p) / 255);
    Rounded::FillRect(ctx, card, outline, background);
    Rounded::FillRect(ctx, card.trimmedBy(m_moving ? 3 : 1), fill, outline);
    nameBackground = fill;
    if (m_holdProgress > 0) {
      KDRect bar = holdBarFrame();
      ctx->fillRect(bar, KDColor::Blend(accent, fill, 64));
      ctx->fillRect(KDRect(bar.x(), bar.y(), bar.width() * m_holdProgress / 255,
                           bar.height()),
                    accent);
    }
  }
  /* The name is centered below the icon and clipped to the card, so that a
   * very long name neither hides the card outline nor spills over the
   * neighboring cells. */
  KDRect nameFrame(cardFrame().x() + 2,
                   k_iconMargin + k_iconHeight + k_nameMargin,
                   cardFrame().width() - 4, KDFont::GlyphHeight(k_font));
  KDRect clip = ctx->clippingRect();
  if (!isHighlighted() && Wallpaper::Shown()) {
    // On a wallpaper, the name is written on a frosted plate
    const char* text = name();
    KDSize size = Wallpaper::TextSize(text, k_font);
    KDCoordinate width = std::min<KDCoordinate>(
        size.width() + 2 * k_platePadding, nameFrame.width());
    KDRect plate((bounds().width() - width) / 2, nameFrame.y() - 1, width,
                 size.height() + 2);
    ctx->setClippingRect(
        clip.intersectedWith(plate.translatedBy(ctx->origin())));
    Wallpaper::DrawFrosted(
        ctx, plate, ColorPicker::Resolve(ThemeComponent::DefaultBackground),
        k_plateOpacity);
    Wallpaper::DrawText(
        ctx, text,
        KDPoint((bounds().width() - size.width()) / 2, nameFrame.y()), k_font,
        ColorPicker::Resolve(ThemeComponent::TextDefault));
    ctx->setClippingRect(clip);
    return;
  }
  ctx->setClippingRect(
      clip.intersectedWith(nameFrame.translatedBy(ctx->origin())));
  ctx->alignAndDrawString(
      name(), nameFrame.origin(), nameFrame.size(),
      {.style = {.glyphColor = ColorPicker::Resolve(
                     isHighlighted() ? ThemeComponent::TextSelect
                                     : ThemeComponent::TextDefault),
                 .backgroundColor = nameBackground,
                 .font = k_font},
       .horizontalAlignment = KDGlyph::k_alignCenter});
  ctx->setClippingRect(clip);
}

void AppCell::setBuiltinAppDescriptor(const ::App::Descriptor* descriptor) {
  m_iconView.setThemedImage(descriptor->icon());
  m_message = descriptor->name();
  m_externalName = nullptr;
  markWholeFrameAsDirty();
}

void AppCell::setExternalApp(Ion::ExternalApps::App app) {
  m_externalName = app.name();
  m_message = (I18n::Message)0;
  /* The icon holds a transparency mask only if the app was made for a firmware
   * that draws one: the image view tells what the data holds once it
   * decompresses it. That data is not trusted: an icon whose size does not fit
   * an Image is not read at all. */
  const uint8_t* iconData = app.iconData();
  uint32_t iconSize = app.iconSize();
  if (iconSize > UINT16_MAX) {
    iconData = nullptr;
    iconSize = 0;
  }
  m_image = Image(k_iconWidth, k_iconHeight, iconData, iconSize, true);
  m_iconView.setSingleImage(&m_image);
  markWholeFrameAsDirty();
}

void AppCell::setVisible(bool visible) {
  if (isVisible() != visible) {
    Escher::HighlightCell::setVisible(visible);
    markWholeFrameAsDirty();
  }
}

void AppCell::setCardProgress(uint8_t progress) {
  if (m_cardProgress == progress) {
    return;
  }
  m_cardProgress = progress;
  markRectAsDirty(cardFrame());
}

void AppCell::setMoving(bool moving) {
  m_moving = moving;
  markWholeFrameAsDirty();
}

void AppCell::setHoldProgress(uint8_t progress) {
  if (m_holdProgress == progress) {
    return;
  }
  m_holdProgress = progress;
  markRectAsDirty(holdBarFrame());
}

KDRect AppCell::cardFrame() const {
  return KDRect(0, k_cardVerticalInset, bounds().width(),
                bounds().height() - 2 * k_cardVerticalInset);
}

KDRect AppCell::iconFrame() const {
  return KDRect((bounds().width() - k_iconWidth) / 2, k_iconMargin, k_iconWidth,
                k_iconHeight);
}

KDRect AppCell::holdBarFrame() const {
  KDRect card =
      cardFrame().trimmedBy(k_cardGrowth * (255 - m_cardProgress) / 255);
  KDRect bar = card.trimmedBy(k_holdBarMargin);
  return KDRect(bar.x(), bar.bottom() - k_holdBarHeight + 1, bar.width(),
                k_holdBarHeight);
}

const char* AppCell::name() const {
  if (m_externalName != nullptr) {
    return m_externalName;
  }
  return I18n::translate(m_message);
}

}  // namespace Home
