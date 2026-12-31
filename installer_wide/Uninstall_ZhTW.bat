@echo off
setlocal
title Wizardry 8 Traditional Chinese (Widescreen Edition) - Uninstaller
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\uninstall_zhtw.ps1"
echo.
pause
