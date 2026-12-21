@echo off
cd /d "%~dp0"
set "TRACK=%~1"
if "%TRACK%"=="" set "TRACK=05"
if not exist "default\music\%TRACK%.GBR" (
  echo Missing track %TRACK%. Run tools\export_music.py first.
  pause
  exit /b 1
)
copy /y "default\music\%TRACK%.GBR" "default\music\MUSIC.GBR" >nul
(
  echo ApiServer=0
  echo DisplayGameOnly=1
  echo FrameRateLimiter=1
  echo SpiRamPagesMode=3
  echo AudioMasterVolume=100
) > "default\music\config.cfg"
cd /d "%~dp0default\music"
"%~dp0default\cuzebox.exe" "%~dp0default\music\music.uze"
