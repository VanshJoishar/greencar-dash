# GreenCar FSAE Dash

Driver dashboard for the GreenCar FSAE car. A **Waveshare ESP32-S3-Touch-LCD-4.3B** screen
(800×480) reads the **MicroSquirt (MS2/Extra 3.4)** ECU over CAN, shows the data to the driver,
warns about problems and logs everything to an SD card. A Windows app (**GreenCarDash.exe**)
changes its settings and updates its software over USB or Wi-Fi.

This file is the complete guide: how to drive with it, how to use the laptop app, and how
to change and install the code. Firmware version described here: **2.3**.

**Contents**
1. [Quick start](#1-quick-start)
2. [Using the dash in the car](#2-using-the-dash-in-the-car)
3. [The driver menu](#3-the-driver-menu)
4. [Warnings](#4-warnings)
5. [SD card logs](#5-sd-card-logs)
6. [The laptop app (GreenCarDash.exe)](#6-the-laptop-app-greencardashexe)
7. [Wi-Fi: no cable needed](#7-wi-fi-no-cable-needed)
8. [Settings vs firmware: what is the difference?](#8-settings-vs-firmware-what-is-the-difference)
9. [Changing the code](#9-changing-the-code)
10. [Installing firmware](#10-installing-firmware)
11. [Hidden menu (easter eggs)](#11-hidden-menu-easter-eggs)
12. [Hardware and ECU setup](#12-hardware-and-ecu-setup)
13. [Troubleshooting](#13-troubleshooting)
14. [For developers](#14-for-developers)

---

## 1. Quick start

**In the car**
1. Power on. The logo shows for 3 seconds, then **WHO'S DRIVING?**
2. Tap the button to move down the list, **hold it (1 s)** to pick your name.
3. Pick **RECORD** (log to SD) or **DON'T RECORD**. Your photo shows, then the dash starts.
4. Tap the button to change page. That's it.

**On the laptop (change settings)**
1. Open **GreenCar Dash Settings** from the desktop.
2. Connect with a USB-C cable (pick the port marked "likely the dash"), or over Wi-Fi
   (see [section 7](#7-wi-fi-no-cable-needed)). Press **Connect**.
3. Change values, press **Save to dash**. Done; they apply right away.

---

## 2. Using the dash in the car

### Controls

| Action | What it does |
|---|---|
| **Tap the button** (DI0) | Next page |
| **Touch the right half** of the screen | Next page |
| **Touch the left half** of the screen | Previous page |
| **Tap, tap, tap, hold** (engine off) | Open the [driver menu](#3-the-driver-menu) (change driver, Wi-Fi) |
| **Hold the button 5 s** (engine off) | Open the [hidden menu](#11-hidden-menu-easter-eggs) |

"Engine off" means below 500 rpm. The menus can't be opened while the engine runs, and
they close by themselves if it starts.

### Pages

The dots at the bottom show which page you are on.

| Page | Shows |
|---|---|
| **RACE** | Big RPM number and shift-light bar, throttle, manifold pressure, coolant, AFR, battery, intake temp |
| **ENGINE** | Coolant, intake, battery, barometer, manifold pressure, AFR, ignition advance, injector pulse width |
| **FUEL** | Fuel used, flow now, average flow, injector duty, fuel left, time left, run time, peak duty |
| **DIAG** | CAN bus health: ECU link, message rate and counts, errors, screen frame rate, last bytes of every CAN ID |

**Shift lights** (RACE page): the bar fills with RPM, changes colour above the *shift
warning* RPM and the whole bar flashes above the *shift now* RPM. Both are settings.

**Fuel** is estimated from the injector pulse width (there is no fuel-flow sensor). "Fuel
left" and "time left" need the tank size set in the app and assume a full tank at power-on.

### Footer (bottom row)

| Shows | Meaning |
|---|---|
| Green dot, **ECU ONLINE** | Data is arriving from the MicroSquirt |
| Red dot, **NO ECU DATA** | Nothing from the ECU for 1 s (see [troubleshooting](#13-troubleshooting)) |
| **WARNING** / flashing **CRITICAL ALERT** | A value is outside its limits ([section 4](#4-warnings)) |
| Red dot, **SD REC** | Logging to the SD card |
| **SD READY** | Card found, waiting for ECU data to start logging |
| **SD OFF** | Driver chose DON'T RECORD |
| **SD ERROR** | Card problem (reinsert it, or format FAT32) |
| nothing | No SD card |
| **WIFI** (grey / green) | Wi-Fi is on, waiting for the laptop / laptop connected |

---

## 3. The driver menu

Opens at every power-on, and **mid-session** with **tap, tap, tap, hold** (engine off). The
taps must be quick (less than about 0.9 s apart); the hold is 1 s. The taps flip pages as
usual, but the dash returns to the page you were on.

| Control | Action |
|---|---|
| Tap the button | Move the highlight down |
| Hold the button (1 s) | Select |
| Touch a row | Select it directly |

1. Pick a name, then **RECORD**, **DON'T RECORD** or **BACK**.
2. The driver's photo shows for 4 s with "RECORDING TO SD" or "NOT RECORDING".

- **At power-on**, if nobody touches anything for 20 s, the highlighted driver is used and
  recording is on, so the dash never gets stuck in the menu.
- **Mid-session** (title **CHANGE DRIVER**): picking a driver closes the current log files and
  starts new ones under the new name. If nobody touches anything, or the engine starts, it
  goes back to the dash with no change ("BACK TO DASH IN N S").
- The last row is **WI-FI**: see [section 7](#7-wi-fi-no-cable-needed).

Driver names are changed in the laptop app (Drivers tab). Photos are built into the
firmware ([section 14](#14-for-developers)).

---

## 4. Warnings

Each channel has four limits: **warn low, warn high, critical low, critical high**, plus a
**hysteresis** (how far back it must come before the warning clears, so it doesn't flicker).

- **Warning**: the tile turns amber and the footer says WARNING.
- **Critical**: the tile turns red and the footer flashes CRITICAL ALERT.

Turned on by default: RPM, coolant, battery, intake temp, injector duty, fuel left, time
left, and the CAN error counters on the DIAG page. The others (AFR, MAP, TPS, advance...) are
off because their normal range depends on load; turn them on in the app if you want them.

The default numbers are starting points, **not validated limits for the engine**. Set your
own in the app (**Warning limits** tab). Alarms always work in metric internally; the units
setting only changes what is shown.

---

## 5. SD card logs

- Use a **FAT32** microSD card in the board's slot. It can be inserted at any time.
- Logging starts when ECU data arrives (and the driver chose RECORD).
- Files go in **/logs** on the card, two per session:
  - `S0007_2026-10-22_1430_Vansh_Joishar_data.csv`: every channel, 20 rows per second
    (the rate is a setting). Blank cell = no fresh data.
  - `S0007_2026-10-22_1430_Vansh_Joishar_can.csv`: every raw CAN frame with its decoded values.
- `S0007` counts up each session. The date and time come from the dash clock; set it with
  **Set dash clock to laptop time** in the app.
- Data is written to the card every 2 s, so a power cut loses at most 2 s.
- Changing driver mid-session starts a new pair of files.

---

## 6. The laptop app (GreenCarDash.exe)

Open it from the desktop shortcut **GreenCar Dash Settings** (it opens filling the screen), or download `GreenCarDash.exe`
from the GitHub **Releases** page. First launch: if Windows says "Windows protected your PC"
(the exe is unsigned), click **More info → Run anyway**.

### Connecting

- **USB**: plug in the USB-C cable (12 V can stay connected). Close the VS Code serial monitor
  first; only one program can use the port. Pick the port marked "likely the dash".
- **Wi-Fi**: pick **Wi-Fi - GreenCar-Dash network**. See [section 7](#7-wi-fi-no-cable-needed).

Press **Connect**. The top bar shows "Connected over USB/Wi-Fi", the firmware version, RPM
and the current driver.

### Tabs (what you can change)

| Tab | Settings |
|---|---|
| **Drivers** | Driver names and order (letters, digits, space, `. - '`) |
| **Shift lights** | RPM bar full scale, shift warning RPM, shift now (flash) RPM |
| **Warning limits** | For each channel: on/off, warn low/high, critical low/high, hysteresis |
| **Fuel** | Injector flow, opening time, battery correction, injectors per output, firings per cycle, calibration factor, tank size |
| **Controls** | Driver menu hold time and auto-select time; hidden menu hold times |
| **Display** | Units: metric (°C, kPa, L) or US (°F, psi, gal) |
| **Logging** | Data CSV row interval |
| **Dash messages** | Text the dash prints (useful for debugging) |

Changed values are highlighted until saved. Hover over a setting for help.

### Buttons

| Button | What it does |
|---|---|
| **Save to dash** | Sends your values. Most apply immediately; driver names show next time the driver menu opens. |
| **Read from dash** | Reloads the values stored on the dash (discards unsaved edits) |
| **Restore defaults** | Loads factory defaults into the window (nothing changes until Save) |
| **Save profile... / Open profile...** | Saves all settings to a `.json` file and loads them back (e.g. track vs dyno setups, or to copy to another dash) |
| **Set dash clock to laptop time** | Fixes the timestamps in the SD logs |
| **Update firmware...** | Wi-Fi only. Installs a firmware file you pick ([section 10](#10-installing-firmware)) |
| **Build and send** | Wi-Fi only. Builds your changed code and installs it ([section 9](#9-changing-the-code)) |

Saving and firmware updates are refused while the engine is running.

---

## 7. Wi-Fi: no cable needed

1. On the dash, engine off: **tap, tap, tap, hold** to open the driver menu.
2. Pick **WI-FI**, then **TURN ON**. The screen shows the network name and password.
3. On the laptop, join the Wi-Fi network **GreenCar-Dash**, password **GreenCar-Dash**
   (case-sensitive). The laptop has no internet while on this network.
4. In the app pick **Wi-Fi - GreenCar-Dash network** and press **Connect**.
5. Pick **BACK** on the dash to return to the driver list; Wi-Fi stays on.

Wi-Fi turns itself **off** after 10 minutes without the laptop, when the engine starts, after
a restart, or with **TURN OFF** in the same menu. The footer shows **WIFI** while it is on
(green when the laptop is connected).

Everything works over Wi-Fi: settings, profiles, clock, and also firmware updates.

---

## 8. Settings vs firmware: what is the difference?

- **Settings** are numbers and names the dash already knows how to use: limits, shift RPM,
  driver names, units, fuel values. Change them in the app with **Save to dash**. They are
  stored on the dash, apply at once and survive power-off and firmware updates.
- **Firmware** is the dash's program: the pages, features, menus, how it reads the ECU.
  Changing what the dash *does* (a new page, a new feature, a bug fix) means changing the
  code and installing new firmware.

Saving settings does **not** change the code files on the laptop or GitHub. The defaults in
the code (`src/config.h`, `src/ui/limits.h`) are only used by a brand-new board or **Restore
defaults**. To keep a copy of your settings, use **Save profile...**.

---

## 9. Changing the code

1. Open the project in **VS Code** (with the PlatformIO extension). Opening
   `GreenCar.code-workspace` shows both build projects.
2. Edit the code (most of it is in `src/`) and **save** (Ctrl+S).
3. Install it on the dash, either:
   - **Without a cable**: connect the app over Wi-Fi and press **Build and send**. The app
     builds the code (1-3 minutes), shows the build output, and if it worked installs it on
     the dash. If the build fails, nothing is sent; look for `error:` in the output.
   - **With USB**: open the **top folder** of the code in VS Code (File > Open Folder). In the
     PlatformIO sidebar, under **dash_v3**, press **General > Upload**. Or in PowerShell, in the
     top folder:
     ```powershell
     & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e dash_v3 -t upload
     ```
     Switching a dash over from another car's firmware (e.g. the Rose3 PE3 code)? Press
     **Platform > Erase Flash** under dash_v3 first, so it starts on clean GreenCar settings.
4. The dash restarts with the new code and keeps its settings.

Where things are: pages `src/ui/pages/`, limits `src/ui/limits.h`, defaults and pins
`src/config.h`, driver menu `src/ui/driver_select.cpp`, CAN decoding `src/ecu/`, SD logging
`src/logging/`, the app `desktop/`.

**Bench testing without an engine**: the `dash_v3_sim` environment fakes engine data, so
you can check pages and warnings on the desk (`pio run -e dash_v3_sim -t upload`).

---

## 10. Installing firmware

| Situation | How |
|---|---|
| You changed the code | **Build and send** (Wi-Fi) or Upload from VS Code (USB): [section 9](#9-changing-the-code) |
| A new release on GitHub | Download `dash-v<version>-update-0x10000.bin` from **Releases**, then app → Wi-Fi → **Update firmware...** |
| Dash runs firmware older than 2.3 | Must be USB once (older firmware has no Wi-Fi) |
| A brand-new board | USB: upload from VS Code, or flash `dash-v<version>-full-new-board-0x0.bin` at address 0x0 |

Wi-Fi updates are safe: the dash checks the whole file before switching to it, so a failed or
interrupted update leaves the old firmware running. The app also refuses the full new-board
image and files that are not GreenCar dash firmware. After an update the dash restarts (about
10 s) with Wi-Fi off.

---

## 11. Hidden menu (easter eggs)

Hold the button for **5 s** with the engine off. **Tap** for the next item, **hold** (1.5 s)
to leave. Items: team photo, John Pork, DANGER TO MANIFOLD, VTEC, an animated GIF, a
DVD-style screensaver and **Bearcat Runner**, a one-button game: hold to start, tap to
jump, hold to stop. The best score is kept. The menu closes if the engine starts.

---

## 12. Hardware and ECU setup

| Item | Detail |
|---|---|
| Display | Waveshare ESP32-S3-Touch-LCD-4.3B, ESP32-S3 N16R8 |
| ECU | MicroSquirt, MS2/Extra 3.4.x |
| CAN | Board CAN terminal (TX GPIO15, RX GPIO16), **500 kbps**. Enable the board's 120 Ω terminator if the dash is at the end of the bus. |
| Button | Normally-open button between the **DI0** and **GND** terminals (leave DI COM unconnected) |
| SD card | Board microSD slot, FAT32 |

**In TunerStudio** (CAN parameters): turn on **Simplified Dash Broadcasting**, base ID
**1512**, CAN speed **500 kbps**. The dash reads IDs 1512-1516.

---

## 13. Troubleshooting

| Problem | Fix |
|---|---|
| **NO ECU DATA** | Check CAN H/L wiring and the terminator; TunerStudio: dash broadcasting on, ID 1512, 500 kbps. The DIAG page shows whether frames and errors are arriving. |
| App: "port busy" / "Access is denied" | Close the VS Code serial monitor or anything else using the port; unplug and replug. |
| App: can't connect over Wi-Fi | Is Wi-Fi on in the dash's driver menu (footer shows WIFI)? Is the laptop on **GreenCar-Dash**? It turns off after 10 min idle or at engine start; turn it on again. |
| App: "No answer from the dash" over USB | The dash runs old firmware; upload `dash_v3` from VS Code once. |
| Save / firmware buttons greyed out | Engine running, not connected, or (firmware) not on Wi-Fi. |
| **SD ERROR** or no SD indicator | Reinsert the card; format it FAT32; try another card. |
| Wrong times in the log files | App → **Set dash clock to laptop time**. |
| Menus won't open | Engine must be off (below 500 rpm). Tap-tap-tap-hold: taps must be quick. |
| Screen flickers with Wi-Fi on | Turn Wi-Fi off from the driver menu. |
| Build fails in Git Bash | Build `dash_v3` from **PowerShell** or VS Code, not Git Bash. |
| Firmware update failed | The old firmware keeps running. Get closer to the dash and try again, or use USB. |

---

## 14. For developers

### Build projects

Open the **top folder** in VS Code; its PlatformIO environments are:

| Environment | Use |
|---|---|
| **`dash_v3`** (default) | The real dash: reads the MicroSquirt over CAN. Arduino core 3 / ESP-IDF 5, with LCD bounce buffers that stop the picture shifting sideways. |
| `dash_v3_sim` | Bench test: fake engine data, CAN off. |

Two other folders build the **same `src/` code**:

| Folder | Environments | Why it exists |
|---|---|---|
| `dash_v3/` | `dash_v3`, `dash_v3_sim` | The same build as the top folder. The laptop app's **Build and send** builds here. |
| `legacy/` | `dash`, `dash_sim` | The old Arduino core 2 build (no bounce buffers). Fallback only. |

The core-2 build lives in its own folder because the two platforms overwrite each other's packages. On
Windows build v3 from **PowerShell** (the platform's tools refuse Git Bash/MSYS). The first v3
build downloads about 1.5 GB into `~/.platformio-core3`. Serial monitor: `pio device monitor -b 115200`.

### The laptop app

Source in `desktop/`: `greencar_config.py` (window), `dash_link.py` (USB/Wi-Fi protocol),
`fake_dash.py` + `test_app.py` (tests without hardware: `.venv\Scripts\python test_app.py`).
Build the exe with `desktop\build_exe.bat` (makes `.venv` the first time). The exe (~42 MB) is
not stored in git; it is attached to each GitHub release. The protocol is documented in
`src/settings/config_link.h`; Wi-Fi uses the same text protocol over TCP port 3333 at
192.168.4.1, plus `$OTA` for firmware updates (`src/settings/wifi_link.cpp`).

### Images

Images are converted to C data by scripts in `tools/` (Python 3 + Pillow). Re-run the one you
need, then rebuild:

| What | Source | Command |
|---|---|---|
| Driver photos | `assets/drivers/First_Last.jpg` (name as in the driver list) | `python tools/build_driver_photos.py` |
| Team photo (menu) | `assets/team_photo.jpeg` | `python tools/convert_secret_image.py assets/team_photo.jpeg` |
| Extra menu photo | any image | `python tools/convert_secret_image.py <img> --blur --name <name>` |
| Menu GIF | `assets/*.gif` | `python tools/build_gif.py assets/flight_reacts.gif` |
| Text screens, game sprite, screensaver logo | `assets/` | `python tools/build_easter_eggs.py` |

Files named `src/ui/*_data.h` are generated: edit the source image, not the header.

### Defaults worth knowing (`src/config.h`)

| Define | Meaning |
|---|---|
| `WIFI_SSID`, `WIFI_PASSWORD` | Wi-Fi name/password (also in `desktop/dash_link.py` for the app's help text) |
| `WIFI_IDLE_OFF_MS` | Wi-Fi turns off after this long without the laptop (10 min) |
| `DRIVER_COMBO_GAP_MS` | Max gap between the taps of tap-tap-tap-hold (900 ms) |
| `SECRET_MAX_RPM` | "Engine off" threshold for menus (500 rpm) |
| `MS_BASE_ID`, `CAN_BITRATE_KBPS` | ECU broadcast ID and CAN speed |
| `SD_FLUSH_MS` | How often logs are written to the card |
| `ENABLE_WIFI_TELEMETRY` | Old read-only telemetry page (off; see `docs/wifi-telemetry.md`); cannot run with the Wi-Fi settings link |

Warning limit defaults are in `src/ui/limits.h`. Most defaults can be overridden in the app.

### Releases

Each release on GitHub carries `GreenCarDash.exe`, `dash-v<version>-update-0x10000.bin` (for
**Update firmware...**) and `dash-v<version>-full-new-board-0x0.bin` (new boards, flashed over USB).
Bump `FW_VERSION` in `src/settings/config_link.cpp` for each release.

### Repository layout

```
src/            firmware (shared by both PlatformIO projects)
  board/        display, touch, IO expander, button, RTC, SD bus
  ecu/          CAN link, MicroSquirt decoding, simulator, fuel estimate
  logging/      SD card CSV logger
  settings/     stored settings, USB/Wi-Fi settings protocol, units
  telemetry/    optional Wi-Fi telemetry page (off by default)
  ui/           pages, widgets, alarms, menus, generated image/font data
platformio.ini  the dash build (dash_v3, dash_v3_sim): open the top folder in VS Code
dash_v3/        the same build, used by the laptop app's Build and send
legacy/         old core-2 build (dash, dash_sim), fallback only
desktop/        Windows settings app (Python + PySide6)
tools/          image/font converters
assets/         source images
docs/           screenshots and notes
tests/          host-side checks
```
