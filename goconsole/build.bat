@echo off
REM Build GoConsole Mode with Microsoft Visual C++ (MSVC) directly.
REM No Visual Studio IDE required - only the Build Tools + Windows SDK.

set "VC=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207"
set "SDK=C:\Program Files (x86)\Windows Kits\10"
set "SDKVER=10.0.26100.0"
set SRC=%~dp0GoConsole.cpp

if not exist "%VC%\bin\Hostx64\x64\cl.exe" (
  echo [X] MSVC compiler not found. Install:
  echo     setup.exe modify --installPath "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools" --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64
  exit /b 1
)
if not exist "%~dp0bin" mkdir "%~dp0bin"
if not exist "%~dp0obj" mkdir "%~dp0obj"

REM Response file avoids cmd.exe splitting paths containing spaces.
set RSP=%~dp0obj\cl.rsp
(
  echo /nologo
  echo /EHsc
  echo /O2
  echo /std:c++17
  echo /W3
  echo /D_WIN32_WINNT=0x0A00
  echo /I"%VC%\include"
  echo /I"%SDK%\Include\%SDKVER%\um"
  echo /I"%SDK%\Include\%SDKVER%\shared"
  echo /I"%SDK%\Include\%SDKVER%\ucrt"
  echo /Fe"%~dp0bin\goconsole.exe"
  echo /Fo"%~dp0obj\\"
  echo "%SRC%"
  echo /link /SUBSYSTEM:WINDOWS /MACHINE:X64 /OPT:REF /OPT:ICF Advapi32.lib Shell32.lib Comctl32.lib Gdi32.lib Msimg32.lib User32.lib /LIBPATH:"%VC%\lib\x64" /LIBPATH:"%SDK%\Lib\%SDKVER%\um\x64" /LIBPATH:"%SDK%\Lib\%SDKVER%\ucrt\x64"
) > "%RSP%"

echo Building GoConsole.exe with MSVC 14.44 ...
"%VC%\bin\Hostx64\x64\cl.exe" @%RSP%

if errorlevel 1 (
  echo [X] Build failed.
  exit /b 1
)
echo.
echo [OK] Built: %~dp0bin\goconsole.exe
