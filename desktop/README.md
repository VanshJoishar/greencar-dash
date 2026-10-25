# GreenCar Dash settings app

`dist\GreenCarDash.exe` changes the dash's settings over USB, with no VS Code and no re-flashing:
driver names, warning limits, shift lights, fuel/injector values, display units (metric/US),
button timings and log rate.

The exe is not stored in git (it is ~42 MB). Build it with `build_exe.bat`, or download it
from the repository's **Releases** page.

## Use
1. Plug the dash into the laptop with USB-C (12 V can stay connected).
2. Close the VS Code serial monitor (only one program can use the port).
3. Start `GreenCarDash.exe`, pick the port marked "likely the dash", press **Connect**.
4. Edit, then **Save to dash**. Changed values are highlighted until saved.

* Saving is refused while the engine is running.
* **Save profile / Open profile** keep settings as a .json file (e.g. track vs dyno).
* **Set dash clock to laptop time** fixes the timestamps in the SD logs.
* First launch: Windows may say "Windows protected your PC" (the exe is unsigned):
  click **More info -> Run anyway**.

## Build
`build_exe.bat` (creates `.venv` the first time). Source: `greencar_config.py` (window),
`dash_link.py` (USB protocol). `test_app.py` runs the app against `fake_dash.py` without hardware.
The protocol is documented in `src/settings/config_link.h`.
