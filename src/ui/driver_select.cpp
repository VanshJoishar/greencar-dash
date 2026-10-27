#include "ui/driver_select.h"
#include "board/display.h"
#include "config.h"
#include "logging/sd_logger.h"
#include "settings/settings.h"
#include "settings/wifi_link.h"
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
constexpr int LIST_Y = 60;
int ROW_H = 44, LIST_PITCH = 48;                  // 7 rows fit at 48 px; 8 rows use 43 px
constexpr int WIFI_ROW_Y = 410, WIFI_ROW_H = 32, WIFI_ROW_W = 380;   // last row of the list
constexpr int TEST_Y = 150, TEST_PITCH = 64;      // record sub-menu: 3 rows
constexpr int WIFI_OPT_Y = 296, WIFI_OPT_PITCH = 64;   // Wi-Fi screen: ON/OFF, BACK
constexpr int HINT_Y = 452;
constexpr uint32_t CONFIRM_SHOW_MS = 4000;        // driver photo + name screen before the dash
constexpr int PHOTO_CX = 400, PHOTO_CY = 128;     // centre of the round headshot

enum class Screen : uint8_t { DRIVERS, TEST, WIFI, CONFIRMED, DONE };
Screen screen = Screen::DONE;
bool midSession = false;   // opened from the dash: timeout/engine start = back, unchanged
int sel = 0;               // chosen driver
int cursor = 0;            // highlighted list row; driverCount = the Wi-Fi row
int testSel = REC;
int wifiSel = 0;           // 0 = turn on/off, 1 = back
bool wifiFailed = false;
WifiState shownWifi = WifiState::OFF;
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

// The Wi-Fi row under the driver names: smaller, and shows whether Wi-Fi is on.
void drawWifiRow(bool selected) {
  shownWifi = wifi_link_state();
  const char *word = shownWifi == WifiState::CONNECTED ? "LAPTOP CONNECTED"
                     : shownWifi == WifiState::WAITING ? "ON" : "OFF";
  char b[40];
  snprintf(b, sizeof(b), "WI-FI: %s", word);
  const int x = 400 - WIFI_ROW_W / 2;
  gfx->fillRect(x - 2, WIFI_ROW_Y - 2, WIFI_ROW_W + 4, WIFI_ROW_H + 4, col::BG);
  if (selected) {
    gfx->fillRoundRect(x, WIFI_ROW_Y, WIFI_ROW_W, WIFI_ROW_H, 8, col::PANEL);
    gfx->drawRoundRect(x, WIFI_ROW_Y, WIFI_ROW_W, WIFI_ROW_H, 8, col::ACCENT);
    gfx->drawRoundRect(x + 1, WIFI_ROW_Y + 1, WIFI_ROW_W - 2, WIFI_ROW_H - 2, 7, col::ACCENT);
  } else {
    gfx->drawRoundRect(x, WIFI_ROW_Y, WIFI_ROW_W, WIFI_ROW_H, 8, col::PANEL_EDGE);
  }
  const uint16_t c = selected ? col::FG
                     : shownWifi == WifiState::CONNECTED ? col::STATUS_GREEN
                     : shownWifi == WifiState::WAITING ? col::ACCENT : col::MUTED;
  const font_assets::Font &f = font_assets::LABEL;
  txt::center(400, WIFI_ROW_Y + (WIFI_ROW_H - f.height) / 2 + 1, b, f, c);
  display_mark_dirty();
}

void drawListRow(int i, bool selected) {
  if (i == driverCount) drawWifiRow(selected);
  else drawRow(LIST_Y + i * LIST_PITCH, driverAt(i), selected, driverColor(i));
}

void drawHints() {
  gfx->fillRect(0, HINT_Y - 4, 800, 480 - HINT_Y + 4, col::BG);
  txt::draw(24, HINT_Y, "TAP: NEXT    HOLD: SELECT", font_assets::SMALL, col::MUTED);
  shownSeconds = -1;
}

// "AUTO-SELECT IN 12 S" (bottom right), redrawn once a second in one off-screen pass.
void drawCountdown(uint32_t now) {
  const uint32_t timeout = (uint32_t)cfg().driverTimeoutS * 1000;
  const uint32_t used = now - lastInputMs;
  const uint32_t left = used < timeout ? timeout - used : 0;
  const int secs = (int)((left + 999) / 1000);
  if (secs == shownSeconds) return;
  shownSeconds = secs;
  char b[40];
  snprintf(b, sizeof(b), midSession ? "BACK TO DASH IN %d S" : "AUTO-SELECT IN %d S", secs);
  constexpr int W = 340;
  if (!txt::canvasBegin(W, font_assets::SMALL.height, col::BG)) return;
  txt::canvasText(W - txt::width(b, font_assets::SMALL), 0, b, font_assets::SMALL, col::SOFT);
  txt::canvasBlit(776 - W, HINT_Y);
}

void drawDriverScreen() {
  ROW_H = driverCount <= 7 ? 44 : 41;
  LIST_PITCH = driverCount <= 7 ? 48 : 43;
  gfx->fillScreen(col::BG);
  txt::center(400, 12, midSession ? "CHANGE DRIVER" : "WHO'S DRIVING?", font_assets::MENU, col::FG);
  for (int i = 0; i <= driverCount; i++) drawListRow(i, i == cursor);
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

// ---- Wi-Fi screen ----
// Network name and password in the board's built-in font: it has lower case, and both
// are case sensitive.
void plainText(int y, const char *s, int size) {
  gfx->setTextWrap(false);
  gfx->setTextSize(size);
  gfx->setTextColor(col::FG, col::PANEL);
  gfx->setCursor(400 - (int)strlen(s) * 6 * size / 2, y);
  gfx->print(s);
  gfx->setTextSize(1);
}

void drawWifiStatus() {
  shownWifi = wifi_link_state();
  const char *s = "WI-FI IS OFF";
  uint16_t c = col::MUTED;
  if (shownWifi == WifiState::WAITING) { s = "ON - WAITING FOR THE LAPTOP"; c = col::AMBER_EDGE; }
  else if (shownWifi == WifiState::CONNECTED) { s = "LAPTOP CONNECTED"; c = col::STATUS_GREEN; }
  else if (wifiFailed) { s = "COULD NOT START WI-FI"; c = col::RED_EDGE; }
  gfx->fillRect(0, 70, 800, 34, col::BG);
  txt::center(400, 76, s, font_assets::LABEL, c);
  ROW_H = 44;
  drawRow(WIFI_OPT_Y, shownWifi == WifiState::OFF ? "TURN ON" : "TURN OFF", wifiSel == 0, col::MUTED);
  display_mark_dirty();
}

void drawWifiScreen() {
  gfx->fillScreen(col::BG);
  txt::center(400, 16, "WI-FI SETTINGS LINK", font_assets::MENU, col::FG);
  gfx->fillRoundRect(120, 116, 560, 156, 12, col::PANEL);
  plainText(136, "Network:  " WIFI_SSID, 3);
  plainText(178, "Password: " WIFI_PASSWORD, 3);
  plainText(230, "Laptop app: pick Wi-Fi, press Connect", 2);
  ROW_H = 44;
  drawRow(WIFI_OPT_Y + WIFI_OPT_PITCH, "BACK", wifiSel == 1, col::MUTED);
  char b[64];
  snprintf(b, sizeof(b), "TURNS OFF AFTER %d MIN WITHOUT THE LAPTOP OR AT ENGINE START",
           (int)(WIFI_IDLE_OFF_MS / 60000));
  txt::center(400, 424, b, font_assets::SMALL, col::SOFT);
  drawHints();
  drawWifiStatus();
}

void moveWifi(int to) {
  wifiSel = (to + 2) % 2;
  drawWifiStatus();   // redraws the ON/OFF row
  drawRow(WIFI_OPT_Y + WIFI_OPT_PITCH, "BACK", wifiSel == 1, col::MUTED);
}

void confirmWifi(uint32_t now) {
  lastInputMs = now;
  if (wifiSel == 1) {
    screen = Screen::DRIVERS;
    drawDriverScreen();
    return;
  }
  if (wifi_link_state() == WifiState::OFF) {
    gfx->fillRect(0, 70, 800, 34, col::BG);
    txt::center(400, 76, "STARTING WI-FI...", font_assets::LABEL, col::AMBER_EDGE);
    display_mark_dirty();
    display_flush_if_dirty();
    wifiFailed = !wifi_link_start();   // takes a moment
  } else {
    wifi_link_stop();
    wifiFailed = false;
  }
  drawWifiStatus();
}

// ---- Confirmation ----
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

void moveCursor(int to) {
  const int old = cursor;
  cursor = (to + driverCount + 1) % (driverCount + 1);
  drawListRow(old, false);
  drawListRow(cursor, true);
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

// Driver list: open the Wi-Fi screen, or take the name and ask whether to record.
void confirmCursor(uint32_t now, bool engineRunning) {
  lastInputMs = now;
  if (cursor == driverCount) {
    screen = Screen::WIFI;
    wifiSel = 0;
    wifiFailed = false;
    drawWifiScreen();
    return;
  }
  sel = cursor;
  if (!engineRunning) {
    screen = Screen::TEST;
    testSel = REC;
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

// No input for a while, or the engine started. At boot: take the highlighted driver
// (recording) so the dash never stays blocked. Mid-session: back to the dash with the
// same driver and log files. Returns true when the menu is closed.
bool autoLeave(uint32_t now) {
  if (midSession) {
    screen = Screen::DONE;
    return true;
  }
  if (cursor < driverCount) sel = cursor;
  record = true;
  finish(now);
  return false;
}

int hitRow(int ty, int y0, int pitch, int count) {
  for (int i = 0; i < count; i++)
    if (ty >= y0 + i * pitch && ty < y0 + i * pitch + pitch - 4) return i;
  return -1;
}

int hitList(int tx, int ty) {
  if (ty >= WIFI_ROW_Y - 4 && ty < WIFI_ROW_Y + WIFI_ROW_H + 4 && tx >= ROW_X && tx < ROW_X + ROW_W)
    return driverCount;
  return hitRow(ty, LIST_Y, LIST_PITCH, driverCount);
}
}  // namespace

void driver_select_begin(uint32_t now, bool mid) {
  midSession = mid;
  driverCount = settings_driver_count();
  if (driverCount < 1) driverCount = 1;
  if (driverCount > MAX_DRIVERS) driverCount = MAX_DRIVERS;
  // Start on whoever drove last (mid-session: the current driver).
  Preferences p;
  p.begin("driver", true);
  const String last = p.getString("lastName", "");
  p.end();
  sel = 0;
  for (int i = 0; i < driverCount; i++)
    if (last.equalsIgnoreCase(driverAt(i))) sel = i;
  cursor = sel;
  screen = Screen::DRIVERS;
  lastInputMs = now;
  drawDriverScreen();
  drawCountdown(now);
  display_flush_if_dirty();
}

bool driver_select_active() { return screen != Screen::DONE; }

const char *driver_name() { return driverAt(sel); }

void driver_select_redraw() {
  switch (screen) {
    case Screen::DRIVERS: drawDriverScreen(); break;
    case Screen::TEST: drawTestScreen(); break;
    case Screen::WIFI: drawWifiScreen(); break;
    case Screen::CONFIRMED: drawConfirmed(); break;
    case Screen::DONE: return;
  }
  display_flush_if_dirty();
}

bool driver_select_update(ButtonEvent btn, bool tapped, int tx, int ty, bool engineRunning,
                          uint32_t now) {
  const bool timedOut = now - lastInputMs >= (uint32_t)cfg().driverTimeoutS * 1000;
  switch (screen) {
    case Screen::DRIVERS: {
      const int hit = tapped ? hitList(tx, ty) : -1;
      if (hit >= 0) { moveCursor(hit); confirmCursor(now, engineRunning); break; }
      if (btn == ButtonEvent::SHORT_PRESS) { moveCursor(cursor + 1); lastInputMs = now; }
      else if (btn == ButtonEvent::LONG_PRESS) confirmCursor(now, engineRunning);
      else if (btn == ButtonEvent::PRESSED) lastInputMs = now;   // holding counts as activity
      else if (engineRunning || timedOut) {
        if (autoLeave(now)) return true;
        break;
      }
      if (screen == Screen::DRIVERS) {
        if (wifi_link_state() != shownWifi) drawWifiRow(cursor == driverCount);
        drawCountdown(now);
      }
      break;
    }
    case Screen::TEST: {
      const int hit = tapped ? hitRow(ty, TEST_Y, TEST_PITCH, TEST_COUNT) : -1;
      if (hit >= 0) { moveTest(hit); confirmTest(now); break; }
      if (btn == ButtonEvent::SHORT_PRESS) { moveTest(testSel + 1); lastInputMs = now; }
      else if (btn == ButtonEvent::LONG_PRESS) confirmTest(now);
      else if (btn == ButtonEvent::PRESSED) lastInputMs = now;
      else if (engineRunning || timedOut) {
        if (testSel == BACK) testSel = REC;
        confirmTest(now);
        break;
      }
      if (screen == Screen::TEST) drawCountdown(now);
      break;
    }
    case Screen::WIFI: {
      // No timeout here (the laptop may take a while); the engine starting still leaves.
      if (engineRunning) {
        if (autoLeave(now)) return true;
        break;
      }
      const int hit = tapped ? hitRow(ty, WIFI_OPT_Y, WIFI_OPT_PITCH, 2) : -1;
      if (hit >= 0) { moveWifi(hit); confirmWifi(now); }
      else if (btn == ButtonEvent::SHORT_PRESS) moveWifi(wifiSel + 1);
      else if (btn == ButtonEvent::LONG_PRESS) confirmWifi(now);
      if (screen == Screen::WIFI && wifi_link_state() != shownWifi) drawWifiStatus();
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
