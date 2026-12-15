#pragma once

#include <escher/app.h>

#include "controller.h"

namespace Manager {

/* The app manager: how the flash of the whole calculator (both slots) is
 * used, app by app, and a way to uninstall each. */
class App : public Escher::App {
 public:
  class Descriptor : public Escher::App::Descriptor {
   public:
    I18n::Message name() const override;
    I18n::Message upperName() const override;
    Escher::ThemedImage icon() const override;
  };
  class Snapshot : public Escher::App::Snapshot {
   public:
    App* unpack(Escher::Container* container) override;
    const Descriptor* descriptor() const override;
  };

 private:
  App(Snapshot* snapshot);
  Controller m_controller;
};

}  // namespace Manager
