@echo off
setlocal
title Wizardry 8 Fan-Patch 1.28 Save Converter -> Vanilla 1.2.4
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\convert_fp128_saves.ps1"
echo.
pause
