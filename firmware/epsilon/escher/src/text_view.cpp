#include <escher/text_view.h>

#include <cmath>
#if !PLATFORM_DEVICE
#include <stdlib.h>
#endif

namespace Escher {

KDSize TextView::minimalSizeForOptimalDisplay() const {
  return KDFont::Font(textFormat().style.font)
      ->stringSize(text(), -1, m_lineSpacing);
}

void TextView::drawRect(KDContext* ctx, KDRect rect) const {
  if (text() == nullptr) {
    return;
  }
  KDGlyph::Format format = glyphFormat();
  KDColor background = format.style.backgroundColor;
  KDSize frame = bounds().size();
  /* Cooki: each glyph sends its own box, background included, and the boxes
   * of one line cover the rect the string measures (the fonts are of one
   * width): only around it is filled, each pixel computed and sent once.
   * Not with what draws nothing or measures otherwise (tab, \r, \n). */
  bool oneLine = true;
  for (const char* c = text(); *c != 0; c++) {
    oneLine = oneLine && *c != '\t' && *c != '\r' && *c != '\n';
  }
  if (oneLine) {
    KDSize size = KDFont::Font(format.style.font)->stringSize(text());
    if (size.width() <= frame.width() && size.height() <= frame.height()) {
      // Where alignAndDrawString puts it
      KDCoordinate x = std::round(format.horizontalAlignment *
                                  (frame.width() - size.width()));
      KDCoordinate y = std::ceil(format.verticalAlignment *
                                 (frame.height() - size.height()));
      KDCoordinate w = frame.width(), h = frame.height();
      ctx->fillRect(KDRect(0, 0, w, y), background);
      ctx->fillRect(KDRect(0, y + size.height(), w, h - y - size.height()),
                    background);
      ctx->fillRect(KDRect(0, y, x, size.height()), background);
      ctx->fillRect(KDRect(x + size.width(), y, w - x - size.width(),
                           size.height()),
                    background);
#if !PLATFORM_DEVICE
      // shortcut: test only, what the glyphs must cover shows if they do not
      if (getenv("VIK_HOLES")) {
        ctx->fillRect(KDRect(x, y, size.width(), size.height()),
                      KDColor::RGB24(0xFF0000));
      }
#endif
      ctx->alignAndDrawString(text(), KDPointZero, frame, format, -1,
                              m_lineSpacing);
      return;
    }
  }
  ctx->fillRect(bounds(), background);
  ctx->alignAndDrawString(text(), KDPointZero, frame, format, -1,
                          m_lineSpacing);
}

}  // namespace Escher
