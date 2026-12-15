#pragma once

#include <ion/timing.h>

#include <apps/shared/dots.h>
#include <escher/regular_table_view_data_source.h>
#include <escher/selectable_table_view.h>
#include <escher/selectable_table_view_data_source.h>
#include <escher/selectable_table_view_delegate.h>
#include <escher/stack_view_controller.h>
#include <escher/glass.h>
#include <escher/theme/color_picker.h>
#include <escher/transparent_themed_image_view.h>
#include <escher/metric.h>
#include <escher/view_controller.h>

#include "app_cell.h"
#include "menu_controller.h"

namespace Home {

class Controller : public Escher::ViewController,
                   public Escher::SimpleTableViewDataSource,
                   public Escher::SelectableTableViewDelegate {
 public:
  Controller(Escher::Responder* parentResponder,
             Escher::SelectableTableViewDataSource* selectionDataSource);

  // Cooki glass: a glass theme draws Home in its own layout
  Escher::View* view() override {
    return Escher::Glass::On() ? static_cast<Escher::View*>(&m_glassView)
                               : &m_view;
  }

  bool handleEvent(Ion::Events::Event event) override;
  void viewWillAppear() override;

  // Cooki: the menu opened by holding OK, the moves and the animations
  enum class BarPosition : uint8_t { Top = 0, Bottom, Left, Right };
  constexpr static int k_numberOfBarPositions = 4;
  bool wallpaperHidden() const { return m_layout.hideWallpaper; }
  bool wallpaperBlurred() const { return m_layout.blurWallpaper; }
  BarPosition barPosition() const {
    return static_cast<BarPosition>(m_layout.barPosition);
  }
  /* Whether the Home screen draws the bar itself, in place of the one of the
   * window: to move it or to show the wallpaper through it. Never in exam
   * mode, whose state the bar of the window shows. */
  bool ownsBar() const;
  void menuDidChoose(MenuController::Action action);
  /* Plays what the last event started (the card of the new selection
   * appearing, the scroll to another row), drawing the frames itself. */
  void playPendingAnimation();
  /* Cooki: the text of the bars (unit, clock, battery percentage) as last
   * drawn, to redraw a bar when it changes */
  mutable char m_drawnStatus[24] = {};
  void drawStatus(KDContext* ctx, KDPoint at, KDColor ink, KDColor background) const;
  /* Vitrine: the selected icon floats for a while after the last key. The
   * frames are drawn by a loop that ends when a key goes down. */
  void playIdleAnimation();
  void noteKey() { m_lastKey = Ion::Timing::millis(); }

  int numberOfRows() const override {
    return ((numberOfIcons() - 1) / k_numberOfColumns) + 1;
  }
  int numberOfColumns() const override { return k_numberOfColumns; }
  Escher::HighlightCell* reusableCell(int index) override;
  int reusableCellCount() const override { return k_numberOfReusableCells; }
  void fillCellForLocation(Escher::HighlightCell* cell, int column,
                           int row) override;
  bool canSelectCellAtLocation(int column, int row) override {
    assert(column >= 0 && column < numberOfColumns() && row >= 0 &&
           row < numberOfRows());
    return row < numberOfRows() - 1 || column <= columnOfLastIcon();
  }
  void tableViewDidChangeSelectionAndDidScroll(
      Escher::SelectableTableView* t, int previousSelectedCol,
      int previousSelectedRow, KDPoint previousOffset,
      bool withinTemporarySelection) override;

 protected:
  void handleResponderChainEvent(ResponderChainEvent event) override;

 private:
  // SimpleTableViewDataSource
  KDCoordinate defaultRowHeight() override { return k_cellHeight; }
  KDCoordinate defaultColumnWidth() override { return k_cellWidth; }

  int numberOfIcons() const;
  Escher::SelectableTableViewDataSource* selectionDataSource() const;
  void switchToSelectedApp();
  bool appIsForbidden(I18n::Message appName) const;
  I18n::Message forbiddenAppMessage() const;

  // Conversion index <--> column/row
  int columnOfIconAtIndex(int iconIndex) const {
    return iconIndex % k_numberOfColumns;
  }
  int rowOfIconAtIndex(int iconIndex) const {
    return iconIndex / k_numberOfColumns;
  }
  int indexOfIconAtColumnAndRow(int column, int row) const {
    return row * k_numberOfColumns + column;
  }
  int indexOfAppAtColumnAndRow(int column, int row) const {
    return appIndexAtPosition(indexOfIconAtColumnAndRow(column, row));
  }
  /* The order of the icons, which the owner can change: the application shown
   * at each position, as its index in the default order. */
  int appIndexAtPosition(int position) const {
    return position < m_layout.count ? m_layout.apps[position] : position + 1;
  }
  int positionOfAppIndex(int appIndex) const;
  void loadLayout();
  void saveLayout();
  void moveApp(int fromPosition, int toPosition);
  bool waitForLongPress();
  void openMenu();
  void setMoving(bool moving);
  AppCell* selectedAppCell();
  /* Redraws the window at the screen's next refresh; [lastFrame]: when the
   * last frame was shown */
  void showFrame(uint64_t* lastFrame);
  int columnOfLastIcon() { return columnOfIconAtIndex(numberOfIcons() - 1); }
  void updateBar();

  class ContentView : public Escher::View {
   public:
    ContentView(Controller* controller,
                Escher::SelectableTableViewDataSource* selectionDataSource);
    Escher::SelectableTableView* selectableTableView();
    void drawRect(KDContext* ctx, KDRect rect) const override;
    void reload() { markWholeFrameAsDirty(); }
    void reloadBottomRow(SimpleTableViewDataSource* dataSource,
                         int lastIconColumn);
    void reloadPageIndicator();
    void relayout() {
      layoutSubviews(true);
      markWholeFrameAsDirty();
    }
    // Redraws the battery of the bar if its charge changed
    void refreshBattery();
    void markBar() { markRectAsDirty(barFrame()); }

   private:
    /* The bar of the Home screen, when it draws its own: on one side of the
     * screen, frosted over the wallpaper. */
    KDRect barFrame() const;
    KDRect contentFrame() const;
    void drawBar(KDContext* ctx) const;
    mutable uint8_t m_drawnCharge = 0xFF;
    /* The page indicator is a row of dots drawn under the table view, one dot
     * per row of applications. The dot of the selected row is stretched. */
    void drawPageIndicator(KDContext* ctx) const;
    KDRect pageIndicatorFrame() const;
    int numberOfRows() const;
    int selectedRow() const;
    int numberOfSubviews() const override { return 1; }
    View* subviewAtIndex(int index) override;
    void layoutSubviews(bool force = false) override;
    Controller* m_controller;
    Escher::SelectableTableView m_selectableTableView;
  };
  /* The table view displays exactly k_numberOfVisibleRows rows, which are
   * then the only rows the reusable cells have to cover. */
  constexpr static KDCoordinate k_topMargin = 4;
  constexpr static KDCoordinate k_barThickness = Escher::Metric::TitleBarHeight;
  constexpr static uint8_t k_barOpacity = 130;
  constexpr static int k_numberOfColumns = 3;
  constexpr static int k_numberOfVisibleRows = 2;
  /* While a scroll is animated, three rows are partly visible. */
  constexpr static int k_numberOfReusableCells =
      (k_numberOfVisibleRows + 1) * k_numberOfColumns;
  constexpr static int k_cellHeight = 100;
  constexpr static int k_cellWidth = 100;
  // Page indicator
  constexpr static Shared::Dots::Size k_pageIndicatorDotSize =
      Shared::Dots::Size::Small;
  constexpr static KDCoordinate k_pageIndicatorDiameter = 6;
  constexpr static KDCoordinate k_pageIndicatorMargin = 6;
  constexpr static KDCoordinate k_pageIndicatorSelectedLength = 16;
  constexpr static KDCoordinate k_pageIndicatorHeight = 18;
  // Animations: they last a given time, whatever the frame rate
  constexpr static uint32_t k_framePeriod = 16;
  // A frame drawn in less waits for the screen's refresh (as NumDash does)
  constexpr static uint32_t k_vsyncLimit = 22;
  constexpr static uint32_t k_cardDuration = 110;
  constexpr static uint32_t k_scrollDuration = 160;
  constexpr static uint32_t k_holdDuration = 5000;
  constexpr static uint32_t k_holdBarDelay = 300;
  constexpr static int k_maxOrderedApps = 64;
  /* Saved in the storage, as the record "ho.sys". The order holds the apps
   * that were there when it was saved: it is checked against those there now
   * (loadLayout). */
  struct __attribute__((packed)) Layout {
    constexpr static char k_recordName[] = "ho";
    constexpr static uint8_t k_version = 2;
    uint8_t version = k_version;
    bool hideWallpaper = false;
    bool blurWallpaper = false;
    uint8_t barPosition = static_cast<uint8_t>(BarPosition::Top);
    uint8_t count = 0;
    uint8_t apps[k_maxOrderedApps];
  };
  /* Cooki glass: Home in a glass layout. Vitrine: the selected app on a
   * large pane of glass between the panes of its neighbors, all the apps in
   * a dock below, a scrubber telling where the dock is. Atlas: one row per
   * app on a sheet of glass, with the key that opens it, a rail on the side
   * and the position in the bar. Selection, order, menu and moves are those
   * of the grid. */
  class GlassView : public Escher::View {
   public:
    GlassView(Controller* controller);
    void drawRect(KDContext* ctx, KDRect rect) const override;
    // Marks what a move of the selection changes
    void selectionDidChange(int previous, int current);
    void reload() { markWholeFrameAsDirty(); }
    void markBar() { markRectAsDirty(KDRect(0, 0, bounds().width(), top())); }
    /* Vitrine: the pose of the floating icon, [phase] in ms, [amplitude]
     * from 0 (at rest) to 256, and its next frame */
    void setPose(uint32_t phase, int amplitude) {
      m_phase = phase;
      m_amplitude = amplitude;
      markRectAsDirty(stageFrame());
    }
    /* Vitrine: a move of the selection glides instead of being redrawn at
     * once. prepareGlide, before the selection changes, keeps where things
     * stand; then each setGlide draws a step from there to the new selection,
     * [progress] 0 to 1, only what moves: the floating apps, the dock and its
     * scrubber (the name, once). The last step is the still picture. */
    void prepareGlide();
    bool glidePending() const { return m_gliding; }
    void setGlide(float progress);
    void endGlide() { m_gliding = false; }

   private:
    constexpr static KDCoordinate k_iconWidth = 55;
    constexpr static KDCoordinate k_iconHeight = 56;
    constexpr static int k_dockSlots = 9;
    constexpr static KDCoordinate k_slotWidth = 33;
    constexpr static int k_listRows = 6;
    constexpr static KDCoordinate k_rowHeight = 37;
    KDCoordinate top() const;
    int count() const { return m_controller->numberOfIcons(); }
    int selected() const { return m_controller->selectedPosition(); }
    int dockStart() const;
    /* Vitrine: the selected app floats with no pane behind it, its shadow on
     * the wallpaper. Its icon turns a little about its vertical axis, as a
     * tile of some thickness would, a glint running over it, and rises and
     * falls; the shadow shrinks as it rises. Each row of the stage is
     * composed in RAM, then sent once: no flicker. */
    KDRect heroFrame() const;
    KDRect stageFrame() const;
    void drawStage(KDContext* ctx) const;
    // A soft shadow on the wallpaper, centered on [c], dithered
    void drawShadow(KDContext* ctx, KDPoint c, int rx, int ry) const;
    /* The icons as the glass shows them, made of its 16 grays: per pixel, a
     * byte, the gray level of the icon over black (high 4 bits) and how much
     * of what is under it shows through, 0 to 15 (low 4 bits). Decoded once,
     * then kept, identified by their compressed pixels: at full size, the
     * apps of the band (k_fullIcons, as many as it shows), at the start of
     * the scratch buffer, checked as other views write there too; at half
     * size, each 2 x 2 block a pixel, those of the dock. */
    struct FullIcon {
      const void* key = nullptr;  // none yet
      uint32_t check = 0;
      uint32_t used = 0;
      uint8_t pixels[k_iconWidth * k_iconHeight];
    };
    constexpr static int k_fullIcons = 3;  // the band shows 3 apps at most
    constexpr static int k_halfWidth = k_iconWidth / 2;
    constexpr static int k_halfHeight = k_iconHeight / 2;
    struct HalfIcon {
      const void* key = nullptr;
      uint32_t used = 0;
      uint8_t pixels[k_halfWidth * k_halfHeight];
    };
    constexpr static int k_halfIcons = 11;  // the dock scrolling shows 10
    const FullIcon* fullIcon(KDContext* ctx, int position) const;
    /* The floating icon takes light: its grays and see-through at full
     * precision, kept in the free part of the scratch buffer while only it is
     * drawn (the see-through, k_iconWidth * k_iconHeight bytes before) */
    /* The icon of the app at [position] in its own colors if it is a game:
     * nullptr for a built-in app (drawn in grays) or an icon not readable */
    const KDColor* iconColors(int position, const uint8_t** alpha) const;
    const uint8_t* stageGrays(KDContext* ctx, const FullIcon* icon,
                              const uint8_t** see) const;
    const HalfIcon* halfIcon(KDContext* ctx, int position) const;
    /* Decodes the icon of [position] into the scratch buffer, after the full
     * size icon; returns what identifies it, nullptr if it cannot be kept.
     * iconPixel then reads its pixel [i]. */
    const void* decodeIcon(KDContext* ctx, int position) const;
    void iconPixel(int i, int* gray, int* see) const;
    /* The band of the stage, the whole width: the floating apps at
     * [carousel], each over its shadow, the wallpaper between them */
    KDRect bandFrame() const;
    void drawBand(KDContext* ctx, float carousel) const;
    // An app of the band, [r] places from the middle, in columns [left, right)
    void drawBandApp(KDContext* ctx, int position, float r, KDRect rect) const;
    void drawName(KDContext* ctx) const;
    // The slots of the dock, its first app at [first], raised at [highlight]
    void drawDock(KDContext* ctx, float first, float highlight) const;
    void drawScrubber(KDContext* ctx, float first) const;
    KDRect dockFrame() const;
    KDRect rowFrame(int position) const;
    void drawBar(KDContext* ctx) const;
    void drawVitrine(KDContext* ctx, KDRect rect) const;
    void drawAtlas(KDContext* ctx, KDRect rect) const;
    void drawBattery(KDContext* ctx, KDPoint p, KDColor ink,
                     KDColor background) const;
    /* The icon of the app at [position], with its top left corner at [p],
     * over [surface]; at half its size, it is drawn over black and over white
     * and the two are blended over the glass. */
    void drawIcon(KDContext* ctx, int position, KDPoint p, KDColor surface,
                  bool half) const;
    /* A surface of the glass over a fixed part of the screen, as its levels
     * (two pixels a byte): computed once, then only looked up, so that a frame
     * of the glide costs little. It lives in the Home app, never in a global:
     * the games are linked for the RAM after the userland's variables. */
   public:
    constexpr static KDColor k_grays[16] = {
        KDGlass::Gray(0),  KDGlass::Gray(1),  KDGlass::Gray(2),
        KDGlass::Gray(3),  KDGlass::Gray(4),  KDGlass::Gray(5),
        KDGlass::Gray(6),  KDGlass::Gray(7),  KDGlass::Gray(8),
        KDGlass::Gray(9),  KDGlass::Gray(10), KDGlass::Gray(11),
        KDGlass::Gray(12), KDGlass::Gray(13), KDGlass::Gray(14),
        KDGlass::Gray(15)};

   private:
    template <int W, int H>
    struct Levels {
      uint8_t levels[W * H / 2];
      uint16_t surface = 0;  // what they hold: none yet
      KDPoint origin = KDPointZero;
      void prepare(KDColor s, KDPoint o);
      int index(int x, int y) const {
        return (y - origin.y()) * W + x - origin.x();
      }
      int level(int x, int y) const {
        int i = index(x, y);
        return levels[i >> 1] >> (i & 1) * 4 & 15;
      }
      KDColor at(int x, int y) const { return k_grays[level(x, y)]; }
    };
    // The wallpaper of the band and its row of [rect], from the levels
    void fillWall(KDContext* ctx, KDRect rect) const;
    mutable Levels<320, 84> m_bandWall;
    mutable Levels<304, 36> m_dockGlass;
    // The raised pane of the dock, where it can go
    mutable Levels<304, 32> m_dockRaised;
    // That pane, inside its ring, [inner], its part in [slot] of [buffer]
    void drawRaised(KDContext* cell, KDColor* buffer, KDRect slot,
                    KDRect inner) const;
    // The dock as last drawn: a glide that does not scroll it redraws less
    mutable float m_dockFirst = -1.f, m_dockHighlight = -1.f;
    // What the apps of the band covered in the last frame, -1: unknown
    constexpr static int k_bandApps = 6;  // carousel - 2 to carousel + 2, rounded out
    struct Box {
      KDCoordinate x, y, width, height;
    };
    mutable Box m_bandBoxes[k_bandApps] = {};
    mutable int m_bandBoxCount = -1;
    Controller* m_controller;
    mutable Escher::TransparentThemedImageView m_icon;
    mutable Escher::Image m_image;
    int m_firstRow;
    mutable HalfIcon m_halfIcons[k_halfIcons];

    mutable uint32_t m_iconClock = 0;
    // What decodeIcon left in the scratch buffer: colors and transparencies,
    // or the icon drawn over black and over white
    mutable bool m_decodedAsRenders = false;

    uint32_t m_phase;
    int m_amplitude;
    // The glide: where it starts (positions), where it is now
    float m_from[3];  // carousel, first app of the dock, raised slot
    float m_now[3];
    bool m_gliding;
    mutable bool m_nameDirty;
  };
  constexpr static uint32_t k_glideDuration = 190;
  constexpr static uint32_t k_glideRepeatDuration = 80;
  void playGlide();
  constexpr static uint32_t k_idleDuration = 12000;
  constexpr static uint32_t k_idleSettle = 1200;
  uint64_t m_lastKey = Ion::Timing::millis();  // it floats on opening
  int selectedPosition() const;
  void selectPosition(int position);
  bool handleGlassEvent(Ion::Events::Event event);
  const char* nameAtPosition(int position) const;
  void setIconAtPosition(int position, Escher::TransparentThemedImageView* view,
                         Escher::Image* image) const;

  ContentView m_view;
  GlassView m_glassView;
  AppCell m_reusableCells[k_numberOfReusableCells];
  MenuController m_menu;
  Escher::StackViewController::Default m_menuStack;
  Layout m_layout;
  Layout m_layoutBeforeMove;
  bool m_moving;
  bool m_reloadAfterMove;
  bool m_animateCard;
  bool m_animateScroll;
  KDPoint m_scrollStart;
  // How long a frame takes to draw, in quarters of ms, averaged
  uint32_t m_drawTime = 0;
};

}  // namespace Home
