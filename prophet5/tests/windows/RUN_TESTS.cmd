@echo off
rem Installs P5 Rev 3, runs all tests with the firmware and writes the folder "results". About 10 minutes.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0selftest.ps1" -Setup "%~dp0..\P5-Rev3-Setup-x64.exe"
pause
