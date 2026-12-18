@echo off
cd /d "%~dp0default\preview"
if not exist MK.uze (
  echo Build the preview with BuildPreview.ps1 first.
  pause
  exit /b 1
)
start "Mortal Kombat graphics preview" cuzebox-sfa2.exe MK.uze
