param([string]$Python='python',[string]$Cc='C:/mingw32/bin/gcc.exe',[string]$Cc65="$PSScriptRoot/.tools/cc65")
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    & $Python tools/make_assets.py
    if($LASTEXITCODE){throw 'Asset generation failed'}
    & $Cc -std=c99 -O2 -Wno-unused-function server/worker.c -o build/rts-worker.exe
    if($LASTEXITCODE){throw 'Server core build failed'}
    & $Cc -std=c99 -O2 -Wno-unused-function tests/roster_fixture.c -o build/roster-fixture.exe
    if($LASTEXITCODE){throw 'Roster fixture build failed'}
    & $Python tools/make_wire_fixture.py
    if($LASTEXITCODE){throw 'Wire fixture failed'}
    & "$Cc65/bin/cl65.exe" -t atari -O -Wl '-D,__RESERVED_MEMORY__=16384' -m build/RTS_WIRE.map -Ln build/RTS_WIRE.lbl -o build/RTS_WIRE.xex atari/wire_probe.c
    if($LASTEXITCODE){throw 'Atari wire decoder build failed'}
    & "$Cc65/bin/cl65.exe" -t atari -O -Wl '-D,__RESERVED_MEMORY__=16384' -m build/RTS_ROSTER.map -Ln build/RTS_ROSTER.lbl -o build/RTS_ROSTER.xex atari/roster_gallery.c atari/hardware.s
    if($LASTEXITCODE){throw 'Atari roster renderer build failed'}
    & $Python uzebox/make_graphics.py
    if($LASTEXITCODE){throw 'Uzebox graphics build failed'}
    & "$PSScriptRoot/uzebox/build.ps1" -Python $Python
} finally {Pop-Location}
