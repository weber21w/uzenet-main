@echo off
cd /d "%~dp0build\audio-fifo"
if not exist config.cfg (
  echo SpiRamPagesMode=8>config.cfg
  echo FrameMerge=0>>config.cfg
  echo RenderPath=3>>config.cfg
  echo FrameRateLimiter=1>>config.cfg
  echo AudioMasterVolume=100>>config.cfg
)
start "SFA2 FIFO audio trial" "%~dp0build\audio-fifo\cuzebox.exe" SFA2.uze
