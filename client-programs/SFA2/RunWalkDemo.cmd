@echo off
cd /d "%~dp0default"
if not exist config.cfg (
  echo SpiRamPagesMode=8>config.cfg
  echo FrameMerge=0>>config.cfg
  echo RenderPath=3>>config.cfg
)
start "SFA2 walking demo" "%~dp0build\walk\cuzebox.exe" SFA2.uze
