#pragma once

#include <escher/view.h>
#include <escher/view_controller.h>
#include <stdint.h>

namespace Manager {

class Controller : public Escher::ViewController {
 public:
  Controller();
  Escher::View* view() override { return &m_view; }
  void viewWillAppear() override;
  bool handleEvent(Ion::Events::Event event) override;

 private:
  constexpr static int k_maxApps = 40;
  constexpr static int k_visibleRows = 5;

  struct Entry {
    uint8_t* address;
    uint32_t taken;  // whole sectors: what the app keeps from other apps
    uint8_t zone;
  };

  class ContentView : public Escher::View {
   public:
    ContentView(const Controller* controller) : m_controller(controller) {}
    void drawRect(KDContext* ctx, KDRect rect) const override;
    void redraw() { markWholeFrameAsDirty(); }
    // Only [rect] changed: the rest is not drawn again
    void redrawRect(KDRect rect) { markRectAsDirty(rect); }

   private:
    /* Cooki glass: the flash as a gauge recessed in a card of glass, each
     * app told apart by an etched pattern, the same in the gauge and by its
     * name: in 16 grays, colors would not tell them apart. */
    void drawGlass(KDContext* ctx, KDRect rect) const;
    const Controller* m_controller;
  };

  void load();
  void select(int index);

  ContentView m_view;
  Entry m_entries[k_maxApps];
  int m_count;
  uint32_t m_capacity;  // bytes the apps may take, in both zones
  int m_selected;
  int m_firstRow;
  bool m_confirming;
};

}  // namespace Manager
