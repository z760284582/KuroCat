@echo off
rem Build KuroCat.exe (Windows native C++17 / Win32 + GDI+ + Raw Input).
rem Works with MSVC (cl.exe) or MinGW-w64 (g++.exe). If neither is on PATH,
rem a portable MinGW-w64 in one of the usual places is picked up automatically.
setlocal EnableExtensions
cd /d "%~dp0"

echo [1/2] Building KuroCat.exe ...

where cl >nul 2>nul
if not errorlevel 1 goto build_msvc

where g++ >nul 2>nul
if not errorlevel 1 goto build_mingw

rem --- look for a portable MinGW-w64 (no admin install needed) ---
if exist "%LOCALAPPDATA%\Programs\msys64\mingw64\bin\g++.exe" set "PATH=%LOCALAPPDATA%\Programs\msys64\mingw64\bin;%PATH%"
if exist "%LOCALAPPDATA%\Programs\msys64\mingw64\bin\g++.exe" goto build_mingw
if exist "C:\msys64\mingw64\bin\g++.exe" set "PATH=C:\msys64\mingw64\bin;%PATH%"
if exist "C:\msys64\mingw64\bin\g++.exe" goto build_mingw
if exist "%USERPROFILE%\msys64\mingw64\bin\g++.exe" set "PATH=%USERPROFILE%\msys64\mingw64\bin;%PATH%"
if exist "%USERPROFILE%\msys64\mingw64\bin\g++.exe" goto build_mingw
if exist "C:\mingw64\bin\g++.exe" set "PATH=C:\mingw64\bin;%PATH%"
if exist "C:\mingw64\bin\g++.exe" goto build_mingw
if exist "C:\MinGW\bin\g++.exe" set "PATH=C:\MinGW\bin;%PATH%"
if exist "C:\MinGW\bin\g++.exe" goto build_mingw
goto no_compiler

:build_msvc
rc /nologo /fo resource.res resource.rc
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%
cl /nologo /std:c++17 /O2 /MT /EHsc /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0601 /DWINVER=0x0601 ^
   /W3 src\main.cpp resource.res /Fe:KuroCat.exe ^
   /link /SUBSYSTEM:WINDOWS,6.01 /MANIFEST:EMBED /MANIFESTINPUT:app.manifest ^
   user32.lib gdi32.lib gdiplus.lib shell32.lib advapi32.lib winhttp.lib wtsapi32.lib ole32.lib
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%
del /q main.obj resource.res 2>nul
echo [2/2] Built successfully with MSVC: %~dp0KuroCat.exe
exit /b 0

:build_mingw
windres resource.rc -O coff -o resource.o
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%
g++ -std=c++17 -O2 -mwindows -municode -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -DWINVER=0x0601 -static ^
    src\main.cpp resource.o -o KuroCat.exe ^
    -luser32 -lgdi32 -lgdiplus -lshell32 -ladvapi32 -lwinhttp -lwtsapi32 -lole32 -lhid
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%
del /q resource.o 2>nul
echo [2/2] Built successfully with MinGW: %~dp0KuroCat.exe
exit /b 0

:no_compiler
echo [ERROR] Neither MSVC (cl.exe) nor MinGW-w64 (g++.exe) was found.
echo.
echo   Option 1 - Visual Studio: open "x64 Native Tools Command Prompt for VS"
echo              and run build.bat there (install "Desktop development with C++").
echo   Option 2 - MinGW-w64: install MSYS2 (https://www.msys2.org/) and run
echo              pacman -S mingw-w64-x86_64-gcc
echo              then put C:\msys64\mingw64\bin on PATH - or copy the toolchain
echo              to %%LOCALAPPDATA%%\Programs\msys64\mingw64 (this script finds it).
echo.
exit /b 1
