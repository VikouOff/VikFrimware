#include "menu_controller.h"

#include <apps/i18n.h>

#include "app.h"
#include "controller.h"
#include "wallpaper.h"

using namespace Escher;

namespace Home {

MenuController::MenuController(Controller* controller)
    : UniformSelectableListController(controller), m_controller(controller) {
  // The other labels depend on the settings (setLabels)
  cell(static_cast<int>(Action::Move))
      ->label()
      ->setMessage(I18n::Message::HomeMenuMove);
  cell(static_cast<int>(Action::ResetOrder))
      ->label()
      ->setMessage(I18n::Message::HomeMenuResetOrder);
  cell(static_cast<int>(Action::Install))
      ->label()
      ->setMessage(I18n::Message::HomeMenuInstall);
}

void MenuController::setLabels() {
  bool wallpaper = Wallpaper::Exists() && !m_controller->wallpaperHidden();
  cell(static_cast<int>(Action::Wallpaper))
      ->label()
      ->setMessage(wallpaper ? I18n::Message::HomeMenuHideWallpaper
                             : I18n::Message::HomeMenuShowWallpaper);
  cell(static_cast<int>(Action::Blur))
      ->label()
      ->setMessage(m_controller->wallpaperBlurred()
                       ? I18n::Message::HomeMenuSharpWallpaper
                       : I18n::Message::HomeMenuBlurWallpaper);
  constexpr I18n::Message k_bar[] = {
      I18n::Message::HomeMenuBarTop, I18n::Message::HomeMenuBarBottom,
      I18n::Message::HomeMenuBarLeft, I18n::Message::HomeMenuBarRight};
  cell(static_cast<int>(Action::Bar))
      ->label()
      ->setMessage(k_bar[static_cast<int>(m_controller->barPosition())]);
}

void MenuController::viewWillAppear() {
  setLabels();
  selectRow(0);
  m_selectableListView.reloadData();
  UniformSelectableListController::viewWillAppear();
}

bool MenuController::handleEvent(Ion::Events::Event event) {
  if (event == Ion::Events::OK || event == Ion::Events::EXE) {
    Action action = static_cast<Action>(selectedRow());
    bool keepOpen =
        ((action == Action::Wallpaper || action == Action::Blur) &&
         Wallpaper::Exists()) ||
        action == Action::Bar;
    if (keepOpen) {
      m_controller->menuDidChoose(action);
      setLabels();
      m_selectableListView.reloadData(false);
    } else {
      App::app()->modalViewController()->dismissModal();
      m_controller->menuDidChoose(action);
    }
    return true;
  }
  if (event == Ion::Events::Back || event == Ion::Events::Home) {
    App::app()->modalViewController()->dismissModal();
    return true;
  }
  return false;
}

}  // namespace Home
