#include "ui/driver_select.h"
#include "board/display.h"
#include "config.h"
#include "logging/sd_logger.h"
#include "settings/settings.h"
#include "ui/driver_photos_data.h"
#include "ui/font_menu.h"
#include "ui/theme.h"
#include "ui/widgets/text.h"
#include <Arduino.h>
#include <Preferences.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace {
// Driver names come from the settings (laptop app, Drivers tab); up to MAX_DRIVERS.
// A driver called "Test" is shown in amber.
int driverCount = 1;
const char *driverAt(int i) { return settings_driver(i); }
bool isTest(int i) { return strcasecmp(driverAt(i), "test") == 0; }

const char *const TEST_OPTIONS[] = {"RECORD", "DON'T RECORD", "BACK"};
constexpr int TEST_COUNT = 3;
enum TestOption { REC = 0, NO_REC = 1, BACK = 2 };

// ---- Layout ----
constexpr int ROW_X = 170, ROW_W = 460;
constexpr int LIST_Y = 66;
int ROW_H = 44, LIST_PITCH = 48;                  // 7 rows fit at 48 px; 8 rows use 43 px
constexpr int TEST_Y = 150, TEST_PITCH = 64;      // test sub-menu: 3 rows
constexpr uint32_t CONFIRM_SHOW_MS = 4000;        // driver photo + name screen before the dash
constexpr int PHOTO_CX = 400, PHOTO_CY = 128;     // centre of the round headshot

enum class Screen : uint8_t { DRIVERS, TEST, CONFIRMED, DONE };
Screen screen = Screen::DONE;
int sel = 0;
int testSel = REC;
bool record = true;
uint32_t lastInputMs = 0, confirmedAt = 0;
int shownSeconds = -1;

void upper(const char *in, char *out, size_t len) {
  size_t i = 0;
  for (; in[i] && i < len - 1; i++) out[i] = (char)toupper((unsigned char)in[i]);
  out[i] = 0;
}

void drawRow(int y, const char *label, bool selected, uint16_t idleColor) {
  char up[32];
  upper(label, up, sizeof(up));
  const font_assets::Font &f = font_assets::MENU;
  gfx->fillRect(ROW_X - 2, y - 2, ROW_W + 4, ROW_H + 4, col::BG);
  if (selected) {
    gfx->fillRoundRect(ROW_X, y, ROW_W, ROW_H, 10, col::PANEL);
    gfx->drawRoundRect(ROW_X, y, ROW_W, ROW_H, 10, col::ACCENT);
    gfx->drawRoundRect(ROW_X + 1, y + 1, ROW_W - 2, ROW_H - 2, 9, col::ACCENT);
  }
  txt::center(400, y + (ROW_H - f.height) / 2 + 2, up, f, selected ? col::FG : idleColor);
  display_mark_dirty();
}

uint16_t driverColor(int i) { return isTest(i) ? col::AMBER_EDGE : col::MUTED; }

void drawHints() {
  txt::center(400, 418, "TAP: NEXT        HOLD: SELECT", font_assets::SMALL, col::MUTED);
  shownSeconds = -1;
}

// "AUTO-SELECT IN 12 S", redrawn once a second in one off-screen pass.
void drawCountdown(uint32_t now) {
  const uint32_t timeout = (uint32_t)cfg().driverTimeoutS * 1000;
  const uint32_t used = now - lastInputMs;
  const uint32_t left = used < timeout ? timeout - used : 0;
  const int secs = (int)((left + 999) / 1000);
  if (secs == shownSeconds) return;
  shownSeconds = secs;
  char b[40];
  snprintf(b, sizeof(b), "AUTO-SELECT IN %d S", secs);
  if (!txt::canvasBegin(400, font_assets::SMALL.height, col::BG)) return;
  txt::canvasText((400 - txt::width(b, font_assets::SMALL)) / 2, 0, b, font_assets::SMALL, col::SOFT);
  txt::canvasBlit(200, 446);
}

void drawDriverScreen() {
  ROW_H = driverCount <= 7 ? 44 : 41;
  LIST_PITCH = driverCount <= 7 ? 48 : 43;
  gfx->fillScreen(col::BG);
  txt::center(400, 16, "WHO'S DRIVING?", font_assets::MENU, col::FG);
  for (int i = 0; i < driverCount; i++)
    drawRow(LIST_Y + i * LIST_PITCH, driverAt(i), i == sel, driverColor(i));
  drawHints();
}

// "Save this run?" screen, shown after any driver is picked. Titled with the driver.
void drawTestScreen() {
  char up[32];
  upper(driverAt(sel), up, sizeof(up));
  gfx->fillScreen(col::BG);
  txt::center(400, 30, up, font_assets::MENU, isTest(sel) ? col::AMBER_EDGE : col::FG);
  txt::center(400, 90, "SAVE THIS RUN TO THE SD CARD?", font_assets::LABEL, col::MUTED);
  ROW_H = 44;
  for (int i = 0; i < TEST_COUNT; i++)
    drawRow(TEST_Y + i * TEST_PITCH, TEST_OPTIONS[i], i == testSel, col::MUTED);
  drawHints();
}

// Photo lookup key: lowercase letters and digits only (same rule as
// tools/build_driver_photos.py), so "Vansh Joishar" matches Vansh_Joishar.jpg.
void photoKey(const char *in, char *out, size_t len) {
  size_t n = 0;
  for (; *in && n < len - 1; in++)
    if (isalnum((unsigned char)*in)) out[n++] = (char)tolower((unsigned char)*in);
  out[n] = 0;
}

const uint16_t *photoFor(const char *name) {
  char k[32];
  photoKey(name, k, sizeof(k));
  for (int i = 0; i < driver_photos::COUNT; i++)
    if (strcmp(driver_photos::ENTRIES[i].key, k) == 0) return driver_photos::ENTRIES[i].data;
  return nullptr;
}

// Round headshot, or the driver's initials in a circle when there is no photo.
void drawHeadshot(const char *name, uint16_t ring) {
  constexpr int R = driver_photos::SIZE / 2;
  const uint16_t *photo = photoFor(name);
  if (photo) {
    gfx->draw16bitRGBBitmap(PHOTO_CX - R, PHOTO_CY - R, const_cast<uint16_t *>(photo),
                            driver_photos::SIZE, driver_photos::SIZE);
  } else {
    gfx->fillCircle(PHOTO_CX, PHOTO_CY, R, col::PANEL);
    char ini[3] = {0, 0, 0};
    bool start = true;
    int n = 0;
    for (const char *c = name; *c && n < 2; c++) {
      if (*c == ' ') { start = true; continue; }
      if (start && isalnum((unsigned char)*c)) ini[n++] = (char)toupper((unsigned char)*c);
      start = false;
    }
    const font_assets::Font &f = font_assets::MENU;
    txt::center(PHOTO_CX, PHOTO_CY - f.height / 2, ini, f, col::MUTED);
  }
  for (int t = 0; t < 3; t++) gfx->drawCircle(PHOTO_CX, PHOTO_CY, R + 2 + t, ring);
}

void drawConfirmed() {
  char up[32];
  upper(driverAt(sel), up, sizeof(up));
  const uint16_t nameColor = isTest(sel) ? col::AMBER_EDGE : col::FG;
  const uint16_t statusColor = record ? col::STATUS_GREEN : col::AMBER_EDGE;
  gfx->fillScreen(col::BG);
  drawHeadshot(driverAt(sel), statusColor);
  txt::center(400, 250, "DRIVER", font_assets::LABEL, col::MUTED);
  txt::center(400, 282, up, font_assets::MENU, nameColor);
  txt::center(400, 342, record ? "RECORDING TO SD" : "NOT RECORDING", font_assets::LABEL, statusColor);
  display_mark_dirty();
}

void moveDriver(int to) {
  const int old = sel;
  sel = (to + driverCount) % driverCount;
  drawRow(LIST_Y + old * LIST_PITCH, driverAt(old), false, driverColor(old));
  drawRow(LIST_Y + sel * LIST_PITCH, driverAt(sel), true, driverColor(sel));
}

void moveTest(int to) {
  const int old = testSel;
  testSel = (to + TEST_COUNT) % TEST_COUNT;
  drawRow(TEST_Y + old * TEST_PITCH, TEST_OPTIONS[old], false, col::MUTED);
  drawRow(TEST_Y + testSel * TEST_PITCH, TEST_OPTIONS[testSel], true, col::MUTED);
}

void finish(uint32_t now) {
  Preferences p;
  p.begin("driver", false);
  p.putString("lastName", driverAt(sel));
  p.end();
  sd_logger_set_session(driverAt(sel), record);
  Serial.printf("[DRIVER] %s%s\n", driverAt(sel),
                record ? " (recording)" : " (not recording)");
  screen = Screen::CONFIRMED;
  confirmedAt = now;
  drawConfirmed();
}

// Driver list: confirm the highlighted name, then ask whether to record.
void confirmDriver(uint32_t now, bool engineRunning) {
  if (!engineRunning) {
    screen = Screen::TEST;
    testSel = REC;
    lastInputMs = now;
    drawTestScreen();
    return;
  }
  record = true;
  finish(now);
}

void confirmTest(uint32_t now) {
  if (testSel == BACK) {
    screen = Screen::DRIVERS;
    lastInputMs = now;
    drawDriverScreen();
    return;
  }
  record = testSel == REC;
  finish(now);
}

int hitRow(int ty, int y0, int pitch, int count) {
  for (int i = 0; i < count; i++)
    if (ty >= y0 + i * pitch && ty < y0 + i * pitch + pitch - 4) return i;
  return -1;
}
}  // namespace

void driver_select_begin(uint32_t now) {
  driverCount = settings_driver_count();
  if (driverCount < 1) driverCount = 1;
  if (driverCount > MAX_DRIVERS) driverCount = MAX_DRIVERS;
  // Start on whoever drove last.
  Preferences p;
  p.begin("driver", true);
  const String last = p.getString("lastName", "");
  p.end();
  sel = 0;
  for (int i = 0; i < driverCount; i++)
    if (last.equalsIgnoreCase(driverAt(i))) sel = i;
  screen = Screen::DRIVERS;
  lastInputMs = now;
  drawDriverScreen();
  drawCountdown(now);
  display_flush_if_dirty();
}

bool driver_select_active() { return screen != Screen::DONE; }

const char *driver_name() { return driverAt(sel); }

bool driver_select_update(ButtonEvent btn, bool tapped, int tx, int ty, bool engineRunning,
                          uint32_t now) {
  (void)tx;
  switch (screen) {
    case Screen::DRIVERS: {
      const int hit = tapped ? hitRow(ty, LIST_Y, LIST_PITCH, driverCount) : -1;
      if (hit >= 0) { moveDriver(hit); confirmDriver(now, engineRunning); break; }
      if (btn == ButtonEvent::SHORT_PRESS) { moveDriver(sel + 1); lastInputMs = now; }
      else if (btn == ButtonEvent::LONG_PRESS) confirmDriver(now, engineRunning);
      else if (btn == ButtonEvent::PRESSED) lastInputMs = now;   // holding counts as activity
      else if (engineRunning || now - lastInputMs >= (uint32_t)cfg().driverTimeoutS * 1000) {
        // Never block the dash: take the highlighted name (Test records by default).
        record = true;
        finish(now);
        break;
      }
      if (screen == Screen::DRIVERS) drawCountdown(now);
      break;
    }
    case Screen::TEST: {
      const int hit = tapped ? hitRow(ty, TEST_Y, TEST_PITCH, TEST_COUNT) : -1;
      if (hit >= 0) { moveTest(hit); confirmTest(now); break; }
      if (btn == ButtonEvent::SHORT_PRESS) { moveTest(testSel + 1); lastInputMs = now; }
      else if (btn == ButtonEvent::LONG_PRESS) confirmTest(now);
      else if (btn == ButtonEvent::PRESSED) lastInputMs = now;
      else if (engineRunning || now - lastInputMs >= (uint32_t)cfg().driverTimeoutS * 1000) {
        if (testSel == BACK) testSel = REC;
        confirmTest(now);
        break;
      }
      if (screen == Screen::TEST) drawCountdown(now);
      break;
    }
    case Screen::CONFIRMED:
      if (engineRunning || now - confirmedAt >= CONFIRM_SHOW_MS) {
        screen = Screen::DONE;
        return true;
      }
      break;
    case Screen::DONE:
      return false;
  }
  display_flush_if_dirty();
  return false;
}
