@echo off
setlocal
title Wizardry 8 Traditional Chinese (Widescreen Edition) - Installer
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\install_zhtw.ps1"
echo.
pause
