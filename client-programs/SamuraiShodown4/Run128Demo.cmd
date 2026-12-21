@echo off
cd /d "%~dp0build\walk128"
if not exist config.cfg (
  echo SpiRamPagesMode=8>config.cfg
  echo FrameMerge=0>>config.cfg
  echo RenderPath=3>>config.cfg
)
start "SFA2 128-line trial" "%~dp0build\walk128\cuzebox.exe" SFA2.uze
