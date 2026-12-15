#pragma once

#include <escher/view_controller.h>
#include <kandinsky/margins.h>

namespace Escher {

class ModalViewController : public ViewController {
 public:
  ModalViewController(Responder* parentResponder, ViewController* child);
  View* view() override;

  bool handleEvent(Ion::Events::Event event) override;
  void displayModalViewController(ViewController* vc, float verticalAlignment,
                                  float horizontalAlignment,
                                  KDMargins margins = {},
                                  bool growingOnly = false);
  void reloadModal();
  void dismissModal();
  bool isDisplayingModal() const;
  void dismissPotentialModal() {
    if (isDisplayingModal()) {
      dismissModal();
    }
  }
  void initView() override;
  void refetchMainView();
  void viewWillAppear() override;
  void viewDidDisappear() override;
  ViewController* currentModalViewController() const {
    return m_currentModalViewController;
  };
  void setPreviousResponder(Responder* responder) {
    m_previousResponder = responder;
  }

 protected:
  void reloadView();
  void handleResponderChainEvent(ResponderChainEvent event) override;

 private:
  /* Cooki glass: the glass around a pop-up, between the app and the pop-up.
   * Vitrine: a card floating where the pop-up is, a ring of glass with a lit
   * top edge and a cast shadow. Atlas: every pop-up is a sheet rising from the
   * bottom of the screen, its lip rounded, with a grabber. */
  class GlassFrameView : public View {
   public:
    void drawRect(KDContext* ctx, KDRect rect) const override;
    // How far it reaches out of the pop-up on each side
    static KDMargins Insets();
    constexpr static KDCoordinate k_vitrineRing = 3;
    constexpr static KDCoordinate k_atlasLip = 10;
  };

  class ContentView : public View {
   public:
    ContentView();
    void setMainView(View* regularView);
    int numberOfSubviews() const override;
    View* subviewAtIndex(int index) override;
    void layoutSubviews(bool force = false) override;
    void presentModalView(View* modalView, float verticalAlignment,
                          float horizontalAlignment, KDMargins margins,
                          bool growingOnly);
    void dismissModalView();
    bool isDisplayingModal() const;
    void reload();

   private:
    KDSize minimalSizeForOptimalDisplay() const override {
      return m_isDisplayingModal
                 ? m_currentModalView->minimalSizeForOptimalDisplay()
                 : m_regularView->minimalSizeForOptimalDisplay();
    }
    KDRect modalViewFrame() const;
    bool hasGlassFrame() const;
    GlassFrameView m_glassFrame;
    View* m_regularView;
    View* m_currentModalView;
    bool m_isDisplayingModal;
    float m_verticalAlignment;
    float m_horizontalAlignment;
    KDMargins m_margins;
    bool m_modalGrowingOnly;
  };

  ContentView m_contentView;
  Responder* m_previousResponder;
  ViewController* m_currentModalViewController;
  ViewController* m_regularViewController;
};

}  // namespace Escher
