#pragma once

#include <escher/view.h>

namespace Escher {

class Window : public View {
 public:
  Window() : m_contentView(nullptr) {}
  // [vsync]: wait for the screen's refresh first
  void redraw(bool force = false, bool vsync = true);
  void setContentView(View* contentView);
  void setAbsoluteFrame(KDRect frame) { m_frame = frame; }
  /* Cooki: the next redraw slides the content in, from the right (1, a page
   * or an app opens) or from the left (-1, back), over what the screen still
   * shows. Until that redraw, the first request stands. Kept by the window
   * of the container (AppsWindow), in bytes it had spare: a new variable here
   * would move the storage in RAM. */
  static void RequestSlide(int8_t direction);

 protected:
#if ESCHER_VIEW_LOGGING
  const char* className() const override;
#endif
  int numberOfSubviews() const override;
  void layoutSubviews(bool force = false) override;
  View* subviewAtIndex(int index) override;
  View* m_contentView;
  // The slide asked for since the last redraw, forgotten once told
  virtual int takeSlide() { return 0; }

 private:
  constexpr static uint32_t k_slideDuration = 230;
  constexpr static uint32_t k_slideFramePeriod = 16;
  void slide(int direction);
};

}  // namespace Escher
