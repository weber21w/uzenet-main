param([string]$AvrBin, [string]$Python)
$ErrorActionPreference = 'Stop'
if (!$AvrBin) {
    $candidate = 'C:\Program Files (x86)\Atmel\Studio\7.0\toolchain\avr8\avr8-gnu-toolchain\bin'
    if (Test-Path -LiteralPath "$candidate\avr-gcc.exe") { $AvrBin = $candidate }
}
if ($AvrBin) { $env:PATH = "$AvrBin;$env:PATH" }
if (Test-Path -LiteralPath 'C:\msys\bin') { $env:PATH = "C:\msys\bin;$env:PATH" }
if (!$Python) { $Python = 'python' }
Push-Location "$PSScriptRoot\default"
try {
    & make "PYTHON=$Python" all
    if ($LASTEXITCODE) { throw "Build failed ($LASTEXITCODE)" }
} finally { Pop-Location }
