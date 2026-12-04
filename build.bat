@echo off
setlocal EnableDelayedExpansion
rem =====================================================================
rem  Ethereal - local Windows build
rem  Requirements:
rem    * Visual Studio 2022 (Desktop development with C++)
rem    * CMake 3.22+   (ships with VS 2022, or https://cmake.org)
rem    * Git            (CMake downloads JUCE automatically)
rem    * Inno Setup 6   (optional, for the installer: https://jrsoftware.org)
rem  Optional:
rem    set ASIO_SDK=C:\path\to\asiosdk   to enable ASIO drivers
rem
rem  Usage:  build.bat            -> app + VST3 plug-ins + installer
rem          build.bat noinstaller
rem =====================================================================

cd /d "%~dp0"
set BUILD_DIR=build
set CONFIG=Release
set VERSION=1.0.0

where cmake >nul 2>nul
if errorlevel 1 (
    rem try the CMake bundled with Visual Studio
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do set VSPATH=%%i
    if exist "!VSPATH!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
        set "PATH=!VSPATH!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;!PATH!"
    ) else (
        echo [Ethereal] CMake not found. Install CMake or Visual Studio 2022 with C++ tools.
        exit /b 1
    )
)

set ASIO_ARG=
if defined ASIO_SDK set ASIO_ARG=-DETHEREAL_ASIO_SDK_DIR="%ASIO_SDK%"

echo.
echo [Ethereal] Configuring...
cmake -S . -B %BUILD_DIR% -G "Visual Studio 17 2022" -A x64 -DETHEREAL_BUILD_APP=ON -DETHEREAL_BUILD_PLUGINS=ON %ASIO_ARG%
if errorlevel 1 goto :fail

echo.
echo [Ethereal] Building app and plug-ins (%CONFIG%)...
cmake --build %BUILD_DIR% --config %CONFIG% --target Ethereal EtherealAllPlugins --parallel
if errorlevel 1 goto :fail

echo.
echo [Ethereal] Collecting VST3 plug-ins...
if exist "%BUILD_DIR%\plugins" rmdir /s /q "%BUILD_DIR%\plugins"
mkdir "%BUILD_DIR%\plugins"
for /d %%d in ("%BUILD_DIR%\EtherealFX_*_artefacts") do (
    if exist "%%d\%CONFIG%\VST3" (
        for /d %%p in ("%%d\%CONFIG%\VST3\*.vst3") do xcopy /e /i /q /y "%%p" "%BUILD_DIR%\plugins\%%~nxp" >nul
    )
)

if /i "%1"=="noinstaller" goto :done

set ISCC=
if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set ISCC="%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist "%ProgramFiles%\Inno Setup 6\ISCC.exe" set ISCC="%ProgramFiles%\Inno Setup 6\ISCC.exe"
if not defined ISCC (
    where iscc >nul 2>nul && set ISCC=iscc
)
if not defined ISCC (
    echo [Ethereal] Inno Setup 6 not found - skipping installer. The app is in %BUILD_DIR%\Ethereal_artefacts\%CONFIG%\
    goto :done
)

echo.
echo [Ethereal] Building installer...
%ISCC% /Q /DAppVersion=%VERSION% /DBuildDir=..\%BUILD_DIR% installer\Ethereal.iss
if errorlevel 1 goto :fail
echo [Ethereal] Installer: dist\Ethereal-Setup-%VERSION%.exe

:done
echo.
echo [Ethereal] Done.
exit /b 0

:fail
echo.
echo [Ethereal] BUILD FAILED.
exit /b 1
