param([string]$Emulator="$PSScriptRoot/.tools/altirra/Altirra64.exe")
$ErrorActionPreference='Stop'
if(!(Test-Path -LiteralPath $Emulator)){throw 'Set -Emulator to your Altirra executable.'}
$rom=Join-Path $PSScriptRoot 'build/RTS.xex'
if(!(Test-Path -LiteralPath $rom)){throw 'Run build.ps1 first.'}
# Visible window is intentional: this script explicitly launches the user's playable prototype.
Start-Process -FilePath $Emulator -ArgumentList @('/portabletemp','/baseline','/hardware','800','/memsize','48K','/kernel','lle','/ntsc','/nobasic','/run',('"'+$rom+'"'))
