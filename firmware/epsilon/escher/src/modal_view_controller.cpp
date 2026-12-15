#include <assert.h>
#include <escher/container.h>
#include <escher/glass.h>
#include <escher/rounded.h>

#include <algorithm>
#include <escher/modal_view_controller.h>

namespace Escher {

/* Cooki glass */

KDMargins ModalViewController::GlassFrameView::Insets() {
  if (Glass::CurrentLayout() == Glass::Layout::Atlas) {
    return KDMargins(0, 0, k_atlasLip, 0);
  }
  return KDMargins(k_vitrineRing, k_vitrineRing, k_vitrineRing,
                   k_vitrineRing + 2);
}

void ModalViewController::GlassFrameView::drawRect(KDContext* ctx,
                                                   KDRect rect) const {
  constexpr KDCoordinate r = 5;
  const GlassTokens& t = Glass::Tokens();
  KDColor sheet = Glass::Surface(KDGlass::Surface::Sheet);
  KDCoordinate w = bounds().width(), h = bounds().height();
  if (Glass::CurrentLayout() == Glass::Layout::Atlas) {
    // The lip of the sheet: rounded at both ends, lit, with a grabber
    constexpr KDCoordinate l = k_atlasLip;
    // Taller than the lip: its lower corners are under the pop-up
    Glass::FillRoundedRect(ctx, KDRect(0, 0, w, l + 12), sheet, true);
    ctx->fillRect(KDRect(r, 0, w - 2 * r, 1), Glass::Gray(t.edgeHi));
    ctx->fillRect(KDRect((w - 28) / 2, 4, 28, 3), Glass::Gray(t.lineStrong));
    return;
  }
  // A ring of glass round the pop-up, and the shadow it casts
  KDCoordinate bottom = h - 2;  // where the shadow begins
  KDColor shadow = Glass::Surface(KDGlass::Surface::Dim);
  /* The shadow then the ring, each a rounded rectangle whose corners show
   * the app under them; the pop-up covers their middle */
  Glass::FillRoundedRect(ctx, KDRect(0, 2, w, bottom), shadow, true);
  Glass::FillRoundedRect(ctx, KDRect(0, 0, w, bottom), sheet, true);
  ctx->fillRect(KDRect(r, 0, w - 2 * r, 1), Glass::Gray(t.edgeHi));
  ctx->fillRect(KDRect(r, bottom - 1, w - 2 * r, 1), Glass::Gray(t.edgeLo));
}

ModalViewController::ContentView::ContentView()
    : View(),
      m_regularView(nullptr),
      m_currentModalView(nullptr),
      m_isDisplayingModal(false),
      m_verticalAlignment(0.0f),
      m_horizontalAlignment(0.0f),
      m_margins() {}

void ModalViewController::ContentView::setMainView(View* regularView) {
  if (m_regularView != regularView) {
    m_regularView = regularView;
  }
}

bool ModalViewController::ContentView::hasGlassFrame() const {
  return Glass::On() && m_isDisplayingModal && modalViewFrame() != bounds();
}

int ModalViewController::ContentView::numberOfSubviews() const {
  return 1 + m_isDisplayingModal + hasGlassFrame();
}

View* ModalViewController::ContentView::subviewAtIndex(int index) {
  switch (index) {
    case 0:
      return m_regularView;
    case 1:
      if (hasGlassFrame()) {
        return &m_glassFrame;
      }
      [[fallthrough]];
    case 2:
      if (numberOfSubviews() >= 2) {
        return m_currentModalView;
      } else {
        assert(false);
        return nullptr;
      }
    default:
      assert(false);
      return nullptr;
  }
}

KDRect ModalViewController::ContentView::modalViewFrame() const {
  KDSize modalSize = m_isDisplayingModal
                         ? m_currentModalView->minimalSizeForOptimalDisplay()
                         : KDSizeZero;
  KDMargins margins = m_margins;
  float verticalAlignment = m_verticalAlignment;
  bool sheet = false;
  if (Glass::On() && Glass::CurrentLayout() == Glass::Layout::Atlas &&
      m_isDisplayingModal) {
    /* Cooki glass: in Atlas, a pop-up is a sheet rising from the bottom, as
     * wide as the screen */
    margins = KDMargins(0, 0,
                        std::max<KDCoordinate>(margins.top(),
                                               GlassFrameView::Insets().top()),
                        0);
    verticalAlignment = 1.0f;
    sheet = true;
  }
  KDCoordinate availableHeight = bounds().height() - margins.height();
  KDCoordinate modalHeight = modalSize.height();
  modalHeight = modalHeight == 0 ? availableHeight
                                 : std::min(modalHeight, availableHeight);
  KDCoordinate availableWidth = bounds().width() - margins.width();
  KDCoordinate modalWidth = modalSize.width();
  modalWidth = modalWidth == 0 || sheet ? availableWidth
                                        : std::min(modalWidth, availableWidth);
  KDRect modalViewFrame(
      KDPoint(m_horizontalAlignment * (availableWidth - modalWidth),
              verticalAlignment * (availableHeight - modalHeight))
          .translatedBy(margins.topLeftPoint()),
      {modalWidth, modalHeight});
  return modalViewFrame;
}

void ModalViewController::ContentView::layoutSubviews(bool force) {
  assert(m_regularView != nullptr);
  if (m_isDisplayingModal) {
    assert(m_currentModalView != nullptr);
    KDRect oldFrame = relativeChildFrame(m_currentModalView);
    KDRect modalFrame = modalViewFrame();
    if (m_modalGrowingOnly) {
      modalFrame = modalFrame.unionedWith(oldFrame);
    }
    setChildFrame(m_regularView, modalFrame == bounds() ? KDRectZero : bounds(),
                  force);
    setChildFrame(m_currentModalView, modalFrame,
                  force || oldFrame == modalFrame);
    if (hasGlassFrame()) {
      KDMargins in = GlassFrameView::Insets();
      setChildFrame(&m_glassFrame,
                    KDRect(modalFrame.x() - in.left(), modalFrame.y() - in.top(),
                           modalFrame.width() + in.width(),
                           modalFrame.height() + in.height())
                        .intersectedWith(bounds()),
                    true);
    } else {
      setChildFrame(&m_glassFrame, KDRectZero, force);
    }
  } else {
    setChildFrame(&m_glassFrame, KDRectZero, force);
    setChildFrame(m_regularView, bounds(), force);
    if (m_currentModalView) {
      setChildFrame(m_currentModalView, KDRectZero, force);
    }
  }
}

void ModalViewController::ContentView::presentModalView(
    View* modalView, float verticalAlignment, float horizontalAlignment,
    KDMargins margins, bool growingOnly) {
  m_isDisplayingModal = true;
  m_currentModalView = modalView;
  m_horizontalAlignment = horizontalAlignment;
  m_verticalAlignment = verticalAlignment;
  m_margins = margins;
  m_modalGrowingOnly = growingOnly;
  layoutSubviews();
}

void ModalViewController::ContentView::dismissModalView() {
  m_isDisplayingModal = false;
  layoutSubviews();
  m_currentModalView = nullptr;
}

bool ModalViewController::ContentView::isDisplayingModal() const {
  return m_isDisplayingModal;
}

void ModalViewController::ContentView::reload() {
  markWholeFrameAsDirty();
  layoutSubviews();
}

ModalViewController::ModalViewController(Responder* parentResponder,
                                         ViewController* child)
    : ViewController(parentResponder),
      m_previousResponder(child),
      m_currentModalViewController(nullptr),
      m_regularViewController(child) {}

View* ModalViewController::view() { return &m_contentView; }

bool ModalViewController::isDisplayingModal() const {
  return m_contentView.isDisplayingModal();
}

void ModalViewController::displayModalViewController(ViewController* vc,
                                                     float verticalAlignment,
                                                     float horizontalAlignment,
                                                     KDMargins margins,
                                                     bool growingOnly) {
  m_currentModalViewController = vc;
  vc->setParentResponder(this);
  /* modalViewAltersFirstResponder might change first responder so retrieve
   * previous responder after calling this function. */
  App::app()->firstResponder()->modalViewAltersFirstResponder(
      FirstResponderAlteration::WillSpoil);
  m_previousResponder = App::app()->firstResponder();
  vc->initView();
  m_contentView.presentModalView(vc->view(), verticalAlignment,
                                 horizontalAlignment, margins, growingOnly);
  vc->viewWillAppear();
  App::app()->setFirstResponder(vc);
}

void ModalViewController::reloadModal() { m_contentView.layoutSubviews(); }

void ModalViewController::dismissModal() {
  if (!isDisplayingModal()) {
    return;
  }
  m_currentModalViewController->viewDidDisappear();
  /* Order matters: dismissing modal before calling setFirstResponder enable
   * the new first responder to rely on the modal state to decide its course of
   * action. */
  m_contentView.dismissModalView();
  App::app()->setFirstResponder(m_previousResponder);
  m_previousResponder->modalViewAltersFirstResponder(
      FirstResponderAlteration::DidRestore);
  m_currentModalViewController = nullptr;
}

void ModalViewController::handleResponderChainEvent(
    Responder::ResponderChainEvent event) {
  if (event.type == ResponderChainEventType::HasBecomeFirst) {
    App::app()->setFirstResponder(isDisplayingModal()
                                      ? m_currentModalViewController
                                      : m_regularViewController);
  } else {
    Escher::ViewController::handleResponderChainEvent(event);
  }
}

bool ModalViewController::handleEvent(Ion::Events::Event event) {
  if (!m_contentView.isDisplayingModal()) {
    return false;
  }
  if (event == Ion::Events::Back || event == Ion::Events::Home) {
    dismissModal();
    /* If Home is pressed, dismiss the modal view but still
     * propagate the event so that the app is properly closed. */
    return event != Ion::Events::Home;
  }
  return false;
}

void ModalViewController::initView() {
  m_contentView.setMainView(m_regularViewController->view());
  m_regularViewController->initView();
}

void ModalViewController::refetchMainView() {
  m_contentView.setMainView(m_regularViewController->view());
  m_contentView.reload();
}

void ModalViewController::viewWillAppear() {
  m_contentView.layoutSubviews();
  if (m_contentView.isDisplayingModal()) {
    m_currentModalViewController->viewWillAppear();
  }
  m_regularViewController->viewWillAppear();
}

void ModalViewController::viewDidDisappear() {
  if (m_contentView.isDisplayingModal()) {
    m_currentModalViewController->viewDidDisappear();
  }
  m_regularViewController->viewDidDisappear();
}

void ModalViewController::reloadView() { m_contentView.reload(); }

}  // namespace Escher
