@echo off
rem Builds dist\GreenCarDash.exe (the laptop settings app). Needs Python 3.12 the first time.
cd /d "%~dp0"
if not exist .venv\Scripts\python.exe (
  echo Creating the build environment...
  python -m venv .venv || goto :error
  .venv\Scripts\python.exe -m pip install -r requirements.txt || goto :error
)
.venv\Scripts\pyinstaller.exe --noconfirm --clean --onefile --windowed --name GreenCarDash ^
  --icon app.ico --add-data "logo.png;." --add-data "app.ico;." ^
  --exclude-module fake_dash --exclude-module test_app ^
  greencar_config.py || goto :error
echo.
echo Done: %~dp0dist\GreenCarDash.exe
goto :eof
:error
echo Build failed.
exit /b 1
