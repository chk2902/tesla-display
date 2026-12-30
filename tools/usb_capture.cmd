@echo off
rem Startet tools\usb_capture.py mit dem Python aus dem ESP-IDF-venv (dort ist pyserial).
"C:\dev\ESP32\.espressif\python_env\idf5.5_py3.14_env\Scripts\python.exe" -I "%~dp0usb_capture.py" %*
