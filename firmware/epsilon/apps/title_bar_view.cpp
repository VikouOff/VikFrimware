#include "title_bar_view.h"

#include <escher/glass.h>

#include <escher/theme/color_picker.h>
#include <exam_icon.h>
#include <omg/unreachable.h>
#include <poincare/print.h>

#include <string.h>

#include <array>

#include "clock.h"
#include "exam_mode_manager.h"
#include "global_preferences.h"

extern "C" {
#include <assert.h>
}

using namespace Poincare;
using namespace Escher;

TitleBarView::TitleBarView()
    : View(),
      m_titleView(I18n::Message::Default, k_glyphsFormat),
      m_preferenceView(k_glyphsFormat),
      m_examModeIconView(*ImageStore::ExamIcon),
      m_examModeTextView(I18n::Message::Default, k_glyphsFormat) {
  m_preferenceView.setAlignment(KDGlyph::k_alignRight, KDGlyph::k_alignCenter);
  // The title remains the only bright text of the title bar
  m_preferenceView.setTextColor(ThemeComponent::TextChromeSecondary);
}

bool TitleBarView::IsGlass() {
  return Glass::On() && !ExamModeManager::ExamMode().isActive();
}

bool TitleBarView::IsFloating() {
  return IsGlass() && Glass::CurrentLayout() == Glass::Layout::Vitrine;
}

ThemeComponent TitleBarView::BackgroundComponent() {
  return IsFloating() ? ThemeComponent::WallScreen : k_backgroundColor;
}

ThemeComponent TitleBarView::ForegroundComponent() {
  return IsFloating() ? ThemeComponent::TextDefault : ThemeComponent::TextWhite;
}

KDRect TitleBarView::pillFrame() const {
  KDCoordinate width = m_titleView.minimalSizeForOptimalDisplay().width() +
                       2 * k_pillPadding;
  return KDRect((bounds().width() - width) / 2, 1, width,
                bounds().height() - 4);
}

void TitleBarView::drawRect(KDContext* ctx, KDRect rect) const {
  if (IsFloating()) {
    ctx->fillRect(bounds(), ColorPicker::Resolve(ThemeComponent::WallScreen));
    Glass::DrawPane(ctx, pillFrame(), KDGlass::Surface::Raised,
                    ColorPicker::Resolve(ThemeComponent::WallScreen),
                    Glass::Highlight | Glass::Drop, true);
    return;
  }
  if (IsGlass()) {
    // One frosted band, closed by a single shadow line
    ctx->fillRect(bounds(), ColorPicker::Resolve(k_backgroundColor));
    ctx->fillRect(KDRect(0, bounds().height() - 1, bounds().width(), 1),
                  ColorPicker::Resolve(ThemeComponent::SeparatorTitleBar));
    return;
  }
  /* As we cheated to layout the title view, we have to fill a very thin
   * rectangle at the top with the background color. */
  ctx->fillRect(KDRect(0, 0, bounds().width(), k_verticalShift),
                ColorPicker::Resolve(k_backgroundColor));
}

void TitleBarView::setTitle(I18n::Message title) {
  m_titleView.setMessage(title);
}

bool TitleBarView::setChargeState(Ion::Battery::Charge chargeState) {
  return m_batteryView.setChargeState(chargeState);
}

bool TitleBarView::setIsCharging(bool isCharging) {
  return m_batteryView.setIsCharging(isCharging);
}

bool TitleBarView::setIsPlugged(bool isPlugged) {
  return m_batteryView.setIsPlugged(isPlugged);
}

bool TitleBarView::setShiftAlphaLockStatus(
    Ion::Events::ShiftAlphaStatus status) {
  return m_shiftAlphaLockView.setStatus(status);
}

void TitleBarView::updateBatteryAnimation() {
  m_batteryView.updateBatteryAnimation();
}

int TitleBarView::numberOfSubviews() const { return 7; }

View* TitleBarView::subviewAtIndex(int index) {
  View* views[] = {&m_titleView,          &m_preferenceView,
                   &m_examModeIconView,   &m_examModeTextView,
                   &m_shiftAlphaLockView, &m_batteryView,
                   &m_separatorView};
  assert(0 <= index && index < static_cast<int>(std::size(views)));
  return views[index];
}

void TitleBarView::layoutGlass(bool force) {
  bool floating = IsFloating();
  KDCoordinate h = bounds().height();
  KDSize title = m_titleView.minimalSizeForOptimalDisplay();
  if (floating) {
    KDRect pill = pillFrame();
    setChildFrame(&m_titleView,
                  KDRect(pill.x() + 5, pill.y(), pill.width() - 10,
                         pill.height()),
                  force);
  } else {
    setChildFrame(&m_titleView,
                  KDRect(k_glassMargin, 0, title.width(), h - 1), force);
  }
  KDSize batterySize = m_batteryView.minimalSizeForOptimalDisplay();
  KDCoordinate x = bounds().width() - k_glassMargin - batterySize.width();
  setChildFrame(&m_batteryView,
                KDRect(x, (h - batterySize.height()) / 2, batterySize), force);
  KDSize unit = m_preferenceView.minimalSizeForOptimalDisplay();
  if (floating) {
    // The title floats in the middle: the unit, clock and percentage go left
    setChildFrame(&m_preferenceView,
                  KDRect(k_glassMargin, 0, unit.width(), h - 1), force);
  } else {
    x -= unit.width() + 6;
    setChildFrame(&m_preferenceView, KDRect(x, 0, unit.width(), h - 1),
                  force);
  }
  KDSize lock = m_shiftAlphaLockView.minimalSizeForOptimalDisplay();
  x -= lock.width() + 4;
  setChildFrame(&m_shiftAlphaLockView,
                KDRect(x, (h - lock.height()) / 2, lock), force);
  setChildFrame(&m_examModeIconView, KDRectZero, force);
  setChildFrame(&m_examModeTextView, KDRectZero, force);
  setChildFrame(&m_separatorView, KDRectZero, force);
}

void TitleBarView::layoutSubviews(bool force) {
  /* Cooki glass: the colors of the texts follow the bar they are on */
  bool floating = IsFloating();
  m_titleView.setBackgroundColor(floating ? ThemeComponent::SurfaceSelect
                                          : k_backgroundColor);
  m_titleView.setTextColor(floating ? ThemeComponent::TextSelect
                                    : ThemeComponent::TextWhite);
  m_preferenceView.setBackgroundColor(BackgroundComponent());
  m_preferenceView.setTextColor(floating
                                    ? ThemeComponent::TextGrayDark
                                    : ThemeComponent::TextChromeSecondary);
  if (IsGlass()) {
    layoutGlass(force);
    return;
  }
  setChildFrame(&m_titleView,
                KDRect(0, k_verticalShift, bounds().width(),
                       bounds().height() - k_verticalShift),
                force);
  setChildFrame(&m_preferenceView,
                KDRect(Metric::TitleBarExternHorizontalMargin, 0,
                       m_preferenceView.minimalSizeForOptimalDisplay().width(),
                       bounds().height()),
                force);
  KDSize batterySize = m_batteryView.minimalSizeForOptimalDisplay();
  setChildFrame(
      &m_batteryView,
      KDRect(bounds().width() - batterySize.width() -
                 Metric::TitleBarExternHorizontalMargin,
             (bounds().height() - batterySize.height()) / 2, batterySize),
      force);
  if (ExamModeManager::ExamMode().isActive()) {
    setChildFrame(
        &m_examModeIconView,
        KDRect(k_examIconMargin, (bounds().height() - k_examIconHeight) / 2,
               k_examIconWidth, k_examIconHeight),
        force);
    setChildFrame(&m_examModeTextView,
                  KDRect(k_examIconMargin - k_examTextWidth, k_verticalShift,
                         k_examTextWidth, bounds().height() - k_verticalShift),
                  force);
    I18n::Message examModeMessage;
    switch (ExamModeManager::ExamMode().ruleset()) {
      case ExamMode::Ruleset::English:
        examModeMessage = I18n::Message::ExamModeTitleBarUK;
        break;
      case ExamMode::Ruleset::Dutch:
        examModeMessage = I18n::Message::ExamModeTitleBarNL;
        break;
      case ExamMode::Ruleset::Portuguese:
        examModeMessage = I18n::Message::ExamModeTitleBarPT;
        break;
      case ExamMode::Ruleset::IBTest:
        examModeMessage = I18n::Message::ExamModeTitleBarIB;
        break;
      case ExamMode::Ruleset::STAAR:
        examModeMessage = I18n::Message::ExamModeTitleBarSTAAR;
        break;
      case ExamMode::Ruleset::Pennsylvania:
        examModeMessage = I18n::Message::ExamModeTitleBarPennsylvania;
        break;
      case ExamMode::Ruleset::SouthCarolina:
        examModeMessage = I18n::Message::ExamModeTitleBarSouthCarolina;
        break;
      case ExamMode::Ruleset::NorthCarolina:
        examModeMessage = I18n::Message::ExamModeTitleBarNorthCarolina;
        break;
      case ExamMode::Ruleset::SAT:
        examModeMessage = I18n::Message::ExamModeTitleBarSAT;
        break;
      default:
        examModeMessage = I18n::Message::Default;
    }
    m_examModeTextView.setMessage(examModeMessage);
  } else {
    setChildFrame(&m_examModeIconView, KDRectZero, force);
    m_examModeTextView.setMessage(I18n::Message::Default);
  }
  KDSize shiftAlphaLockSize =
      m_shiftAlphaLockView.minimalSizeForOptimalDisplay();
  setChildFrame(&m_shiftAlphaLockView,
                KDRect(bounds().width() - batterySize.width() -
                           Metric::TitleBarExternHorizontalMargin -
                           k_alphaRightMargin - shiftAlphaLockSize.width(),
                       (bounds().height() - shiftAlphaLockSize.height()) / 2,
                       shiftAlphaLockSize),
                force);
  setChildFrame(&m_separatorView,
                KDRect(0, bounds().height() - Metric::CellSeparatorThickness,
                       bounds().width(), Metric::CellSeparatorThickness),
                force);
}

void TitleBarView::refreshPreferences() {
  char buffer[k_preferenceTextSize];
  // Display Sci/ or Eng/ if the print float mode is not decimal
  const Preferences::PrintFloatMode printFloatMode =
      SharedGlobalPrefs().displayMode();
  I18n::Message floatModeMessage =
      printFloatMode == Preferences::PrintFloatMode::Decimal
          ? I18n::Message::Default
          : (printFloatMode == Preferences::PrintFloatMode::Scientific
                 ? I18n::Message::Sci
                 : I18n::Message::Eng);
  // Display the angle unit
  const AngleUnit angleUnit = SharedGlobalPrefs().angleUnit();
  I18n::Message angleMessage;
  switch (angleUnit) {
    case AngleUnit::Degree:
      angleMessage = I18n::Message::Deg;
      break;
    case AngleUnit::None:
      OMG_UNREACHABLE;
      [[fallthrough]];
    case AngleUnit::Radian:
      angleMessage = I18n::Message::Rad;
      break;
    case AngleUnit::Gradian:
      angleMessage = I18n::Message::Gon;
      break;
  }
  int length = Poincare::Print::CustomPrintf(
      buffer, k_preferenceTextSize, "%s%s", I18n::translate(floatModeMessage),
      I18n::translate(angleMessage));
  if (Clock::IsSet()) {
    int minutes = Clock::MinutesOfDay();
    length += Poincare::Print::CustomPrintf(
        buffer + length, k_preferenceTextSize - length, " %i:%s%i",
        minutes / 60, minutes % 60 < 10 ? "0" : "", minutes % 60);
  }
  if (m_batteryPercent <= 100) {
    Poincare::Print::CustomPrintf(buffer + length,
                                  k_preferenceTextSize - length, " %i%s",
                                  static_cast<int>(m_batteryPercent), "%");
  }
  m_preferenceView.setText(buffer);
  // Layout the exam mode icon if needed
  layoutSubviews();
}

/* Cooki: a Li-ion cell, from its voltage at rest; while charging it reads a
 * little high */
static int BatteryPercent(float voltage) {
  constexpr float k_volts[] = {3.60f, 3.70f, 3.75f, 3.80f, 3.85f,
                               3.90f, 4.00f, 4.10f, 4.20f};
  constexpr int k_percents[] = {0, 10, 25, 40, 55, 65, 80, 92, 100};
  if (voltage <= k_volts[0]) {
    return 0;
  }
  for (size_t i = 1; i < std::size(k_volts); i++) {
    if (voltage < k_volts[i]) {
      return k_percents[i - 1] +
             (voltage - k_volts[i - 1]) / (k_volts[i] - k_volts[i - 1]) *
                 (k_percents[i] - k_percents[i - 1]);
    }
  }
  return 100;
}

bool TitleBarView::updateStatus() {
  float voltage = 0;
  constexpr int k_samples = 4;
  for (int i = 0; i < k_samples; i++) {
    voltage += Ion::Battery::voltage();
  }
  int percent = BatteryPercent(voltage / k_samples);
  // The voltage wanders: a change of less than 3 points is not shown
  int shown = m_batteryPercent;
  bool batteryChanged = m_batteryPercent > 100 || percent >= shown + 3 ||
                        percent <= shown - 3 ||
                        (percent == 100 && shown != 100);
  if (batteryChanged) {
    m_batteryPercent = percent;
  }
  char before[k_preferenceTextSize];
  strlcpy(before, m_preferenceView.text(), sizeof(before));
  refreshPreferences();
  return strcmp(before, m_preferenceView.text()) != 0;
}

void TitleBarView::reload() {
  refreshPreferences();
  markWholeFrameAsDirty();
}
