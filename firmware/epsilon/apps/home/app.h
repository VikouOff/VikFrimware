#pragma once

#include <escher/app.h>
#include <escher/container.h>
#include <escher/selectable_table_view_data_source.h>

#include "controller.h"
#include "wallpaper.h"

namespace Home {

class App : public Escher::App {
 public:
  class Descriptor : public Escher::App::Descriptor {
   public:
    I18n::Message name() const override;
    I18n::Message upperName() const override;
  };
  class Snapshot : public Escher::App::Snapshot,
                   public Escher::SelectableTableViewDataSource {
   public:
    App* unpack(Escher::Container* container) override;
    const Descriptor* descriptor() const override;
  };
  static App* app() { return static_cast<App*>(Escher::App::app()); }
  Wallpaper::State& wallpaperState() { return m_wallpaperState; }
  // Cooki: the Home screen animates what an event changed once it is handled
  bool processEvent(Ion::Events::Event event) override;
  Snapshot* snapshot() {
    return static_cast<Snapshot*>(Escher::App::snapshot());
  }
  const Snapshot* snapshot() const {
    return static_cast<const Snapshot*>(Escher::App::snapshot());
  }

 private:
  App(Snapshot* snapshot);
  /* Cooki glass: a tick every 300 ms, so that the icon floats again once the
   * key that stopped it is released */
  class IdleTimer : public Escher::Timer {
   public:
    IdleTimer() : Escher::Timer(1) {}

   private:
    bool fire() override { return true; }
  };
  int numberOfTimers() override { return 1; }
  Escher::Timer* timerAtIndex(int i) override { return &m_idleTimer; }
  Controller m_controller;
  IdleTimer m_idleTimer;
  Wallpaper::State m_wallpaperState;
};

}  // namespace Home
