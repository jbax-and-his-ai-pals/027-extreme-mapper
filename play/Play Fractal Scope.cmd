@echo off
setlocal
set "ROOT=%~dp0.."
set "MESEN=%ROOT%\dev\mesen2\bin\win-x64\Release\Mesen.exe"
if not exist "%MESEN%" (
  echo Mesen.exe not found. Run dev\tools\build-mesen.bat first.
  pause
  exit /b 1
)
if not exist "%~dp0fractalscope.nes" call "%ROOT%\dev\tools\build-demos.bat" || exit /b 1
start "" "%MESEN%" "%~dp0fractalscope.nes"
