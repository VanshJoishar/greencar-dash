#pragma once
#include <Arduino.h>

// ============================================================================
//  GreenCar Dash - configuration.  Edit this file first.
// ============================================================================

#ifndef USE_SIM_DATA
#define USE_SIM_DATA 0          // set by the dash_sim environment in platformio.ini
#endif

// ---- Screen -----------------------------------------------------------------
#define LCD_PIXEL_CLOCK_HZ 16000000  // 16 MHz; avoid prior 12 MHz color-cycle behavior
#define SCREEN_W        800
#define SCREEN_H        480
#define UI_FRAME_MS     50      // refresh stability trial: 20 FPS cap
// dash_v3 build only (Arduino core 3): LCD bounce buffer size in pixels, x2 buffers in
// internal RAM. 10 lines (8000 px) = 32 KB. Must divide 800x480 evenly.
#define LCD_BOUNCE_BUFFER_PX (SCREEN_W * 10)

// ---- Board pins: Waveshare ESP32-S3-Touch-LCD-4.3(B) -----------------------
// Verify against the Waveshare schematic if something does not work.
#define I2C_SDA_PIN     8
#define I2C_SCL_PIN     9
#define TOUCH_INT_PIN   4

// CH422G IO-expander output bit numbers (backlight, resets ... live on it)
#define EXIO_TP_RST     1
#define EXIO_LCD_BL     2
#define EXIO_LCD_RST    3
#define EXIO_SD_CS      4
#define EXIO_USB_SEL    5
#define USB_SEL_HIGH    0       // 1 = route GPIO19/20 to CAN instead of USB (plain 4.3 only)

// ---- CAN --------------------------------------------------------------------
#define CAN_TX_PIN      15      // community-verified for the 4.3B; check Waveshare's TWAI example
#define CAN_RX_PIN      16
#define CAN_BITRATE_KBPS 500    // must match TunerStudio (CAN Parameters)
#define MS_BASE_ID      1512    // MegaSquirt broadcast base ID, check in TunerStudio
#define ECU_TIMEOUT_MS  1000    // no ECU frame for this long -> "NO ECU DATA"
#define TEMP_FROM_FAHRENHEIT 1  // MegaSquirt broadcasts temperatures in degF x10

// ---- Engine limits (Ninja 650 defaults, tune to your engine) ---------------
#define RPM_BAR_MAX         12000
#define RPM_SHIFT_WARN      9500    // bar segments above this turn accent colour
#define RPM_SHIFT_FLASH     10500   // whole bar flashes above this
#define RPM_DISPLAY_STEP    10      // big number rounds to this many rpm
#define DASH_V2            1       // channel alarms now live in src/ui/limits.h

// ---- Read-only local Wi-Fi telemetry ----
// Set 0 to disable Wi-Fi for an A/B test without deleting source files.
#ifndef ENABLE_WIFI_TELEMETRY
#define ENABLE_WIFI_TELEMETRY 0   // disabled: Wi-Fi radio never starts and the code is not compiled in
#endif
// Starts a few seconds after the 3-second boot logo and first dashboard frame.
#define WIFI_AP_START_DELAY_MS 7000

// ---- Flicker A/B tests ----
// How often the serial status block prints. 0 = never (quietest for the car).
#define STATUS_PRINT_MS 0       // off on the car (it caused screen tears); set e.g. 10000 for bench debugging
// 1 = poll the DI0 page button (briefly releases CH422G pins every 50 ms). 0 = off.
#define ENABLE_PAGE_BUTTON 1

// ---- Easter-egg menu (DI0 button, engine off only) ----
#define SECRET_LONG_PRESS_MS 5000   // hold DI0 this long on the dash to open the menu
#define EGG_LONG_PRESS_MS    1500   // inside the menu/game: hold this long to play or exit
#define SECRET_MAX_RPM       500    // only allowed below this RPM; auto-closes at or above it

// ---- SD-card session logging (src/logging/sd_logger.h) ----
#define ENABLE_SD_LOG   1           // 0 = never touch the SD card
#define SD_LOG_ROW_MS   50          // decoded-channel CSV row rate (20 rows/s; laptop app can change it)
#define SD_FLUSH_MS     2000        // push buffered data to the card this often (max loss on power cut)
#define SD_RETRY_MS     5000        // how often to look for a card when none is mounted
#define SD_SPI_HZ       10000000    // 10 MHz SPI; lower to 4000000 if a card is unreliable

// ---- Driver select at boot (names: src/ui/driver_select.cpp) ----
#define DRIVER_LONG_PRESS_MS     1000    // hold DI0 this long to confirm a name
#define DRIVER_SELECT_TIMEOUT_MS 20000   // no input this long -> highlighted name is used
// Driver menu during a session (engine off): tap, tap, tap, then hold (driver-menu hold time).
// Each tap must follow the last within this many ms. Pages still flip with the taps; the
// dash returns to the page it was on before the first tap.
#define DRIVER_COMBO_GAP_MS      900

// ---- Wi-Fi settings link (turned on from the driver menu, src/settings/wifi_link.h) ----
// The dash makes its own network; the laptop app joins it and connects to 192.168.4.1.
#define WIFI_SSID          "GreenCar-Dash"
#define WIFI_PASSWORD      "GreenCar-Dash"   // WPA2: 8 to 63 characters
#define WIFI_TCP_PORT      3333
#define WIFI_IDLE_OFF_MS   600000            // turns itself off after 10 min without the laptop

// ---- Display units (the laptop app can switch this) ----
// 1 = US (F, psi, gal), 0 = metric (C, kPa, L). Alarms and SD logs always stay metric.
#define DISPLAY_UNITS_US 1

// ---- Fuel used estimate (page 3, src/ecu/fuel.h) ----
// From the team tune (MS2/Extra 3.4.2, read 2026-10-22). If the tune changes, update these.
//   Required Fuel 7.6 ms, 649 cc twin, AFR 14.7 -> 287 cc/min injectors (27.3 lb/hr);
//   matches the 287 cc "staged primary size" also stored in the tune.
#define INJECTOR_FLOW_CC_MIN  287.0f  // one injector's flow (cc/min; lb/hr x 10.5)
#define INJECTOR_DEAD_TIME_MS 0.9f    // tune: injOpen, injector opening time at 13.2 V
#define INJECTOR_BATT_CORR    0.2f    // tune: battFac, ms per volt below 13.2 V (0 = off)
#define INJECTORS_BANK1       1       // tune: 2 injectors, Simultaneous: same PW on both
#define INJECTORS_BANK2       1       // outputs, so 1+1 and 2+0 give the same result
// How many times EACH injector fires per engine cycle (720 deg).
// Tune: 2 squirts per cycle, Simultaneous, untimed (not sequential) -> 2.
#define INJ_PULSES_PER_CYCLE  2.0f
// Calibration: after a run, refill the tank and set this to (litres added / litres shown).
#define FUEL_CAL_FACTOR       1.00f
// Tank capacity in litres for FUEL LEFT / TIME LEFT, assuming a full tank at power-on.
// 0 = unknown: those two tiles show "--".
#define FUEL_TANK_L           0.0f
