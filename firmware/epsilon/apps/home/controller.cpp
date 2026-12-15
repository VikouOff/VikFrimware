#include "controller.h"

#include <apps/apps_container.h>
#include <apps/exam_mode_manager.h>
#include <apps/home/apps_layout.h>
#include <apps/shared/dots.h>
#include <escher/metric.h>
#include <ion/keyboard/layout_events.h>
#include <ion/storage/file_system.h>
#include <ion/display.h>
#include <ion/timing.h>
#include <poincare/preferences.h>
#include <string.h>

#if !PLATFORM_DEVICE
#include <stdio.h>
#include <stdlib.h>
#endif

#include <algorithm>

#include "app.h"
#include "wallpaper.h"

extern "C" {
#include <assert.h>
}

using namespace Escher;
using namespace Poincare;

namespace Home {

Controller::ContentView::ContentView(
    Controller* controller, SelectableTableViewDataSource* selectionDataSource)
    : m_controller(controller),
      m_selectableTableView(controller, controller, selectionDataSource,
                            controller) {
  m_selectableTableView.setVerticalCellOverlap(0);
  /* The table is narrowed rather than given margins: a scroll view paints
   * its margins, which would hide the wallpaper. */
  m_selectableTableView.setMargins({});
  m_selectableTableView.setBackgroundColor(ThemeComponent::DefaultBackground);
  /* The position in the menu is given by the page indicator: a scroll bar
   * would be drawn over the rightmost column. */
  m_selectableTableView.hideScrollBars();
}

SelectableTableView* Controller::ContentView::selectableTableView() {
  return &m_selectableTableView;
}

void Controller::ContentView::drawRect(KDContext* ctx, KDRect rect) const {
  if (!Wallpaper::Draw(ctx, rect)) {
    ctx->fillRect(rect,
                  ColorPicker::Resolve(ThemeComponent::DefaultBackground));
  }
  if (m_controller->ownsBar() && !rect.intersectedWith(barFrame()).isEmpty()) {
    drawBar(ctx);
  }
  if (!rect.intersectedWith(pageIndicatorFrame()).isEmpty()) {
    drawPageIndicator(ctx);
  }
}

KDRect Controller::ContentView::barFrame() const {
  KDCoordinate t = k_barThickness;
  switch (m_controller->barPosition()) {
    case BarPosition::Top:
      return KDRect(0, 0, bounds().width(), t);
    case BarPosition::Bottom:
      return KDRect(0, bounds().height() - t, bounds().width(), t);
    case BarPosition::Left:
      return KDRect(0, 0, t, bounds().height());
    default:
      assert(m_controller->barPosition() == BarPosition::Right);
      return KDRect(bounds().width() - t, 0, t, bounds().height());
  }
}

KDRect Controller::ContentView::contentFrame() const {
  if (!m_controller->ownsBar()) {
    return bounds();
  }
  KDRect bar = barFrame();
  switch (m_controller->barPosition()) {
    case BarPosition::Top:
      return KDRect(0, bar.height(), bounds().width(),
                    bounds().height() - bar.height());
    case BarPosition::Bottom:
      return KDRect(0, 0, bounds().width(), bounds().height() - bar.height());
    case BarPosition::Left:
      return KDRect(bar.width(), 0, bounds().width() - bar.width(),
                    bounds().height());
    default:
      return KDRect(0, 0, bounds().width() - bar.width(), bounds().height());
  }
}

void Controller::ContentView::drawBar(KDContext* ctx) const {
  KDRect bar = barFrame();
  KDColor text = ColorPicker::Resolve(ThemeComponent::TextWhite);
  Wallpaper::DrawFrosted(ctx, bar,
                         ColorPicker::Resolve(ThemeComponent::TitleBar),
                         k_barOpacity);
  /* The title, centered; along a side, it is written going up on the left and
   * down on the right, as on the spine of a book. */
  bool vertical = bar.height() > bar.width();
  Wallpaper::Turn turn =
      !vertical ? Wallpaper::Turn::None
      : m_controller->barPosition() == BarPosition::Left ? Wallpaper::Turn::Up
                                                         : Wallpaper::Turn::Down;
  const char* title = I18n::translate(I18n::Message::AppsCapital);
  KDSize size = Wallpaper::TextSize(title, KDFont::Size::Small, turn);
  Wallpaper::DrawText(ctx, title,
                      KDPoint(bar.x() + (bar.width() - size.width()) / 2,
                              bar.y() + (bar.height() - size.height()) / 2),
                      KDFont::Size::Small, text, turn);
  /* The battery: an outline with a nub, filled as much as it is charged,
   * at the end of the bar (its right end, or its bottom along a side). */
  uint8_t charge = static_cast<uint8_t>(Ion::Battery::level());
  m_drawnCharge = charge | (Ion::Battery::isCharging() << 7);
  constexpr KDCoordinate length = 14, thickness = 8, nub = 2, margin = 6;
  KDCoordinate fill = (length - 4) * charge / (Ion::Battery::numberOfChargeStates - 1);
  KDColor fillColor = Ion::Battery::isCharging()
                          ? ColorPicker::Resolve(ThemeComponent::TokenMainColor)
                          : text;
  if (!vertical) {
    // Over the frosted bar, as the title
    strlcpy(m_controller->m_drawnStatus,
            AppsContainer::sharedAppsContainer()->statusText(),
            sizeof(m_controller->m_drawnStatus));
    Wallpaper::DrawText(ctx, m_controller->m_drawnStatus,
                        KDPoint(bar.x() + margin, bar.y() + 2),
                        KDFont::Size::Small, text, Wallpaper::Turn::None);
    KDRect body(bar.right() - margin - nub - length + 1,
                bar.y() + (bar.height() - thickness) / 2, length, thickness);
    ctx->strokeRect(body, text);
    ctx->fillRect(KDRect(body.right() + 1, body.y() + 2, nub, thickness - 4),
                  text);
    ctx->fillRect(KDRect(body.x() + 2, body.y() + 2, fill, thickness - 4),
                  fillColor);
  } else {
    KDRect body(bar.x() + (bar.width() - thickness) / 2,
                bar.bottom() - margin - length + 1, thickness, length);
    ctx->strokeRect(body, text);
    ctx->fillRect(KDRect(body.x() + 2, body.y() - nub, thickness - 4, nub),
                  text);
    ctx->fillRect(KDRect(body.x() + 2, body.bottom() - 1 - fill, thickness - 4,
                         fill),
                  fillColor);
  }
}

void Controller::drawStatus(KDContext* ctx, KDPoint at, KDColor ink,
                            KDColor background) const {
  strlcpy(m_drawnStatus, AppsContainer::sharedAppsContainer()->statusText(),
          sizeof(m_drawnStatus));
  ctx->drawString(m_drawnStatus, at,
                  {.glyphColor = ink,
                   .backgroundColor = background,
                   .font = KDFont::Size::Small});
}

void Controller::ContentView::refreshBattery() {
  uint8_t charge = static_cast<uint8_t>(Ion::Battery::level()) |
                   (Ion::Battery::isCharging() << 7);
  if (m_controller->ownsBar() && charge != m_drawnCharge) {
    markRectAsDirty(barFrame());
  }
}

void Controller::ContentView::drawPageIndicator(KDContext* ctx) const {
  int numberOfRows = this->numberOfRows();
  if (numberOfRows <= k_numberOfVisibleRows) {
    return;
  }
  /* The dots of the other rows use the color of the scroll bars that the
   * indicator replaces. */
  KDColor dotColor = ColorPicker::Resolve(ThemeComponent::ScrollBarIndicator);
  KDColor selectedColor = ColorPicker::Resolve(ThemeComponent::TokenMainColor);
  const uint8_t* dotMask = Shared::Dots::Mask(k_pageIndicatorDotSize, false);
  constexpr KDCoordinate diameter =
      Shared::Dots::Diameter(k_pageIndicatorDotSize, false);
  static_assert(diameter == k_pageIndicatorDiameter);
  KDCoordinate step = diameter + k_pageIndicatorMargin;
  KDCoordinate length =
      k_pageIndicatorSelectedLength + (numberOfRows - 1) * step;
  KDRect frame = pageIndicatorFrame();
  KDCoordinate x = frame.x() + (frame.width() - length) / 2;
  KDCoordinate y = frame.y() + (frame.height() - diameter) / 2;
  KDColor workingBuffer[k_pageIndicatorDiameter * k_pageIndicatorDiameter];
  for (int i = 0; i < numberOfRows; i++) {
    bool isSelected = i == selectedRow();
    KDCoordinate dotLength =
        isSelected ? k_pageIndicatorSelectedLength : diameter;
    KDColor color = isSelected ? selectedColor : dotColor;
    // The dots are blended over what is under them: maybe a wallpaper
    ctx->blendRectWithMask(KDRect(x, y, diameter, diameter), color, dotMask,
                           workingBuffer);
    if (isSelected) {
      // The selected dot is stretched into a rounded line
      ctx->fillRect(KDRect(x + diameter / 2, y, dotLength - diameter, diameter),
                    color);
      ctx->blendRectWithMask(
          KDRect(x + dotLength - diameter, y, diameter, diameter), color,
          dotMask, workingBuffer);
    }
    x += dotLength + k_pageIndicatorMargin;
  }
}

KDRect Controller::ContentView::pageIndicatorFrame() const {
  KDRect table = relativeChildFrame(&m_selectableTableView);
  KDRect content = contentFrame();
  return KDRect(content.x(), table.bottom() + 1, content.width(),
                k_pageIndicatorHeight);
}

int Controller::ContentView::numberOfRows() const {
  return m_controller->numberOfRows();
}

int Controller::ContentView::selectedRow() const {
  return m_selectableTableView.selectedRow();
}

void Controller::ContentView::reloadBottomRow(
    SimpleTableViewDataSource* dataSource, int lastIconColumn) {
  /* We mark the missing icons on the last row as dirty. */
  for (int i = lastIconColumn + 1; i < dataSource->numberOfColumns(); i++) {
    KDPoint table = relativeChildOrigin(&m_selectableTableView);
    markRectAsDirty(KDRect(table.x() + dataSource->columnWidth(0) * i,
                           table.y() + dataSource->rowHeight(0),
                           dataSource->columnWidth(0),
                           dataSource->rowHeight(0)));
  }
}

void Controller::ContentView::reloadPageIndicator() {
  markRectAsDirty(pageIndicatorFrame());
}

View* Controller::ContentView::subviewAtIndex(int index) {
  assert(index == 0);
  return &m_selectableTableView;
}

void Controller::ContentView::layoutSubviews(bool force) {
  /* The table view frame is shrunk to exactly k_numberOfVisibleRows rows, so
   * that scrolling always displays whole cells, and the remaining space
   * displays the page indicator. ContentView::drawRect takes care of drawing
   * the background there. */
  KDRect content = contentFrame();
  KDCoordinate width = k_numberOfColumns * k_cellWidth;
  KDCoordinate height = k_numberOfVisibleRows * k_cellHeight;
  /* Under the window's bar, the content is 222 pixels high: k_topMargin above
   * the rows, the page indicator below. With more room, the room left is
   * shared above and below. */
  KDCoordinate top = std::max<KDCoordinate>(
      k_topMargin,
      (content.height() - height - k_pageIndicatorHeight + k_topMargin) / 2);
  setChildFrame(&m_selectableTableView,
                KDRect(content.x() + (content.width() - width) / 2,
                       content.y() + top, width, height),
                force);
}

Controller::Controller(Responder* parentResponder,
                       SelectableTableViewDataSource* selectionDataSource)
    : ViewController(parentResponder),
      m_view(this, selectionDataSource),
      m_glassView(this),
      m_menu(this),
      m_menuStack(nullptr, &m_menu, StackViewController::Style::PurpleWhite),
      m_moving(false),
      m_reloadAfterMove(false),
      m_animateCard(false),
      m_animateScroll(false),
      m_scrollStart(KDPointZero) {
  static_assert(k_cellWidth == Wallpaper::State::k_cellWidth &&
                k_cellHeight == Wallpaper::State::k_cellHeight);
}

void Controller::viewWillAppear() {
  loadLayout();
  Wallpaper::Refresh();
  updateBar();
  ViewController::viewWillAppear();
}

bool Controller::ownsBar() const {
  return !ExamModeManager::ExamMode().isActive() &&
         (Glass::On() || Wallpaper::Shown() ||
          barPosition() != BarPosition::Top);
}

void Controller::updateBar() {
  Wallpaper::SetHidden(m_layout.hideWallpaper);
  Wallpaper::SetBlurred(m_layout.blurWallpaper);
  AppsContainer::sharedAppsContainer()->hideTitleBar(ownsBar());
  m_view.relayout();
  m_glassView.reload();
}

bool Controller::handleEvent(Ion::Events::Event event) {
  if (Glass::On() && handleGlassEvent(event)) {
    return true;
  }
  if (m_moving) {
    if (event == Ion::Events::OK || event == Ion::Events::EXE) {
      saveLayout();
      setMoving(false);
      return true;
    }
    if (event == Ion::Events::Home || event == Ion::Events::Back) {
      m_layout = m_layoutBeforeMove;
      setMoving(false);
      m_reloadAfterMove = true;
      m_glassView.reload();
      return true;
    }
  }
  if (event == Ion::Events::OK) {
    // Held for k_holdDuration, OK opens the menu instead of the app
    if (waitForLongPress()) {
      openMenu();
    } else {
      switchToSelectedApp();
    }
    return true;
  }
  if (event == Ion::Events::EXE) {
    switchToSelectedApp();
    return true;
  }
  if (event == Ion::Events::Toolbox) {
    openMenu();
    return true;
  }
  if (event == Ion::Events::Home || event == Ion::Events::Back) {
    m_view.selectableTableView()->selectCellAtLocation(0, 0);
    return true;
  }
  if (event == Ion::Events::Right &&
      selectionDataSource()->selectedRow() < numberOfRows() - 1) {
    m_view.selectableTableView()->selectCellAtLocation(
        0, selectionDataSource()->selectedRow() + 1);
    return true;
  }
  if (event == Ion::Events::Left && selectionDataSource()->selectedRow() > 0) {
    m_view.selectableTableView()->selectCellAtLocation(
        k_numberOfColumns - 1, selectionDataSource()->selectedRow() - 1);
    return true;
  }
  // Handle keys from 0 to 9
  const char* eventTextPtr = event.text();
  if (eventTextPtr != nullptr && eventTextPtr[0] != 0 && eventTextPtr[1] == 0 &&
      eventTextPtr[0] >= '0' && eventTextPtr[0] <= '9') {
    int iconIndex;
    if (eventTextPtr[0] == '0') {
      // Settings app is the last visible builtin app, wherever it was moved
      iconIndex = positionOfAppIndex(
          AppsContainer::sharedAppsContainer()->numberOfBuiltinApps() - 1);
    } else {
      iconIndex = eventTextPtr[0] - '1';
    }
    if (iconIndex < 0 || iconIndex >= numberOfIcons()) {
      return false;
    }
    int col = columnOfIconAtIndex(iconIndex);
    int row = rowOfIconAtIndex(iconIndex);
    if (col == m_view.selectableTableView()->selectedColumn() &&
        row == m_view.selectableTableView()->selectedRow()) {
      // We were already on the selected app
      switchToSelectedApp();
      return true;
    }
    m_view.selectableTableView()->selectCellAtLocation(col, row);
    return true;
  }
  // Handle Down when less than 3 icons at last row
  if (event == Ion::Events::Down &&
      selectionDataSource()->selectedRow() == numberOfRows() - 2) {
    // Otherwise would have been handled by SelectableTableView
    assert(selectionDataSource()->selectedColumn() > columnOfLastIcon());
    m_view.selectableTableView()->selectCellAtLocation(columnOfLastIcon(),
                                                       numberOfRows() - 1);
    return true;
  }
  return false;
}

void Controller::handleResponderChainEvent(ResponderChainEvent event) {
  if (event.type == ResponderChainEventType::HasBecomeFirst) {
    if (selectionDataSource()->selectedRow() == -1) {
      selectionDataSource()->selectCellAtLocation(0, 0);
    }
    if (Glass::On()) {
      // Cooki glass: the controller takes the arrows itself
      return;
    }
    App::app()->setFirstResponder(m_view.selectableTableView());
  } else {
    ViewController::handleResponderChainEvent(event);
  }
}

HighlightCell* Controller::reusableCell(int index) {
  assert(0 <= index && index < reusableCellCount());
  return &m_reusableCells[index];
}

void Controller::fillCellForLocation(HighlightCell* cell, int column, int row) {
  AppCell* appCell = static_cast<AppCell*>(cell);
  AppsContainer* container = AppsContainer::sharedAppsContainer();
  int appIdx = indexOfAppAtColumnAndRow(column, row);
  if (appIdx >= container->numberOfApps()) {
    appCell->setVisible(false);
  } else {
    appCell->setVisible(true);
    if (appIdx < container->numberOfBuiltinApps()) {
      const ::App::Descriptor* descriptor =
          container->appSnapshotAtIndex(PermutedAppSnapshotIndex(appIdx))
              ->descriptor();
      appCell->setBuiltinAppDescriptor(descriptor);
    } else {
      Ion::ExternalApps::App a = container->externalAppAtIndex(
          appIdx - container->numberOfBuiltinApps());
      appCell->setExternalApp(a);
    }
  }
}

int Controller::numberOfIcons() const {
  AppsContainer* container = AppsContainer::sharedAppsContainer();
  assert(container->numberOfApps() > 0);
  return container->numberOfApps() - 1;
}

void Controller::tableViewDidChangeSelectionAndDidScroll(
    SelectableTableView* t, int previousSelectedCol, int previousSelectedRow,
    KDPoint previousOffset, bool withinTemporarySelection) {
  assert(t == m_view.selectableTableView());
  m_view.reloadPageIndicator();
  if (!withinTemporarySelection && previousSelectedRow >= 0) {
    if (m_moving) {
      // The application being moved follows the selection
      moveApp(indexOfIconAtColumnAndRow(previousSelectedCol,
                                        previousSelectedRow),
              indexOfIconAtColumnAndRow(t->selectedColumn(),
                                        t->selectedRow()));
      m_reloadAfterMove = true;
    } else if (!Ion::Events::isRepeating()) {
      /* Holding an arrow moves faster than the animations would: they are
       * played for single presses only. */
      m_animateCard = true;
      m_animateScroll = previousOffset != t->contentOffset();
      m_scrollStart = previousOffset;
    }
  }
  /* If the number of icons is != 3*n, when we display the lowest row, no icons
   * are redrawn on the last cells, so the cells are not cleaned. We need to
   * redraw a white rect on these cells to hide the leftover icons. Ideally, we
   * would have redrawn all the background in white and then redraw visible
   * cells. However, the redrawing takes time and is visible at scrolling. Here,
   * we avoid the background complete redrawing but the code is a bit clumsy. */
  if (!withinTemporarySelection && t->selectedRow() == numberOfRows() - 1) {
    m_view.reloadBottomRow(this, columnOfLastIcon());
  }
}

SelectableTableViewDataSource* Controller::selectionDataSource() const {
  return App::app()->snapshot();
}

void Controller::switchToSelectedApp() {
  AppsContainer* container = AppsContainer::sharedAppsContainer();
  int appIdx = indexOfAppAtColumnAndRow(selectionDataSource()->selectedColumn(),
                                        selectionDataSource()->selectedRow());
  if (appIdx < container->numberOfBuiltinApps()) {
    ::App::Snapshot* selectedSnapshot =
        container->appSnapshotAtIndex(PermutedAppSnapshotIndex(appIdx));
    if (appIsForbidden(selectedSnapshot->descriptor()->name())) {
      App::app()->displayWarning(forbiddenAppMessage());
    } else {
      container->switchToBuiltinApp(selectedSnapshot);
    }
  } else {
    assert(ExamModeManager::ExamMode().ruleset() == ExamMode::Ruleset::Off);
    m_view.reload();
    Ion::ExternalApps::App a = container->externalAppAtIndex(
        appIdx - container->numberOfBuiltinApps());
    container->switchToExternalApp(a);
  }
}

bool Controller::appIsForbidden(I18n::Message appName) const {
  ExamMode examMode = ExamModeManager::ExamMode();
  return (appName == I18n::Message::CodeApp && examMode.forbidCodeApp()) ||
         (appName == I18n::Message::ElementsApp &&
          examMode.forbidElementsApp()) ||
         (appName == I18n::Message::SolverApp && examMode.forbidSolverApp());
}

I18n::Message Controller::forbiddenAppMessage() const {
  ExamMode mode = ExamModeManager::ExamMode();
  if (mode.ruleset() == ExamMode::Ruleset::PressToTest) {
    return I18n::Message::ForbiddenAppInPressToTestMode;
  }
  assert(mode.isActive());
  return I18n::Message::ForbiddenAppInExamMode;
}

/* Cooki glass: Home in a glass layout (glass_view.cpp draws it) */

int Controller::selectedPosition() const {
  return std::max(0, selectionDataSource()->selectedRow() * k_numberOfColumns +
                         selectionDataSource()->selectedColumn());
}

void Controller::selectPosition(int position) {
  int previous = selectedPosition();
  if (Glass::CurrentLayout() == Glass::Layout::Vitrine && !m_moving) {
    m_glassView.prepareGlide();
  }
  selectionDataSource()->selectCellAtLocation(columnOfIconAtIndex(position),
                                              rowOfIconAtIndex(position));
  m_glassView.selectionDidChange(previous, position);
}

bool Controller::handleGlassEvent(Ion::Events::Event event) {
  using namespace Ion::Events;
  bool vitrine = Glass::CurrentLayout() == Glass::Layout::Vitrine;
  int step = 0;
  if (event == Left || event == Right) {
    step = vitrine ? 1 : 6;  // Atlas: a page of rows
    step = event == Left ? -step : step;
  } else if (event == Up || event == Down) {
    step = vitrine ? 9 : 1;  // Vitrine: the next dockful of apps
    step = event == Up ? -step : step;
  }
  int position = selectedPosition();
  if (step != 0) {
    int target = std::clamp(position + step, 0, numberOfIcons() - 1);
    if (target != position) {
      if (m_moving) {
        moveApp(position, target);
        m_glassView.reload();
      }
      selectPosition(target);
    }
    return true;
  }
  if (m_moving) {
    return false;
  }
  if (event == Ion::Events::Home || event == Back) {
    selectPosition(0);
    return true;
  }
  const char* text = event.text();
  if (text != nullptr && text[0] >= '0' && text[0] <= '9' && text[1] == 0) {
    int target = text[0] == '0'
                     ? positionOfAppIndex(AppsContainer::sharedAppsContainer()
                                              ->numberOfBuiltinApps() -
                                          1)
                     : text[0] - '1';
    if (target < 0 || target >= numberOfIcons()) {
      return false;
    }
    if (target == position) {
      switchToSelectedApp();
    } else {
      selectPosition(target);
    }
    return true;
  }
  return false;
}

const char* Controller::nameAtPosition(int position) const {
  AppsContainer* container = AppsContainer::sharedAppsContainer();
  int appIdx = appIndexAtPosition(position);
  if (appIdx < container->numberOfBuiltinApps()) {
    return I18n::translate(
        container->appSnapshotAtIndex(PermutedAppSnapshotIndex(appIdx))
            ->descriptor()
            ->name());
  }
  return container
      ->externalAppAtIndex(appIdx - container->numberOfBuiltinApps())
      .name();
}

void Controller::setIconAtPosition(int position,
                                   TransparentThemedImageView* view,
                                   Image* image) const {
  AppsContainer* container = AppsContainer::sharedAppsContainer();
  int appIdx = appIndexAtPosition(position);
  if (appIdx < container->numberOfBuiltinApps()) {
    view->setThemedImage(
        container->appSnapshotAtIndex(PermutedAppSnapshotIndex(appIdx))
            ->descriptor()
            ->icon());
    return;
  }
  // As AppCell::setExternalApp: the icon of an app is not trusted
  Ion::ExternalApps::App app =
      container->externalAppAtIndex(appIdx - container->numberOfBuiltinApps());
  const uint8_t* data = app.iconData();
  uint32_t size = app.iconSize();
  if (size > UINT16_MAX) {
    data = nullptr;
    size = 0;
  }
  *image = Image(55, 56, data, size, true);
  view->setSingleImage(image);
}

void Controller::playIdleAnimation() {
#if !PLATFORM_DEVICE
  // Screenshots are taken of still frames
  if (getenv("VIK_STILL") || getenv("VIK_POSE")) {
    return;
  }
#endif
  /* The run loop waits up to 300 ms for an event: too slow for a motion, so
   * the frames are drawn here, until a key goes down (it then reaches the run
   * loop as usual) or the time is up. While a key is held, nothing is played,
   * so that it repeats. The timers of the container do not tick meanwhile:
   * dimming and sleep come later by as much, 12 s at most. */
  if (!Glass::On() || Glass::CurrentLayout() != Glass::Layout::Vitrine ||
      App::app()->modalViewController()->isDisplayingModal() ||
      Ion::Keyboard::scan() != Ion::Keyboard::State(0)) {
    return;
  }
  // A frame at each refresh of the screen, as the glide
  uint64_t lastFrame = Ion::Timing::millis();
  for (;;) {
    uint32_t elapsed = Ion::Timing::millis() - m_lastKey;
    if (elapsed >= k_idleDuration ||
        Ion::Keyboard::scan() != Ion::Keyboard::State(0)) {
      break;
    }
    // It sets off softly and comes to rest at the end
    int amplitude = std::min<uint32_t>(
        {256, elapsed * 256 / 600,
         (k_idleDuration - elapsed) * 256 / k_idleSettle});
    m_glassView.setPose(elapsed, amplitude);
    showFrame(&lastFrame);
  }
  if (Ion::Keyboard::scan() == Ion::Keyboard::State(0)) {
    m_glassView.setPose(0, 0);
    AppsContainer::sharedAppsContainer()->redrawWindow();
  }
}

/* Cooki: the order of the icons, the menu, the moves and the animations */

int Controller::positionOfAppIndex(int appIndex) const {
  for (int position = 0; position < numberOfIcons(); position++) {
    if (appIndexAtPosition(position) == appIndex) {
      return position;
    }
  }
  return -1;
}

static Ion::Storage::Record layoutRecord(const char* name) {
  return Ion::Storage::FileSystem::sharedFileSystem
      ->recordBaseNamedWithExtension(name, Ion::Storage::systemExtension);
}

void Controller::loadLayout() {
  Layout stored;
  Ion::Storage::Record record = layoutRecord(Layout::k_recordName);
  if (!record.isNull()) {
    Ion::Storage::Record::Data data = record.value();
    if (data.size == sizeof(Layout) &&
        *static_cast<const uint8_t*>(data.buffer) == Layout::k_version) {
      memcpy(&stored, data.buffer, sizeof(Layout));
    }
  }
  /* The stored order may name apps that are gone: they are dropped. The apps
   * it does not name (new ones) follow, in the default order. */
  int numberOfApps = std::min(numberOfIcons(), k_maxOrderedApps);
  bool placed[k_maxOrderedApps + 1] = {};
  m_layout = Layout();
  m_layout.hideWallpaper = stored.hideWallpaper;
  m_layout.blurWallpaper = stored.blurWallpaper;
  m_layout.barPosition =
      stored.barPosition < k_numberOfBarPositions ? stored.barPosition : 0;
  for (int i = 0; i < std::min<int>(stored.count, k_maxOrderedApps); i++) {
    int app = stored.apps[i];
    if (app >= 1 && app <= numberOfApps && !placed[app]) {
      placed[app] = true;
      m_layout.apps[m_layout.count++] = app;
    }
  }
  for (int app = 1; app <= numberOfApps; app++) {
    if (!placed[app]) {
      m_layout.apps[m_layout.count++] = app;
    }
  }
}

void Controller::saveLayout() {
  // If the storage is full, the order holds until the calculator restarts
  Ion::Storage::Record record = layoutRecord(Layout::k_recordName);
  if (record.isNull()) {
    Ion::Storage::FileSystem::sharedFileSystem->createRecordWithExtension(
        Layout::k_recordName, Ion::Storage::systemExtension, &m_layout,
        sizeof(Layout));
  } else {
    record.setValue({.buffer = &m_layout, .size = sizeof(Layout)});
  }
}

void Controller::moveApp(int from, int to) {
  if (from == to || from < 0 || to < 0 || from >= m_layout.count ||
      to >= m_layout.count) {
    return;
  }
  uint8_t app = m_layout.apps[from];
  if (from < to) {
    memmove(&m_layout.apps[from], &m_layout.apps[from + 1], to - from);
  } else {
    memmove(&m_layout.apps[to + 1], &m_layout.apps[to], from - to);
  }
  m_layout.apps[to] = app;
}

void Controller::setMoving(bool moving) {
  m_moving = moving;
  m_glassView.reload();
  for (AppCell& cell : m_reusableCells) {
    cell.setMoving(moving);
  }
}

void Controller::openMenu() {
  App::app()->displayModalViewController(&m_menuStack, 0.f, 0.f,
                                         Metric::PopUpMarginsNoBottom);
}

void Controller::menuDidChoose(MenuController::Action action) {
  using Action = MenuController::Action;
  switch (action) {
    case MenuController::Action::Move:
      m_layoutBeforeMove = m_layout;
      setMoving(true);
      return;
    case MenuController::Action::ResetOrder:
      for (int i = 0; i < m_layout.count; i++) {
        m_layout.apps[i] = i + 1;
      }
      saveLayout();
      m_reloadAfterMove = true;
      m_glassView.reload();
      return;
    case Action::Wallpaper:
    case Action::Blur:
      if (!Wallpaper::Exists()) {
        App::app()->displayWarning(I18n::Message::HomeInstallHelp);
        return;
      }
      if (action == Action::Wallpaper) {
        m_layout.hideWallpaper = !m_layout.hideWallpaper;
      } else {
        m_layout.blurWallpaper = !m_layout.blurWallpaper;
      }
      saveLayout();
      updateBar();
      return;
    case Action::Bar:
      m_layout.barPosition = (m_layout.barPosition + 1) % k_numberOfBarPositions;
      saveLayout();
      updateBar();
      return;
    default:
      assert(action == MenuController::Action::Install);
      App::app()->displayWarning(I18n::Message::HomeInstallHelp);
  }
}

AppCell* Controller::selectedAppCell() {
  return static_cast<AppCell*>(m_view.selectableTableView()->selectedCell());
}

void Controller::showFrame(uint64_t* lastFrame) {
  /* The redraw waits for the screen's refresh: frames follow its pace. A
   * timer on top of that made them miss a refresh now and then, and stutter.
   * Only where the refresh was not waited for (the simulator) is the period
   * kept by sleeping. */
  /* As NumDash: only a frame that fits in a refresh waits for it. A slower
   * one would wait for the next refresh each time, and last two of them. */
  if (m_drawTime < 4 * k_vsyncLimit) {
    Ion::Display::waitForVBlank();
  }
  uint64_t drawStart = Ion::Timing::millis();
  AppsContainer::sharedAppsContainer()->redrawWindow(false, false);
  uint64_t now = Ion::Timing::millis();
  m_drawTime = (m_drawTime * 3 + 4 * (now - drawStart)) / 4;
  if (now - *lastFrame < k_framePeriod / 2) {
    Ion::Timing::msleep(k_framePeriod - (now - *lastFrame));
    now = Ion::Timing::millis();
  }
  *lastFrame = now;
}

bool Controller::waitForLongPress() {
  uint64_t start = Ion::Timing::millis();
  uint64_t nextFrame = start;
  bool held = false;
  while (Ion::Keyboard::scan().keyDown(Ion::Keyboard::Key::OK)) {
    uint32_t elapsed = Ion::Timing::millis() - start;
    if (elapsed >= k_holdDuration) {
      held = true;
      break;
    }
    // A bar fills up at the bottom of the card, once OK is clearly held
    AppCell* cell = selectedAppCell();
    if (cell && elapsed >= k_holdBarDelay) {
      cell->setHoldProgress(std::max<uint32_t>(
          1, (elapsed - k_holdBarDelay) * 255 /
                 (k_holdDuration - k_holdBarDelay)));
    }
    showFrame(&nextFrame);
  }
  if (AppCell* cell = selectedAppCell()) {
    cell->setHoldProgress(0);
  }
  return held;
}

// 255 * (1 - (1 - x)^2): starts fast and lands softly
static uint32_t easeOut(uint32_t x) {
  uint32_t y = 255 - x;
  return 255 - y * y / 255;
}

// 255 * (3 x^2 - 2 x^3): starts and lands softly
static uint32_t smoothStep(uint32_t x) {
  return x * x * (765 - 2 * x) / 65025;
}

void Controller::playGlide() {
  /* As the other animations: each step drawn when it is due, so that it lasts
   * its duration however slow a frame. A held key glides faster, so that it
   * still repeats briskly. */
  uint32_t duration = Ion::Events::isRepeating() ? k_glideRepeatDuration
                                                 : k_glideDuration;
#if !PLATFORM_DEVICE
  // Screenshots: one step of the glide, VIK_GLIDE=<0 to 255>, left on screen
  if (const char* step = getenv("VIK_GLIDE")) {
    m_glassView.setGlide(atoi(step) / 255.f);
    AppsContainer::sharedAppsContainer()->redrawWindow();
    m_glassView.endGlide();
    return;
  }
#endif
  uint64_t start = Ion::Timing::millis();
  uint64_t nextFrame = start;
  for (;;) {
    uint32_t elapsed =
        std::min<uint32_t>(Ion::Timing::millis() - start, duration);
    m_glassView.setGlide(easeOut(elapsed * 255 / duration) / 255.f);
    if (elapsed == duration) {
      AppsContainer::sharedAppsContainer()->redrawWindow();
      break;
    }
    showFrame(&nextFrame);
  }
  m_glassView.endGlide();
}

void Controller::playPendingAnimation() {
  if (m_glassView.glidePending()) {
    playGlide();
  }
  SelectableTableView* table = m_view.selectableTableView();
  m_view.refreshBattery();
  if (ownsBar() && strcmp(m_drawnStatus,
                          AppsContainer::sharedAppsContainer()->statusText())) {
    if (Glass::On()) {
      m_glassView.markBar();
    } else {
      m_view.markBar();
    }
  }
  if (m_reloadAfterMove) {
    m_reloadAfterMove = false;
    table->reloadData(false);
  }
  bool card = m_animateCard;
  bool scroll = m_animateScroll;
  m_animateCard = false;
  m_animateScroll = false;
  if ((!card && !scroll) ||
      App::app()->modalViewController()->isDisplayingModal()) {
    return;
  }
  /* Each frame is drawn when it is due: a slow frame makes the next ones
   * skip ahead, so an animation always lasts its duration. */
  KDPoint target = table->contentOffset();
  uint32_t duration = scroll ? k_scrollDuration : k_cardDuration;
  uint64_t start = Ion::Timing::millis();
  uint64_t nextFrame = start;
  for (;;) {
    uint32_t elapsed =
        std::min<uint32_t>(Ion::Timing::millis() - start, duration);
    uint32_t x = elapsed * 255 / duration;
    if (scroll) {
      int e = smoothStep(x);
      table->setContentOffset(KDPoint(
          m_scrollStart.x() + (target.x() - m_scrollStart.x()) * e / 255,
          m_scrollStart.y() + (target.y() - m_scrollStart.y()) * e / 255));
    }
    if (AppCell* cell = selectedAppCell()) {
      cell->setCardProgress(card ? easeOut(x) : 255);
    }
    if (elapsed == duration) {
      break;
    }
    showFrame(&nextFrame);
  }
  // The run loop draws the last frame
  for (AppCell& cell : m_reusableCells) {
    cell.setCardProgress(255);
  }
}

}  // namespace Home
