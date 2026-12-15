#include <escher/container.h>
#include <escher/layout_preferences.h>
#include <escher/window.h>
#include <ion.h>
#if !PLATFORM_DEVICE
#include <stdio.h>
#include <stdlib.h>

#include <chrono>
namespace KDGlass { extern unsigned long g_simPixels; }
namespace Ion::Display { extern unsigned long g_simPushed, g_simPushes, g_simCount[8]; extern unsigned char g_simOverdraw[240][320]; }
#include <string.h>
#endif
extern "C" {
#include <assert.h>
}

namespace Escher {

#if !PLATFORM_DEVICE
static bool s_frozen = false;  // screenshots: a step of a slide stays on screen
#endif

void Window::redraw(bool force, bool vsync) {
#if !PLATFORM_DEVICE
  if (s_frozen) {
    return;
  }
#endif
  if (force) {
    markWholeFrameAsDirty();
  }
  int direction = takeSlide();
  /* Not under a pop-up: what slides is the whole app, the page under the
   * pop-up included */
  if (direction != 0 && m_contentView != nullptr && App::app() != nullptr &&
      !App::app()->modalViewController()->isDisplayingModal()) {
    slide(direction);
    return;
  }
  if (vsync) {
    Ion::Display::waitForVBlank();
  }
#if !PLATFORM_DEVICE
  auto t0 = std::chrono::steady_clock::now();
  memset(Ion::Display::g_simOverdraw, 0, sizeof(Ion::Display::g_simOverdraw));
  unsigned long c0[8]; for (int i = 0; i < 8; i++) c0[i] = Ion::Display::g_simCount[i];
  unsigned long p0 = KDGlass::g_simPixels, q0 = Ion::Display::g_simPushed, n0 = Ion::Display::g_simPushes;
#endif
  View::redraw(bounds());
#if !PLATFORM_DEVICE
  long us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
  if (getenv("VIK_REDRAWS") && (KDGlass::g_simPixels != p0 || us > 50)) {
    fprintf(stderr, "REDRAW %ld us, glass pixels %lu, pushed %lu in %lu pushes\n", us, KDGlass::g_simPixels - p0, Ion::Display::g_simPushed - q0, Ion::Display::g_simPushes - n0);
    if (const char* path = getenv("VIK_OVERDRAW")) {
      if (FILE* f = fopen(path, "wb")) {
        fprintf(f, "P5 320 240 255\n");
        fwrite(Ion::Display::g_simOverdraw, 1, sizeof(Ion::Display::g_simOverdraw), f);
        fclose(f);
      }
    }
    fprintf(stderr, "  quant %lu grays %lu uniform %lu glyphs %lu paneRow %lu otherRow %lu\n", Ion::Display::g_simCount[0]-c0[0], Ion::Display::g_simCount[1]-c0[1], Ion::Display::g_simCount[2]-c0[2], Ion::Display::g_simCount[3]-c0[3], Ion::Display::g_simCount[4]-c0[4], Ion::Display::g_simCount[5]-c0[5]);
  }
#endif
}

void Window::slide(int direction) {
  /* The content is drawn further in at each step, the part of the screen it
   * has not reached yet keeping what it showed: it slides over the old page.
   * Moving a view of the same size only translates it, nothing is laid out
   * again. Each step is drawn when it is due: a slow step makes the next
   * ones skip ahead, so a slide always lasts its duration. */
  KDRect rest = relativeChildFrame(m_contentView);
  uint64_t start = Ion::Timing::millis();
  uint64_t next = start;
#if !PLATFORM_DEVICE
  const char* frozen = getenv("VIK_SLIDE");
#endif
  for (;;) {
    uint32_t elapsed = Ion::Timing::millis() - start;
    elapsed = elapsed < k_slideDuration ? elapsed : k_slideDuration;
    // 1 - (1 - x)^3: quick at first, landing softly
    int32_t x = 255 - elapsed * 255 / k_slideDuration;
    int32_t left = x * x * x / 65025;  // 255 down to 0
#if !PLATFORM_DEVICE
    if (frozen) {
      x = 255 - atoi(frozen);
      left = x * x * x / 65025;
    }
#endif
    KDCoordinate offset = direction * rest.width() * left / 255;
    setChildFrame(m_contentView, rest.translatedBy(KDPoint(offset, 0)), false);
    Ion::Display::waitForVBlank();
    View::redraw(bounds());
#if !PLATFORM_DEVICE
    if (frozen) {
      setChildFrame(m_contentView, rest, false);
      s_frozen = true;
      return;
    }
#endif
    if (left == 0) {
      return;
    }
    next += k_slideFramePeriod;
    uint64_t now = Ion::Timing::millis();
    if (next > now) {
      Ion::Timing::msleep(next - now);
    } else {
      next = now;
    }
  }
}

void Window::setContentView(View* contentView) {
  m_contentView = contentView;
  markWholeFrameAsDirty();
  layoutSubviews();
}

int Window::numberOfSubviews() const {
  return (m_contentView == nullptr ? 0 : 1);
}

View* Window::subviewAtIndex(int index) {
  assert(m_contentView != nullptr && index == 0);
  return m_contentView;
}

void Window::layoutSubviews(bool force) {
  if (m_contentView != nullptr) {
    setChildFrame(m_contentView, bounds(), force);
  }
}

#if ESCHER_VIEW_LOGGING
const char* Window::className() const { return "Window"; }

#endif

}  // namespace Escher
