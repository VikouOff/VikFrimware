#include "app.h"

#include <apps/apps_container.h>
#include <apps/i18n.h>
#include <apps/icons/manager_icon.h>

namespace Manager {

I18n::Message App::Descriptor::name() const {
  return I18n::Message::ManagerApp;
}

I18n::Message App::Descriptor::upperName() const {
  return I18n::Message::ManagerAppCapital;
}

Escher::ThemedImage App::Descriptor::icon() const {
  return *ImageStore::ManagerIcon;
}

App* App::Snapshot::unpack(Escher::Container* container) {
  return new (container->currentAppBuffer()) App(this);
}

constexpr static App::Descriptor sDescriptor;

const App::Descriptor* App::Snapshot::descriptor() const {
  return &sDescriptor;
}

App::App(Snapshot* snapshot) : Escher::App(snapshot, &m_controller) {}

}  // namespace Manager
