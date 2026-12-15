#include "controller.h"

#include <apps/exam_mode_manager.h>
#include <apps/i18n.h>
#include <escher/glass.h>
#include <escher/theme/color_picker.h>
#include <ion/external_apps.h>
#include <kandinsky/font.h>
#include <string.h>

#include <algorithm>

#if !PLATFORM_DEVICE
#include <stdlib.h>
#endif

using namespace Escher;

namespace Manager {

// The flash of an N0120: two slots of 4 MiB
constexpr static uint32_t k_flashSize = 8 << 20;
// Apps begin on a 64 KiB sector: the end of the last one is lost to others
constexpr static uint32_t k_sector = 0x10000;
constexpr static KDCoordinate k_margin = 12;
constexpr static KDCoordinate k_barTop = 34;
constexpr static KDCoordinate k_barHeight = 20;
constexpr static KDCoordinate k_legendTop = 60;
constexpr static KDCoordinate k_listTop = 82;
constexpr static KDCoordinate k_rowHeight = 22;
constexpr static KDCoordinate k_footerTop = 200;

constexpr static KDColor k_colors[] = {
    KDColor::RGB24(0xE0983A), KDColor::RGB24(0x4FB86E),
    KDColor::RGB24(0x4D8FEA), KDColor::RGB24(0xE6609A),
    KDColor::RGB24(0x9B6BF0), KDColor::RGB24(0x2FB9C4),
    KDColor::RGB24(0xE8C02E), KDColor::RGB24(0xE0533F),
    KDColor::RGB24(0x86C23A), KDColor::RGB24(0xB07A50)};
constexpr static int k_numberOfColors = sizeof(k_colors) / sizeof(KDColor);
constexpr static KDColor k_systemColor = KDColor::RGB24(0x8A8A94);

static KDColor appColor(int index) { return k_colors[index % k_numberOfColors]; }

/* "320 Ko" under a megabyte, else "1,25 Mo": units and separator are those of
 * the language. */
static void formatSize(char* out, uint32_t bytes) {
  auto writeNumber = [](char* p, uint32_t n) {
    char digits[10];
    int length = 0;
    do {
      digits[length++] = '0' + n % 10;
      n /= 10;
    } while (n > 0);
    while (length > 0) {
      *p++ = digits[--length];
    }
    return p;
  };
  char* p = out;
  I18n::Message unit = I18n::Message::ManagerKB;
  if (bytes < (1u << 20)) {
    p = writeNumber(p, (bytes + 512) >> 10);
  } else {
    uint32_t hundredths = (bytes * 100 + (1u << 19)) >> 20;
    p = writeNumber(p, hundredths / 100);
    *p++ = I18n::translate(I18n::Message::ManagerDecimal)[0];
    *p++ = '0' + hundredths / 10 % 10;
    *p++ = '0' + hundredths % 10;
    unit = I18n::Message::ManagerMB;
  }
  *p++ = ' ';
  strlcpy(p, I18n::translate(unit), 8);
}

#if !PLATFORM_DEVICE
/* The simulator has no external apps: VIK_FAKE_APPS=<n> makes up n of them,
 * for screenshots only. */
static const char* const k_fakeNames[] = {
    "Cookie Clicker", "Fiches", "Wallpaper", "Snake", "Tetris", "Flappy",
    "2048", "Sudoku"};
static int s_fakeApps = -1;
#endif

Controller::Controller()
    : ViewController(nullptr),
      m_view(this),
      m_count(0),
      m_capacity(0),
      m_selected(0),
      m_firstRow(0),
      m_confirming(false) {}

void Controller::load() {
  m_count = 0;
  m_capacity = 0;
  const uint8_t* zoneStart[2];
  const uint8_t* zoneEnd[2];
  for (int z = 0; z < 2; z++) {
    if (!Ion::ExternalApps::zone(z, &zoneStart[z], &zoneEnd[z])) {
      zoneStart[z] = zoneEnd[z] = nullptr;
      continue;
    }
    m_capacity += zoneEnd[z] - zoneStart[z];
    if (z == 0 && m_capacity >= k_sector) {
      // The last sector of this zone keeps the saves of the games in flash
      m_capacity -= k_sector;
    }
  }
#if !PLATFORM_DEVICE
  if (s_fakeApps < 0) {
    const char* fake = getenv("VIK_FAKE_APPS");
    s_fakeApps = fake ? std::min(atoi(fake), 8) : 0;
  }
  if (s_fakeApps > 0) {
    m_capacity = 61 * k_sector + 39 * k_sector;
    for (; m_count < s_fakeApps; m_count++) {
      m_entries[m_count] = {nullptr, (1 + (m_count * 5) % 7) * k_sector,
                            static_cast<uint8_t>(m_count < 3 ? 0 : 1)};
    }
  }
#endif
  for (Ion::ExternalApps::App app :
       Ion::ExternalApps::Apps(ExamModeManager::ExamMode().isActive())) {
    if (m_count == k_maxApps) {
      break;
    }
    uint8_t* address = const_cast<uint8_t*>(app.address());
    uint8_t zone = address >= zoneStart[0] && address < zoneEnd[0] ? 0 : 1;
    uint32_t taken = (app.size() + k_sector - 1) & ~(k_sector - 1);
    if (zoneEnd[zone] != nullptr) {
      taken = std::min<uint32_t>(taken, zoneEnd[zone] - address);
    }
    m_entries[m_count++] = {address, taken, zone};
  }
  select(std::min(m_selected, std::max(m_count - 1, 0)));
  m_view.redraw();
}

static KDRect rowBand(int visibleRow, KDCoordinate width) {
  return KDRect(0, k_listTop + visibleRow * k_rowHeight, width, k_rowHeight);
}

static KDRect footerBand(KDRect bounds) {
  return KDRect(0, k_footerTop, bounds.width(), bounds.height() - k_footerTop);
}

void Controller::select(int index) {
  int previous = m_selected, previousFirstRow = m_firstRow;
  bool wasConfirming = m_confirming;
  m_selected = index;
  m_firstRow = std::clamp(m_firstRow, std::max(index - k_visibleRows + 1, 0),
                          index);
  m_confirming = false;
  /* Cooki: only what changed is drawn again, the two rows, or the list when
   * it scrolls: the whole screen at each key made the moves stutter */
  KDRect bounds = m_view.bounds();
  if (m_firstRow != previousFirstRow) {
    m_view.redrawRect(KDRect(0, k_listTop, bounds.width(),
                             k_visibleRows * k_rowHeight));
  } else {
    m_view.redrawRect(rowBand(previous - m_firstRow, bounds.width()));
    m_view.redrawRect(rowBand(index - m_firstRow, bounds.width()));
  }
  if (wasConfirming) {
    m_view.redrawRect(footerBand(bounds));
  }
}

void Controller::viewWillAppear() {
  load();
  ViewController::viewWillAppear();
}

bool Controller::handleEvent(Ion::Events::Event event) {
  if (m_confirming) {
    if (event == Ion::Events::OK || event == Ion::Events::EXE) {
#if !PLATFORM_DEVICE
      if (m_entries[m_selected].address == nullptr) {
        s_fakeApps--;
        load();
        return true;
      }
#endif
      Ion::ExternalApps::App(m_entries[m_selected].address).eraseMagicCode();
      load();
      return true;
    }
    // Anything else gives up
    select(m_selected);
    return event == Ion::Events::Back;
  }
  if (event == Ion::Events::Up || event == Ion::Events::Down) {
    int step = event == Ion::Events::Up ? -1 : 1;
    if (m_count > 0) {
      select((m_selected + step + m_count) % m_count);
    }
    return true;
  }
  if ((event == Ion::Events::OK || event == Ion::Events::EXE) && m_count > 0) {
    m_confirming = true;
    // The row asks, the hint tells how to answer
    m_view.redrawRect(rowBand(m_selected - m_firstRow, m_view.bounds().width()));
    m_view.redrawRect(footerBand(m_view.bounds()));
    return true;
  }
  return false;
}

static KDCoordinate textWidth(const char* text, KDFont::Size font) {
  return KDFont::Font(font)->stringSize(text).width();
}

/* Cooki glass: eight patterns, etched in [ink] over [ground] */
static void drawPattern(KDContext* ctx, KDRect rect, int pattern, KDColor ink,
                        KDColor ground) {
  KDColor row[320];
  KDPoint o = ctx->origin();
  KDColor under[320];
  for (KDCoordinate y = rect.top(); y <= rect.bottom(); y++) {
    KDGlass::Row(ground, rect.left() + o.x(), y + o.y(), rect.width(), under);
    for (KDCoordinate x = rect.left(); x <= rect.right(); x++) {
      int ax = x + o.x(), ay = y + o.y();
      bool on;
      switch (pattern % 8) {
        case 0: on = true; break;                          // solid
        case 1: on = (ax + ay) % 4 < 2; break;             // hatching
        case 2: on = ax % 3 == 0; break;                   // columns
        case 3: on = ax % 3 == 0 && ay % 3 == 0; break;    // dots
        case 4: on = ay % 3 != 1; break;                   // rows
        case 5: on = (ax - ay + 400) % 4 < 2; break;       // hatching back
        case 6: on = ax % 4 == 0 || ay % 4 == 0; break;    // grid
        default: on = ((ax >> 1) + (ay >> 1)) % 2; break;  // checks
      }
      row[x - rect.left()] = on ? ink : under[x - rect.left()];
    }
    ctx->fillRectWithPixels(KDRect(rect.left(), y, rect.width(), 1), row,
                            nullptr);
  }
}

void Controller::ContentView::drawGlass(KDContext* ctx, KDRect rect) const {
  using S = KDGlass::Surface;
  const Controller* c = m_controller;
  const GlassTokens& t = Glass::Tokens();
  bool vitrine = Glass::CurrentLayout() == Glass::Layout::Vitrine;
  KDColor wall = Glass::Surface(S::Wall);
  KDColor raised = Glass::Surface(S::Raised);
  KDColor panel = Glass::Surface(S::Panel);
  KDColor well = Glass::Surface(S::Well);
  KDColor ink = Glass::Gray(t.strong);
  KDColor secondary = Glass::Gray(t.secondary);
  KDCoordinate width = bounds().width();
  KDRect card(8, 6, width - 16, 70);
  /* Vitrine: the wall only around the panes, each section drawn only if it
   * is to be redrawn (a move redraws two rows) */
  KDRect top(0, 0, width, k_listTop);
  KDRect listBand(0, k_listTop, width, k_visibleRows * k_rowHeight);
  KDRect bottom(0, listBand.bottom() + 1, width,
                bounds().height() - listBand.bottom() - 1);
  if (!vitrine) {
    ctx->fillRect(bounds(), wall);
  } else if (rect.intersects(top)) {
    Glass::FillAroundPane(ctx, top, wall, card);
  }

  uint32_t used = 0;
  for (int i = 0; i < c->m_count; i++) {
    used += c->m_entries[i].taken;
  }
  uint32_t system = k_flashSize - c->m_capacity;
  uint32_t free = c->m_capacity > used ? c->m_capacity - used : 0;

  char line[64];
  char size[16];
  // The card: what is used, the gauge, its legend
  if (rect.intersects(top)) {
  Glass::DrawPane(ctx, card, S::Raised, wall);
  formatSize(line, system + used);
  strlcat(line, " ", sizeof(line));
  strlcat(line, I18n::translate(I18n::Message::ManagerUsedOf), sizeof(line));
  strlcat(line, " ", sizeof(line));
  formatSize(size, k_flashSize);
  strlcat(line, size, sizeof(line));
  ctx->drawString(line, KDPoint(card.x() + 10, card.y() + 6),
                  {.glyphColor = ink, .backgroundColor = raised});
  KDRect gauge(card.x() + 10, card.y() + 30, card.width() - 20, 14);
  Glass::DrawPane(ctx, gauge.translatedBy(KDPoint(0, -1)), S::Well, raised,
                  Glass::Shadow, true);
  KDCoordinate x = gauge.x() + 2;
  KDCoordinate inner = gauge.width() - 4;
  uint32_t before = 0;
  auto part = [&](uint32_t bytes, int pattern) {
    before += bytes;
    KDCoordinate end =
        gauge.x() + 2 + static_cast<uint64_t>(before) * inner / k_flashSize;
    if (end - x > 1) {
      // One pixel of the well parts it from the next
      drawPattern(ctx, KDRect(x, gauge.y() + 2, end - x - 1, gauge.height() - 5),
                  pattern, pattern == 0 ? secondary : ink, well);
    }
    x = end;
  };
  part(system, 0);
  for (int i = 0; i < c->m_count; i++) {
    part(c->m_entries[i].taken, i + 1);
  }
  KDGlyph::Style small = {.glyphColor = secondary,
                          .backgroundColor = raised,
                          .font = KDFont::Size::Small};
  KDCoordinate legendX = card.x() + 10;
  for (int i = 0; i < 2; i++) {
    KDRect swatch(legendX, card.y() + 53, 9, 9);
    if (i == 0) {
      ctx->fillRect(swatch, secondary);
    } else {
      ctx->fillRect(swatch, well);
      ctx->strokeRect(swatch, Glass::Gray(t.lineStrong));
    }
    formatSize(size, i == 0 ? system : free);
    strlcpy(line,
            I18n::translate(i == 0 ? I18n::Message::ManagerSystem
                                   : I18n::Message::ManagerFree),
            sizeof(line));
    strlcat(line, " ", sizeof(line));
    strlcat(line, size, sizeof(line));
    ctx->drawString(line, KDPoint(legendX + 13, card.y() + 51), small);
    legendX += 13 + textWidth(line, KDFont::Size::Small) + 16;
  }
  }

  // The apps: cards in Vitrine, one sheet in Atlas
  KDRect list(8, k_listTop + 2, width - 16, k_visibleRows * k_rowHeight);
  if (!vitrine) {
    Glass::DrawPane(ctx,
                    KDRect(list.x(), list.y() - 2, list.width(),
                           list.height() + 4),
                    S::Panel, wall);
  }
  if (vitrine) {
    // The wall of the list: around the cards of the rows
    for (int r = 0; r < k_visibleRows; r++) {
      KDRect band = rowBand(r, width);
      if (!rect.intersects(band)) {
        continue;
      }
      if (c->m_firstRow + r < c->m_count) {
        Glass::FillAroundPane(
            ctx, band, wall,
            KDRect(list.x(), band.y() + 1, list.width(), 19), true);
      } else {
        ctx->fillRect(band, wall);
      }
    }
  }
  if (c->m_count == 0) {
    ctx->alignAndDrawString(
        I18n::translate(I18n::Message::ManagerNoApps),
        KDPoint(0, k_listTop + k_rowHeight), KDSize(width, k_rowHeight),
        {.style = {.glyphColor = Glass::Gray(t.text),
                   .backgroundColor = vitrine ? wall : panel},
         .horizontalAlignment = KDGlyph::k_alignCenter});
  }
  int last = std::min(c->m_firstRow + k_visibleRows, c->m_count);
  for (int i = c->m_firstRow; i < last; i++) {
    KDRect row(list.x(), k_listTop + (i - c->m_firstRow) * k_rowHeight,
               list.width(), k_rowHeight);
    if (vitrine && !rect.intersects(rowBand(i - c->m_firstRow, width))) {
      continue;
    }
    bool selected = i == c->m_selected;
    bool asking = selected && c->m_confirming;
    KDColor surface = selected ? raised : panel;
    KDColor text = Glass::Gray(t.text);
    if (vitrine) {
      Glass::DrawPane(ctx, KDRect(row.x(), row.y() + 1, row.width(), 19),
                      selected ? S::Raised : S::Panel, wall,
                      Glass::Highlight | Glass::Drop, true);
    } else {
      ctx->fillRect(row, surface);
      if (i < last - 1) {
        ctx->fillRect(KDRect(row.x() + 26, row.bottom(), row.width() - 34, 1),
                      Glass::Gray(t.line));
      }
    }
    if (asking) {
      // The question stands out: the row turns to the accent
      KDRect ask(row.x() + 4, row.y() + 3, row.width() - 8, row.height() - 6);
      Glass::FillRoundedRect(ctx, ask, Glass::Gray(t.accent), true);
      surface = Glass::Gray(t.accent);
      text = Glass::Gray(t.onAccent);
    } else if (selected) {
      ctx->fillRect(KDRect(row.x(), row.y() + 5, 3, 12), Glass::Gray(t.accent));
    }
    // Its pattern, as in the gauge
    KDRect swatch(row.x() + 9, row.y() + 5, 11, 11);
    drawPattern(ctx, swatch, i + 1, asking ? text : ink, surface);
    ctx->strokeRect(swatch, asking ? text : ink);
    const Entry& entry = c->m_entries[i];
    const char* name = nullptr;
#if !PLATFORM_DEVICE
    if (entry.address == nullptr) {
      name = k_fakeNames[i % 8];
    }
#endif
    if (entry.address != nullptr) {
      name = Ion::ExternalApps::App(entry.address).name();
    }
    KDCoordinate rightX = row.right() - 10;
    if (asking) {
      strlcpy(line, I18n::translate(I18n::Message::ManagerAsk), sizeof(line));
    } else {
#if PLATFORM_DEVICE
      bool inSlotA = reinterpret_cast<uintptr_t>(entry.address) < 0x90400000;
#else
      bool inSlotA = entry.zone == 1;
#endif
      // The slot on a key cap, the size before it
      KDRect cap(rightX - 13, row.y() + 3, 14, 15);
      Glass::DrawPane(ctx, cap, S::Well, surface, Glass::Highlight, true);
      ctx->alignAndDrawString(inSlotA ? "A" : "B", cap.origin(), cap.size(),
                              {.style = {.glyphColor = secondary,
                                         .backgroundColor = well,
                                         .font = KDFont::Size::Small},
                               .horizontalAlignment = KDGlyph::k_alignCenter,
                               .verticalAlignment = KDGlyph::k_alignCenter});
      rightX = cap.x() - 6;
      formatSize(line, entry.taken);
    }
    KDCoordinate rightWidth = textWidth(line, KDFont::Size::Small);
    ctx->drawString(line, KDPoint(rightX - rightWidth, row.y() + 4),
                    {.glyphColor = asking ? text : secondary,
                     .backgroundColor = surface,
                     .font = KDFont::Size::Small});
    KDCoordinate nameX = row.x() + 28;
    int maxGlyphs = (rightX - rightWidth - 8 - nameX) /
                    KDFont::GlyphMaxWidth(KDFont::Size::Large);
    ctx->drawString(name ? name : "?", KDPoint(nameX, row.y() + 2),
                    {.glyphColor = text, .backgroundColor = surface},
                    maxGlyphs);
  }
  if (c->m_count > k_visibleRows) {
    KDCoordinate track = k_visibleRows * k_rowHeight - 8;
    KDCoordinate y0 = k_listTop + 4;
    ctx->fillRect(KDRect(width - 5, y0, 2, track), well);
    ctx->fillRect(KDRect(width - 5, y0 + track * c->m_firstRow / c->m_count, 2,
                         track * k_visibleRows / c->m_count),
                  Glass::Gray(t.accent));
  }
  const char* hint = I18n::translate(c->m_confirming
                                         ? I18n::Message::ManagerConfirm
                                         : I18n::Message::ManagerHint);
  KDCoordinate hintWidth = textWidth(hint, KDFont::Size::Small) + 20;
  KDRect pill((width - hintWidth) / 2, k_footerTop, hintWidth, 16);
  if (vitrine && rect.intersects(bottom)) {
    if (c->m_count > 0) {
      Glass::FillAroundPane(ctx, bottom, wall, pill, true);
    } else {
      ctx->fillRect(bottom, wall);
    }
  }
  if (c->m_count > 0 && rect.intersects(bottom)) {
    // The hint on a pill of glass at the bottom
    Glass::DrawPane(ctx, pill, S::Panel, wall, Glass::Highlight, true);
    ctx->alignAndDrawString(hint, pill.origin(), pill.size(),
                            {.style = {.glyphColor = secondary,
                                       .backgroundColor = panel,
                                       .font = KDFont::Size::Small},
                             .horizontalAlignment = KDGlyph::k_alignCenter,
                             .verticalAlignment = KDGlyph::k_alignCenter});
  }
}

void Controller::ContentView::drawRect(KDContext* ctx, KDRect rect) const {
  if (Glass::On()) {
    drawGlass(ctx, rect);
    return;
  }
  const Controller* c = m_controller;
  KDColor background = ColorPicker::Resolve(ThemeComponent::DefaultBackground);
  KDColor text = ColorPicker::Resolve(ThemeComponent::TextDefault);
  KDColor secondary = KDColor::Blend(text, background, 150);
  KDColor freeColor = KDColor::Blend(text, background, 45);
  KDCoordinate width = bounds().width();
  ctx->fillRect(bounds(), background);

  uint32_t used = 0;
  for (int i = 0; i < c->m_count; i++) {
    used += c->m_entries[i].taken;
  }
  uint32_t system = k_flashSize - c->m_capacity;
  uint32_t free = c->m_capacity > used ? c->m_capacity - used : 0;

  // "2,31 Mo utilisés sur 8,00 Mo"
  char line[64];
  char size[16];
  formatSize(line, system + used);
  strlcat(line, " ", sizeof(line));
  strlcat(line, I18n::translate(I18n::Message::ManagerUsedOf), sizeof(line));
  strlcat(line, " ", sizeof(line));
  formatSize(size, k_flashSize);
  strlcat(line, size, sizeof(line));
  ctx->drawString(line, KDPoint(k_margin, 8),
                  {.glyphColor = text, .backgroundColor = background});

  // The bar: the system, each app in its color, then what is free
  KDCoordinate barWidth = width - 2 * k_margin;
  KDCoordinate x = k_margin;
  uint32_t before = 0;
  auto part = [&](uint32_t bytes, KDColor color) {
    before += bytes;
    KDCoordinate end =
        k_margin + static_cast<uint64_t>(before) * barWidth / k_flashSize;
    ctx->fillRect(KDRect(x, k_barTop, end - x, k_barHeight), color);
    x = end;
  };
  part(system, k_systemColor);
  for (int i = 0; i < c->m_count; i++) {
    part(c->m_entries[i].taken, appColor(i));
  }
  ctx->fillRect(KDRect(x, k_barTop, k_margin + barWidth - x, k_barHeight),
                freeColor);
  // Its rounded ends: what lies outside a circle of radius 6 in each corner
  constexpr int k_radius = 6;
  constexpr uint8_t k_inset[k_radius] = {3, 2, 1, 1, 0, 0};
  for (int dy = 0; dy < k_radius; dy++) {
    for (KDCoordinate y : {k_barTop + dy, k_barTop + k_barHeight - 1 - dy}) {
      ctx->fillRect(KDRect(k_margin, y, k_inset[dy], 1), background);
      ctx->fillRect(KDRect(k_margin + barWidth - k_inset[dy], y, k_inset[dy], 1),
                    background);
    }
  }

  // The legend: the system and what is free
  KDGlyph::Style small = {.glyphColor = secondary,
                          .backgroundColor = background,
                          .font = KDFont::Size::Small};
  KDCoordinate legendX = k_margin;
  for (int i = 0; i < 2; i++) {
    ctx->fillRect(KDRect(legendX, k_legendTop + 3, 8, 8),
                  i == 0 ? k_systemColor : freeColor);
    formatSize(size, i == 0 ? system : free);
    strlcpy(line,
            I18n::translate(i == 0 ? I18n::Message::ManagerSystem
                                   : I18n::Message::ManagerFree),
            sizeof(line));
    strlcat(line, " ", sizeof(line));
    strlcat(line, size, sizeof(line));
    ctx->drawString(line, KDPoint(legendX + 12, k_legendTop), small);
    legendX += 12 + textWidth(line, KDFont::Size::Small) + 16;
  }

  // The apps
  if (c->m_count == 0) {
    ctx->alignAndDrawString(
        I18n::translate(I18n::Message::ManagerNoApps),
        KDPoint(0, k_listTop + k_rowHeight), KDSize(width, k_rowHeight),
        {.style = {.glyphColor = secondary, .backgroundColor = background},
         .horizontalAlignment = KDGlyph::k_alignCenter});
  }
  int last = std::min(c->m_firstRow + k_visibleRows, c->m_count);
  for (int i = c->m_firstRow; i < last; i++) {
    KDCoordinate y = k_listTop + (i - c->m_firstRow) * k_rowHeight;
    bool selected = i == c->m_selected;
    KDColor rowColor = background;
    KDColor rowText = text;
    if (selected) {
      rowColor = c->m_confirming
                     ? KDColor::RGB24(0xD9443A)
                     : ColorPicker::Resolve(ThemeComponent::SurfaceSelect);
      rowText = c->m_confirming
                    ? KDColor::RGB24(0xFFFFFF)
                    : ColorPicker::Resolve(ThemeComponent::TextSelect);
      ctx->fillRect(KDRect(6, y, width - 12, k_rowHeight), rowColor);
    }
    ctx->fillRect(KDRect(k_margin + 2, y + 6, 10, 10), appColor(i));
    const Entry& entry = c->m_entries[i];
    const char* name = nullptr;
#if !PLATFORM_DEVICE
    if (entry.address == nullptr) {
      name = k_fakeNames[i % 8];
    }
#endif
    if (entry.address != nullptr) {
      name = Ion::ExternalApps::App(entry.address).name();
    }
    // Right: the size and the slot, or the question
    if (selected && c->m_confirming) {
      strlcpy(line, I18n::translate(I18n::Message::ManagerAsk), sizeof(line));
    } else {
      formatSize(line, entry.taken);
#if PLATFORM_DEVICE
      bool inSlotA = reinterpret_cast<uintptr_t>(entry.address) < 0x90400000;
#else
      bool inSlotA = entry.zone == 1;
#endif
      strlcat(line, inSlotA ? "  A" : "  B", sizeof(line));
    }
    KDCoordinate rightWidth = textWidth(line, KDFont::Size::Small);
    KDCoordinate rightX = width - k_margin - 4 - rightWidth;
    ctx->drawString(line, KDPoint(rightX, y + 4),
                    {.glyphColor = selected ? rowText : secondary,
                     .backgroundColor = rowColor,
                     .font = KDFont::Size::Small});
    // The name, cut before the right part
    KDCoordinate nameX = k_margin + 20;
    int maxGlyphs = (rightX - 8 - nameX) / KDFont::GlyphMaxWidth(KDFont::Size::Large);
    ctx->drawString(name ? name : "?", KDPoint(nameX, y + 2),
                    {.glyphColor = rowText, .backgroundColor = rowColor},
                    maxGlyphs);
  }
  // A scroll bar when not all rows fit
  if (c->m_count > k_visibleRows) {
    KDCoordinate track = k_visibleRows * k_rowHeight;
    ctx->fillRect(KDRect(width - 4, k_listTop, 2, track), freeColor);
    ctx->fillRect(KDRect(width - 4,
                         k_listTop + track * c->m_firstRow / c->m_count, 2,
                         track * k_visibleRows / c->m_count),
                  secondary);
  }

  if (c->m_count > 0) {
    ctx->alignAndDrawString(
        I18n::translate(c->m_confirming ? I18n::Message::ManagerConfirm
                                        : I18n::Message::ManagerHint),
        KDPoint(0, k_footerTop), KDSize(width, 16),
        {.style = small, .horizontalAlignment = KDGlyph::k_alignCenter});
  }
}

}  // namespace Manager
