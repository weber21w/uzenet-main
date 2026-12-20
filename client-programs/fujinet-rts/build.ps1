param([string]$Python='python',[string]$Cc65="$PSScriptRoot/.tools/cc65")
$ErrorActionPreference='Stop'
& $Python "$PSScriptRoot/tools/make_assets.py"
if($LASTEXITCODE){throw 'Asset generation failed'}
Push-Location $PSScriptRoot
try {
    & "$Cc65/bin/cl65.exe" -t atari -O -Wl '-D,__RESERVED_MEMORY__=16384' -m build/RTS.map -Ln build/RTS.lbl -o build/RTS.xex atari/main.c atari/hardware.s
    if($LASTEXITCODE){throw 'Atari build failed'}
} finally {Pop-Location}

