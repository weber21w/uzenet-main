param([string]$Gcc='gcc', [string]$Python='python',
      [string]$UzenetFirmware='vendor/uzenet')
$ErrorActionPreference='Stop'
$savedPath=$env:PATH
if([IO.Path]::IsPathRooted($Gcc)) { $env:PATH=(Split-Path -Parent $Gcc)+';'+$env:PATH }
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build | Out-Null
    function Check-Exit { if($LASTEXITCODE -ne 0) { throw "Check failed with exit code $LASTEXITCODE" } }
    & $Python tools/generate_cat_audio.py; Check-Exit
    & $Python tools/generate_assets.py; Check-Exit
    & $Python tools/generate_net_compat.py; Check-Exit
    & $Python tests/test_net_compat.py; Check-Exit
    & $Python tools/reference_check.py; Check-Exit
    $common=@('-std=c99','-Wall','-Wextra','-Werror')
    & $Gcc @common tests/game_test.c -o build/game_test.exe; Check-Exit
    & ./build/game_test.exe; Check-Exit
    & $Gcc @common -DKITTY_NETWORK=1 -Itests/render_include tests/render_test.c -o build/render_test.exe; Check-Exit
    & ./build/render_test.exe; Check-Exit
    foreach($parityOnly in @(0,1)) {
        & $Gcc @common -DKITTY_NETWORK=1 -DKITTY_FOUR_CAT_RENDER_TEST=1 -DKITTY_RENDER_ALLOCATION_TEST=1 "-DKITTY_SPRITE_PARITY_ONLY=$parityOnly" -Itests/render_include tests/render_test.c -o "build/sprite_budget_$parityOnly.exe"; Check-Exit
        & "./build/sprite_budget_$parityOnly.exe"; Check-Exit
    }
    & $Gcc @common -Itests/render_include tests/blitter_test.c -o build/blitter_test.exe; Check-Exit
    & ./build/blitter_test.exe; Check-Exit
    & $Gcc @common -DKITTY_NETWORK=1 -Itests/render_include ('-I'+(Join-Path $UzenetFirmware 'client')) ('-I'+(Join-Path $UzenetFirmware 'include')) tests/network_test.c kitty_drop.c kitty_roster.c (Join-Path $UzenetFirmware 'client/un_minimal.c') (Join-Path $UzenetFirmware 'client/un_pad.c') (Join-Path $UzenetFirmware 'src/un_wire.c') -o build/network_test.exe; Check-Exit
    & ./build/network_test.exe; Check-Exit
    & $Gcc @common -DKITTY_NETWORK=1 -Itests/render_include ('-I'+(Join-Path $UzenetFirmware 'client')) ('-I'+(Join-Path $UzenetFirmware 'include')) tests/link_test.c -o build/link_test.exe; Check-Exit
    & ./build/link_test.exe; Check-Exit
    & $Gcc @common -DKITTY_NETWORK=1 -Itests/render_include ('-I'+(Join-Path $UzenetFirmware 'client')) ('-I'+(Join-Path $UzenetFirmware 'include')) tests/link_adapter_test.c -o build/link_adapter_test.exe; Check-Exit
    & ./build/link_adapter_test.exe; Check-Exit
} finally { Pop-Location; $env:PATH=$savedPath }
