@echo off
setlocal
cd /d "%~dp0default"
if not exist MORTALK1.UZE (
  echo Build the independent fighter demo with BuildActors.ps1 first.
  pause
  exit /b 1
)
rem Let speed hints bypass display vsync; the emulator still limits gameplay.
set "SDL_RENDER_VSYNC=0"
start "Mortal Kombat independent fighters" cuzebox-speed.exe MORTALK1.UZE
