param([string]$Output)
$ErrorActionPreference = 'Stop'
if (!$Output) { $Output = Join-Path (Split-Path -Parent $PSScriptRoot) ('build/camera-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.jpg') }
$parent = Split-Path -Parent $Output
if ($parent) { New-Item -ItemType Directory -Path $parent -Force | Out-Null }
& ffmpeg -hide_banner -loglevel error -f dshow -i 'video=eMeet Nova' -frames:v 1 -y $Output
if ($LASTEXITCODE -ne 0) { throw 'Camera capture failed' }
Write-Output $Output
