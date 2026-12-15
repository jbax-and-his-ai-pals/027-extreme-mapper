@echo off
setlocal
set "CC65=C:\tools\cc65\bin"
set "DEV=%~dp0.."
set "ROOT=%~dp0..\.."
if not exist "%ROOT%\build" mkdir "%ROOT%\build"
if not exist "%ROOT%\play" mkdir "%ROOT%\play"

for %%D in (starflight3d colonysim worldstream crypt3d turbooutrun fractalscope voxelflight synthstudio galaxyforge neonpinball murmuration clothlab riftloop lumen petalwave) do (
  if not exist "%DEV%\demos\%%D\build" mkdir "%DEV%\demos\%%D\build"
  "%CC65%\ca65.exe" -g "%DEV%\demos\%%D\main.s" -o "%DEV%\demos\%%D\build\main.o" || exit /b 1
  "%CC65%\ld65.exe" -C "%DEV%\common\nes.cfg" --dbgfile "%ROOT%\build\%%D.dbg" "%DEV%\demos\%%D\build\main.o" -o "%ROOT%\build\%%D.nes" || exit /b 1
  copy /y "%ROOT%\build\%%D.nes" "%ROOT%\play\%%D.nes" >nul
  echo built build\%%D.nes ^(copied to play\%%D.nes^)
)
