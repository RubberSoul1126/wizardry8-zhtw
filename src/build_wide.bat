@echo off
setlocal
set "ROOT=%~dp0.."

set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        if exist "%%i\VC\Auxiliary\Build\vcvars32.bat" set "VCVARS=%%i\VC\Auxiliary\Build\vcvars32.bat"
    )
)
if not defined VCVARS (
    if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" (
        set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat"
    )
)
if not defined VCVARS (
    echo ERROR: Visual Studio C++ x86 build tools ^(vcvars32.bat^) not found.
    exit /b 1
)

call "%VCVARS%"
if errorlevel 1 exit /b 1

if not exist "%ROOT%\build" mkdir "%ROOT%\build"

cl /nologo /utf-8 /O2 /MT /EHsc /LD /DWIZ8_TARGET_VANILLA124 ^
    "%ROOT%\src\wiz8_zh_tw.cpp" ^
    /Fe:"%ROOT%\build\winmm.dll" ^
    /Fo:"%ROOT%\build\wiz8_zh_tw_wide.obj" ^
    /link /DEF:"%ROOT%\src\winmm.def" ^
    user32.lib gdi32.lib shell32.lib winhttp.lib

if errorlevel 1 exit /b 1
echo Build succeeded: %ROOT%\build\winmm.dll
