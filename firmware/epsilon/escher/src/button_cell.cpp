#include <escher/glass.h>
#include <escher/button_cell.h>
#include <escher/theme/color_picker.h>

namespace Escher {

ButtonCell::ButtonCell(Responder* parentResponder, I18n::Message textBody,
                       Escher::Invocation invocation, Style style,
                       KDFont::Size fontSize, ThemeComponent textColor)
    : HighlightCell(),
      Responder(parentResponder),
      m_messageTextView(textBody,
                        {.style = {.glyphColor = textColor, .font = fontSize},
                         .horizontalAlignment = KDGlyph::k_alignCenter}),
      m_invocation(invocation),
      m_font(fontSize),
      m_style(style) {}

View* ButtonCell::subviewAtIndex(int index) {
  assert(index == 0);
  return &m_messageTextView;
}

bool ButtonCell::handleEvent(Ion::Events::Event event) {
  if (event == Ion::Events::OK || event == Ion::Events::EXE) {
    m_invocation.perform(this);
    return true;
  }
  return event == Ion::Events::Var || event == Ion::Events::Sto ||
         event == Ion::Events::Clear;
}

void ButtonCell::setHighlighted(bool highlight) {
  HighlightCell::setHighlighted(highlight);
  m_messageTextView.setHighlighted(highlight);
  // Background highlight is manual because the highlight color is custom
  m_messageTextView.setBackgroundColor(backgroundColor());
  markWholeFrameAsDirty();
}

void ButtonCell::drawBorder(KDContext* ctx, OMG::Direction direction, int index,
                            ThemeComponent color) const {
  assert(0 <= index && index <= numberOfBordersInDirection(direction));
  KDCoordinate width = bounds().width();
  KDCoordinate height = bounds().height();
  if (direction.isVertical()) {
    KDCoordinate y = direction.isUp() ? index * k_lineThickness
                                      : height - (index + 1) * k_lineThickness;
    ctx->fillRect(KDRect(0, y, width, k_lineThickness),
                  ColorPicker::Resolve(color));
  } else {
    assert(direction.isHorizontal());
    KDCoordinate x = direction.isLeft() ? index * k_lineThickness
                                        : width - (index + 1) * k_lineThickness;
    ctx->fillRect(KDRect(x, 0, k_lineThickness, height),
                  ColorPicker::Resolve(color));
  }
}

void ButtonCell::drawRect(KDContext* ctx, KDRect rect) const {
  if (Glass::On() && m_style != Style::None) {
    /* Cooki glass: a pane of raised glass on the wallpaper; once selected, a
     * short bar of the accent under its label */
    KDCoordinate w = bounds().width(), h = bounds().height();
    ctx->fillRect(bounds(), ColorPicker::Resolve(ThemeComponent::WallScreen));
    Glass::DrawPane(ctx, KDRect(0, 1, w, h - 4), KDGlass::Surface::Raised,
                    KDBlack);
    if (isHighlighted()) {
      ctx->fillRect(KDRect((w - 24) / 2, h - 7, 24, 2),
                    Glass::Gray(Glass::Tokens().accent));
    }
    return;
  }
  // Draw rectangle around cell
  if (m_style == Style::EmbossedLight) {
    drawBorder(ctx, OMG::Direction::Right(), 0,
               ThemeComponent::ButtonLightBorderMain);
    drawBorder(ctx, OMG::Direction::Up(), 0,
               ThemeComponent::ButtonLightBorderMain);
    drawBorder(ctx, OMG::Direction::Left(), 0,
               ThemeComponent::ButtonLightBorderMain);
    drawBorder(ctx, OMG::Direction::Down(), 0,
               ThemeComponent::ButtonLightShadow2);
    drawBorder(ctx, OMG::Direction::Down(), 1,
               ThemeComponent::ButtonLightShadow1);
    drawBorder(ctx, OMG::Direction::Down(), 2,
               ThemeComponent::ButtonLightBorderBottom);
  } else if (m_style == Style::EmbossedGray) {
    drawBorder(ctx, OMG::Direction::Right(), 0,
               ThemeComponent::ButtonGrayBorder);
    drawBorder(ctx, OMG::Direction::Up(), 0, ThemeComponent::ButtonGrayBorder);
    drawBorder(ctx, OMG::Direction::Left(), 1,
               ThemeComponent::ButtonGrayBorder);
    drawBorder(ctx, OMG::Direction::Down(), 1,
               ThemeComponent::ButtonGrayBorder);
    drawBorder(ctx, OMG::Direction::Left(), 0,
               ThemeComponent::ButtonGrayShadow);
    drawBorder(ctx, OMG::Direction::Down(), 0,
               ThemeComponent::ButtonGrayShadow);
  }
}

void ButtonCell::layoutSubviews(bool force) {
  KDCoordinate width = bounds().width();
  KDCoordinate height = bounds().height();
  if (Glass::On() && m_style != Style::None) {
    // Cooki glass: the label inside the pane, clear of its corners and edges
    setChildFrame(&m_messageTextView, KDRect(8, 3, width - 16, height - 11),
                  force);
    return;
  }
  int nLinesTop = numberOfBordersInDirection(OMG::Direction::Up());
  int nLinesBottom = numberOfBordersInDirection(OMG::Direction::Down());
  int nLinesLeft = numberOfBordersInDirection(OMG::Direction::Left());
  int nLinesRight = numberOfBordersInDirection(OMG::Direction::Right());
  setChildFrame(
      &m_messageTextView,
      KDRect(nLinesLeft * k_lineThickness, nLinesTop * k_lineThickness,
             width - (nLinesLeft + nLinesRight) * k_lineThickness,
             height - (nLinesTop + nLinesBottom) * k_lineThickness),
      force);
}

KDSize ButtonCell::minimalSizeForOptimalDisplay() const {
  KDSize textSize = m_messageTextView.minimalSizeForOptimalDisplay();
  KDCoordinate horizontalMargin, verticalMargin;
  if (m_font == KDFont::Size::Small) {
    if (m_style == Style::None) {
      horizontalMargin = k_horizontalMarginSmallFontWithoutBorders;
      verticalMargin = k_verticalMarginSmallFontWithoutBorders;
    } else {
      assert(m_style == Style::EmbossedGray || m_style == Style::EmbossedLight);
      horizontalMargin = k_horizontalMarginSmallFontWithBorders;
      verticalMargin = k_verticalMarginSmallFontWithBorders;
    }
  } else {
    assert(m_font == KDFont::Size::Large);
    assert(m_style == Style::EmbossedGray || m_style == Style::EmbossedLight);
    horizontalMargin = k_horizontalMarginLargeFontWithBorders;
    verticalMargin = k_verticalMarginLargeFontWithBorders;
  }
  return textSize + KDSize(horizontalMargin, verticalMargin);
}

int ButtonCell::numberOfBordersInDirection(OMG::Direction direction) const {
  if (m_style == Style::None) {
    return 0;
  }
  if (direction.isLeft()) {
    return 1 + (m_style == Style::EmbossedGray);
  }
  if (direction.isDown()) {
    return 2 + (m_style == Style::EmbossedLight);
  }
  assert(direction.isUp() || direction.isRight());
  return 1;
}

}  // namespace Escher
