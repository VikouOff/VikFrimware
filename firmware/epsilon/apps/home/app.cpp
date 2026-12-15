#include "app.h"

#include <apps/apps_container.h>
#include <apps/i18n.h>

extern "C" {
#include <assert.h>
}

namespace Home {

I18n::Message App::Descriptor::name() const { return I18n::Message::Apps; }

I18n::Message App::Descriptor::upperName() const {
  return I18n::Message::AppsCapital;
}

App* App::Snapshot::unpack(Escher::Container* container) {
  return new (container->currentAppBuffer()) App(this);
}

constexpr static App::Descriptor sDescriptor;

const App::Descriptor* App::Snapshot::descriptor() const {
  return &sDescriptor;
}

bool App::processEvent(Ion::Events::Event event) {
  bool handled = Escher::App::processEvent(event);
  /* The event may have opened another app: it was built in the memory of this
   * one, which is gone. Its address is the same, so only the snapshot of the
   * active app tells. */
  if (Escher::App::app()->snapshot() ==
      AppsContainer::sharedAppsContainer()->homeAppSnapshot()) {
    m_controller.playPendingAnimation();
    /* Cooki glass: the floating icon, after a key of Home's and once it is
     * released. Not after the others (OnOff, USB...): the container handles
     * them next, and at wake-up the screen is redrawn only then. */
    if (handled && event != Ion::Events::TimerFire) {
      m_controller.noteKey();
      m_controller.playIdleAnimation();
    }
  }
  return handled;
}

App::App(Snapshot* snapshot)
    : Escher::App(snapshot, &m_controller),
      m_controller(&m_modalViewController, snapshot) {}

}  // namespace Home
