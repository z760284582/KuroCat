@echo off
rem KuroCat uninstaller launcher.
rem Real logic lives in uninstall.ps1 so the Chinese messages survive any console codepage.
rem Usage: uninstall.bat [/y] [/keep-skins] [/n]
setlocal EnableExtensions
set "HERE=%~dp0"
set "ARGS="
set "NOPAUSE=0"

:parse
if "%~1"=="" goto run
if /i "%~1"=="/y"          set "ARGS=%ARGS% -Yes"
if /i "%~1"=="/yes"        set "ARGS=%ARGS% -Yes"
if /i "%~1"=="/y"          set "NOPAUSE=1"
if /i "%~1"=="/yes"        set "NOPAUSE=1"
if /i "%~1"=="/keep-skins" set "ARGS=%ARGS% -KeepSkins"
if /i "%~1"=="/n"          set "ARGS=%ARGS% -DryRun"
if /i "%~1"=="/dry-run"    set "ARGS=%ARGS% -DryRun"
if /i "%~1"=="/?"          set "ARGS=%ARGS% -Help"
shift
goto parse

:run
if not exist "%HERE%uninstall.ps1" (
    echo [ERROR] uninstall.ps1 is missing.
    echo         Keep uninstall.bat and uninstall.ps1 in the same folder as KuroCat.exe.
    if "%NOPAUSE%"=="1" exit /b 2
    pause
    exit /b 2
)
where powershell >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Windows PowerShell was not found.
    echo         Delete KuroCat*.exe, HKCU\Software\KuroCat and %%APPDATA%%\KuroCat manually.
    if "%NOPAUSE%"=="1" exit /b 3
    pause
    exit /b 3
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%HERE%uninstall.ps1" %ARGS%
set "RC=%ERRORLEVEL%"
if "%NOPAUSE%"=="1" exit /b %RC%
echo.
pause
exit /b %RC%
