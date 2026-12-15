#include <escher/glass.h>
#include <escher/metric.h>
#include <escher/stack_header_view.h>
#include <escher/theme/color_picker.h>
#include <escher/view_controller.h>
extern "C" {
#include <assert.h>
}

namespace Escher {

StackHeaderView::StackHeaderView(const ViewController* controller,
                                 ThemeComponent textColor,
                                 ThemeComponent backgroundColor,
                                 ThemeComponent separatorColor,
                                 ThemeComponent borderColor)
    : View(),
      m_textColor(textColor),
      m_backgroundColor(backgroundColor),
      m_separatorColor(separatorColor),
      m_borderColor(borderColor),
      m_controller(controller) {
  markWholeFrameAsDirty();
}

void StackHeaderView::drawRect(KDContext* ctx, KDRect rect) const {
  KDRect b = bounds();
  if (Glass::On()) {
    /* Cooki glass. Headers of pop-ups are written on the glass of the pop-up,
     * over a hairline. The others follow the layout: in Vitrine the title
     * floats over the wallpaper, under the floating title of the app; in
     * Atlas it is a second, quieter line of the bar, aligned with its title.
     */
    bool popUp = m_backgroundColor == ThemeComponent::BannerPurple;
    bool band = !popUp && Glass::CurrentLayout() == Glass::Layout::Atlas;
    KDColor background = ColorPicker::Resolve(
        popUp  ? ThemeComponent::BackgroundPopup
        : band ? ThemeComponent::BannerPurple
               : ThemeComponent::WallScreen);
    ctx->fillRect(b, background);
    if (popUp || band) {
      const GlassTokens& t = Glass::Tokens();
      ctx->fillRect(KDRect(popUp ? 8 : 0, b.height() - 1,
                           b.width() - (popUp ? 16 : 0), 1),
                    Glass::Gray(popUp ? t.line : t.edgeLo));
    }
    ctx->alignAndDrawString(
        m_controller->title(), KDPoint(band ? 10 : 0, 0),
        KDSize(b.width() - (band ? 10 : 0), b.height() - 1),
        {.style = {.glyphColor = ColorPicker::Resolve(
                       band ? ThemeComponent::TextChromeSecondary
                            : ThemeComponent::TextDefault),
                   .backgroundColor = background,
                   .font = k_font},
         .horizontalAlignment =
             band ? KDGlyph::k_alignLeft : KDGlyph::k_alignCenter,
         .verticalAlignment = KDGlyph::k_alignCenter});
    return;
  }
  DrawInnerBorderOfRect(
      ctx, b, k_separatorThickness, ColorPicker::Resolve(m_borderColor),
      Mask{.top = false, .right = true, .bottom = false, .left = true});
  DrawInnerBorderOfRect(
      ctx, b, k_separatorThickness, ColorPicker::Resolve(m_separatorColor),
      Mask{.top = true, .right = false, .bottom = true, .left = false});
  DrawInnerRect(ctx, b, m_backgroundColor);
  // Write title
  ctx->alignAndDrawString(
      m_controller->title(), KDPointZero, bounds().size(),
      {.style = {.glyphColor = ColorPicker::Resolve(m_textColor),
                 .backgroundColor = ColorPicker::Resolve(m_backgroundColor),
                 .font = k_font},
       .horizontalAlignment = KDGlyph::k_alignCenter});
}

#if ESCHER_VIEW_LOGGING
const char* StackHeaderView::className() const { return "StackViewHeader"; }

void StackHeaderView::logAttributes(std::ostream& os) const {
  View::logAttributes(os);
  os << " name=\"" << m_controller->title() << "\"";
}
#endif

}  // namespace Escher
