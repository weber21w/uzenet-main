$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$pythonExe = $env:PYTHON
if (-not $pythonExe) {
    $pythonExe = Join-Path $env:USERPROFILE '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
}
if (-not (Test-Path -LiteralPath $pythonExe)) { throw 'Set PYTHON to Python with NumPy and Pillow installed.' }
if (-not (Test-Path tools/vendor/genesis_plus_gx_libretro.dll)) { throw 'Install the capture core described in README.md into tools/vendor.' }
& $pythonExe tools/capture_reference.py --start 2280 --end 2520 --every 1 --output combat-reference
if ($LASTEXITCODE) { throw 'Reference capture failed.' }
& $pythonExe tools/build_preview.py
if ($LASTEXITCODE) { throw 'AVR build failed.' }
& $pythonExe tools/check_preview.py
if ($LASTEXITCODE) { throw 'Emulator checks failed; preview not published.' }
New-Item -ItemType Directory -Force default/preview | Out-Null
Copy-Item build/preview/MK.uze default/preview/MK.uze -Force
Copy-Item ../SFA2/default/cuzebox.exe default/preview/cuzebox-sfa2.exe -Force
if (-not (Test-Path default/preview/config.cfg)) {
    Set-Content default/preview/config.cfg "SpiRamPagesMode=8`nFrameMerge=0`nRenderPath=3`nFrameRateLimiter=1`nDisplayGameOnly=1`nAudioMasterVolume=0"
}
Write-Host 'Verified preview published. Run RunPreview.cmd.'
