# GreenCar FSAE Dash

Driver dashboard firmware for a **Waveshare ESP32-S3-Touch-LCD-4.3B** (800×480) reading a
**MicroSquirt (MS2/Extra 3.4)** over CAN, plus a Windows app to change its settings over USB.

## Features

- **Four pages**: RACE (big RPM + shift-light bar), ENGINE (all sensors), FUEL (fuel used,
  flow, injector duty), CAN DIAGNOSTICS. Tap the left/right half of the screen or press the
  DI0 button to change page.
- **Warnings**: per-channel amber/red limits with hysteresis; critical alarms flash.
- **Driver select at boot**: pick the driver (with their photo), choose whether to record.
- **SD card logging**: a decoded-data CSV and a raw CAN CSV per session, named with the driver.
- **Fuel estimate** from injector pulse width (no fuel-flow sensor needed).
- **Metric or US units** (°C/kPa/L or °F/psi/gal), switchable from the laptop app.
- **Settings app** (`desktop/`): driver names, warning limits, shift lights, fuel values,
  units, button timings, log rate, clock sync, profiles. No re-flashing needed.
- **Easter-egg menu** (hold DI0 for 5 s, engine off): photos, DANGER TO MANIFOLD, VTEC,
  an animated GIF, a DVD-style screensaver and *Bearcat Runner*, a one-button game.

## Hardware

| Item | Detail |
|---|---|
| Display | Waveshare ESP32-S3-Touch-LCD-4.3B, ESP32-S3 N16R8 |
| ECU | MicroSquirt, MS2/Extra 3.4.x, **Simplified Dash Broadcasting** on, base ID 1512, 500 kbps |
| CAN | Board CAN terminal (TX GPIO15, RX GPIO16); enable the 120 Ω terminator if the dash is a bus end |
| Button | Normally-open button between the DI0 and GND terminals (see `docs/page-button-di0.md`) |
| SD card | Board microSD slot, FAT32 |

## Building and flashing

Install VS Code with the PlatformIO extension. There are two PlatformIO projects that compile
the **same `src/` code**:

| Project | Folder | Environments | Notes |
|---|---|---|---|
| **v3 (use this)** | `dash_v3/` | `dash_v3`, `dash_v3_sim` | Arduino core 3 / ESP-IDF 5. LCD bounce buffers stop the picture shifting sideways. |
| v2 (fallback) | repo root | `dash`, `dash_sim` | Arduino core 2. No bounce buffers. |

They live in separate folders because the two platforms overwrite each other's packages.
Open **`GreenCar.code-workspace`** to have both in one window, then choose the project and
environment in the PlatformIO status bar.

```powershell
cd dash_v3
pio run -e dash_v3 -t upload        # real ECU
pio run -e dash_v3_sim -t upload    # bench: simulated engine data
pio device monitor -b 115200
```

On Windows, run the v3 build from **PowerShell**, not Git Bash (the platform's tools refuse MSYS).
The first v3 build downloads about 1.5 GB into `~/.platformio-core3`.

## Settings app (Windows)

See [`desktop/README.md`](desktop/README.md). Build it with `desktop\build_exe.bat`, or grab
`GreenCarDash.exe` from this repo's **Releases** page.

## Customising

Defaults live in `src/config.h` (pins, CAN, shift lights, fuel, timings) and
`src/ui/limits.h` (warning limits). Most of these can also be changed from the settings app.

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

## Repository layout

```
src/            firmware (shared by both PlatformIO projects)
  board/        display, touch, IO expander, button, RTC, SD bus
  ecu/          CAN link, MicroSquirt decoding, simulator, fuel estimate
  logging/      SD card CSV logger
  settings/     stored settings, USB settings protocol, units
  telemetry/    optional Wi-Fi telemetry page (off by default)
  ui/           pages, widgets, alarms, menus, generated image/font data
dash_v3/        PlatformIO project for the core-3 build
desktop/        Windows settings app (Python + PySide6)
tools/          image/font converters
assets/         source images
docs/           screenshots and notes
tests/          host-side checks
```

## Notes

- Wi-Fi telemetry is compiled out (`ENABLE_WIFI_TELEMETRY 0` in `src/config.h`); see
  `docs/wifi-telemetry.md`. Change its password before turning it on.
- Settings saving is refused while the engine is running.
- Alarms and SD logs always work in metric; the units setting only changes what is shown.
