@echo off
rem Installs Prophet-5, runs all tests with the firmware and writes the folder "results". About 15 minutes.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0selftest.ps1" -Setup "%~dp0..\Prophet-5-Rev-3.0-Setup-x64.exe"
pause
