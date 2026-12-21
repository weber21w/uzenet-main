@echo off
cd /d "%~dp0default"
if not exist config.cfg (
  echo SpiRamPagesMode=3>config.cfg
  echo FrameMerge=0>>config.cfg
  echo RenderPath=3>>config.cfg
)
start "SFA2 SPI display" "%~dp0build\spi-display\cuzebox.exe" SFA2.uze
