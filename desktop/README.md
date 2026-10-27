# GreenCar Dash settings app

> The complete guide for the dash and this app is the main [README](../README.md).
> This page is a short summary of the app.

`dist\GreenCarDash.exe` changes the dash's settings over USB or Wi-Fi, with no VS Code and no
re-flashing: driver names, warning limits, shift lights, fuel/injector values, display units
(metric/US), button timings and log rate. Over Wi-Fi it can also update the firmware.

The exe is not stored in git (it is ~42 MB). Build it with `build_exe.bat`, or download it
from the repository's **Releases** page.

## Use
1. Plug the dash into the laptop with USB-C (12 V can stay connected).
2. Close the VS Code serial monitor (only one program can use the port).
3. Start `GreenCarDash.exe`, pick the port marked "likely the dash", press **Connect**.
4. Edit, then **Save to dash**. Changed values are highlighted until saved.

## Use over Wi-Fi (no cable)
1. On the dash, engine off: tap the DI0 button 3 times quickly, then hold it. The driver menu
   opens (it also opens at power-on). Pick **WI-FI**, then **TURN ON**.
2. On the laptop, join the Wi-Fi network **GreenCar-Dash** (password **GreenCar-Dash**).
   The laptop has no internet while it is on this network.
3. In the app pick **Wi-Fi - GreenCar-Dash network** and press **Connect**.

The dash's Wi-Fi turns itself off after 10 minutes without the laptop, when the engine
starts, or from the same menu. A **WIFI** mark in the dash's footer shows it is on (green
when the laptop is connected).

**Update firmware...** (Wi-Fi only) sends a new firmware to the dash: pick
`dash-v<version>-update-0x10000.bin` from a release, or `dash_v3\.pio\build\dash_v3\firmware.bin`
after a build. Settings are kept. The dash checks the file before switching to it, so a failed
or interrupted update leaves the old firmware running.

**Build and send** (Wi-Fi only) does the whole job after you change the code in VS Code: save your
files, then press it. The app builds `dash_v3` with PlatformIO (the same as the Build button in VS
Code, 1-3 minutes), shows the build output, and if the build worked sends the result to the dash.
If the build fails, nothing is sent and the error is shown. The app finds the project folder
itself when it runs from `desktop\dist`; otherwise it asks for it once and remembers it.

## Notes
* Saving is refused while the engine is running.
* **Save profile / Open profile** keep settings as a .json file (e.g. track vs dyno).
* **Set dash clock to laptop time** fixes the timestamps in the SD logs.
* First launch: Windows may say "Windows protected your PC" (the exe is unsigned):
  click **More info -> Run anyway**.

## Build
`build_exe.bat` (creates `.venv` the first time). Source: `greencar_config.py` (window),
`dash_link.py` (USB protocol). `test_app.py` runs the app against `fake_dash.py` without hardware.
The protocol is documented in `src/settings/config_link.h`.
