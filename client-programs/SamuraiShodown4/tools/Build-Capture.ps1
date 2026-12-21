param([string]$CompilerDirectory='C:\mingw32\bin')
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
$core=Join-Path $PSScriptRoot 'vendor\snes9x'
$env:PATH="$CompilerDirectory;$env:PATH"
Push-Location (Join-Path $core 'libretro')
try {
    & "$CompilerDirectory\mingw32-make.exe" platform=win STATIC_LINKING=1 SHELL=cmd.exe GIT_VERSION=921f9f7 CC=gcc AR=gcc-ar LTO= -j4
    if($LASTEXITCODE){throw 'SNES core build failed'}
} finally {Pop-Location}
Push-Location $projectRoot
try {
    & "$CompilerDirectory\g++.exe" -O2 -std=c++11 -D__LIBRETRO__ -Itools/vendor/snes9x -Itools/vendor/snes9x/libretro -Itools/vendor/snes9x/libretro/libretro-common/include -Itools/vendor/snes9x/apu -Itools/vendor/snes9x/apu/bapu tools/capture.cpp tools/vendor/snes9x/libretro/snes9x_libretro.dll -static -o build/capture.exe
    if($LASTEXITCODE){throw 'Capture build failed'}
    & "$CompilerDirectory\g++.exe" -O2 -Itools/vendor/snes9x tools/verify_streams.cpp tools/vendor/snes9x/sdd1emu.o -static -o build/verify-streams.exe
    if($LASTEXITCODE){throw 'Decoder reference build failed'}
} finally {Pop-Location}
