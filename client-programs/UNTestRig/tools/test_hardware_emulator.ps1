param(
    [string]$EmulatorRoot = 'C:\cuzebox-dev-green-led\cuzebox-ex-main',
    [string]$Output = '',
    [int]$Timeout = 90
)
$ErrorActionPreference = 'Stop'
$rigRoot = Split-Path -Parent $PSScriptRoot
$emulator = Join-Path $EmulatorRoot 'cuzebox-hardware.exe'
$apiTools = Join-Path $EmulatorRoot 'tools'
if (!(Test-Path -LiteralPath $emulator)) {
    throw 'Hardware emulator missing. Build the API-enabled emulator with FLAG_AVR_TIMER1_CLOCK=1 and FLAG_AVR_GPIO=1, using the separate cuzebox-hardware.exe filename.'
}
if (!$Output) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $Output = Join-Path $rigRoot "build/emulator-hardware-$stamp"
}
& py (Join-Path $rigRoot 'tests/test_emulator.py') --emulator $emulator --api-tools $apiTools --output $Output --timeout $Timeout
if ($LASTEXITCODE -ne 0) { throw "Hardware-emulator regression failed; see $Output" }
Write-Output "Evidence: $Output"
