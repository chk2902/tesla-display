@echo off
rem Startet tools\usb_capture.py mit dem Python von ESP-IDF (dort ist pyserial), gefunden von umgebung.ps1.
setlocal
set "TD_PY="
for /f "usebackq delims=" %%p in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0umgebung.ps1" -NurPython 2^>nul`) do set "TD_PY=%%p"
if not defined TD_PY (
  echo ESP-IDF nicht gefunden, nehme "py" ^(braucht pyserial: py -m pip install pyserial^)
  set "TD_PY=py"
)
"%TD_PY%" -I "%~dp0usb_capture.py" %*
