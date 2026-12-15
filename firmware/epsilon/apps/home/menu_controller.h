#pragma once

#include <apps/i18n.h>
#include <escher/menu_cell.h>
#include <escher/message_text_view.h>
#include <escher/selectable_list_view_controller.h>

namespace Home {

class Controller;

/* Cooki: the menu that holding OK on the Home screen opens. The rows that
 * switch a setting keep it open and say what they would do next. */
class MenuController : public Escher::UniformSelectableListController<
                           Escher::MenuCell<Escher::MessageTextView>, 6> {
 public:
  enum class Action { Move = 0, ResetOrder, Wallpaper, Blur, Bar, Install };
  MenuController(Controller* controller);
  const char* title() const override {
    return I18n::translate(I18n::Message::Apps);
  }
  void viewWillAppear() override;
  bool handleEvent(Ion::Events::Event event) override;

 private:
  void setLabels();
  Controller* m_controller;
};

}  // namespace Home
