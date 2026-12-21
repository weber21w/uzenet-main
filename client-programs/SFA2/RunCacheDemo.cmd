@echo off
cd /d "%~dp0build\cache"
if not exist config.cfg (
  echo SpiRamPagesMode=8>config.cfg
  echo FrameMerge=0>>config.cfg
  echo RenderPath=3>>config.cfg
)
start "SFA2 experimental sprite cache" "%~dp0build\cache\cuzebox.exe" SFA2.uze
