@echo off
rem KuroCat installer launcher.
rem Real logic lives in install.ps1 so the Chinese messages survive any console codepage.
rem Usage: install.bat [/desktop] [/autostart] [/nolaunch] [/noshortcut] [/n]
setlocal EnableExtensions
set "HERE=%~dp0"
set "ARGS="
set "NOPAUSE=0"

:parse
if "%~1"=="" goto run
if /i "%~1"=="/desktop"    set "ARGS=%ARGS% -Desktop"
if /i "%~1"=="/autostart"  set "ARGS=%ARGS% -Autostart"
if /i "%~1"=="/nolaunch"   set "ARGS=%ARGS% -NoLaunch"
if /i "%~1"=="/noshortcut" set "ARGS=%ARGS% -NoShortcut"
if /i "%~1"=="/n"          set "ARGS=%ARGS% -DryRun"
if /i "%~1"=="/dry-run"    set "ARGS=%ARGS% -DryRun"
if /i "%~1"=="/?"          set "ARGS=%ARGS% -Help"
shift
goto parse

:run
if not exist "%HERE%install.ps1" (
    echo [ERROR] install.ps1 is missing.
    echo         Keep install.bat and install.ps1 in the same folder as KuroCat.exe.
    if "%NOPAUSE%"=="1" exit /b 2
    pause
    exit /b 2
)
where powershell >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Windows PowerShell was not found.
    echo         Copy KuroCat.exe to %%LOCALAPPDATA%%\Programs\KuroCat manually.
    if "%NOPAUSE%"=="1" exit /b 3
    pause
    exit /b 3
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%HERE%install.ps1" %ARGS%
set "RC=%ERRORLEVEL%"
if "%NOPAUSE%"=="1" exit /b %RC%
echo.
pause
exit /b %RC%
