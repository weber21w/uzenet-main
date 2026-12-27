param([string]$AvrBin = 'C:\Program Files (x86)\Atmel\Studio\7.0\toolchain\avr8\avr8-gnu-toolchain\bin',
      [string]$Python = 'python',
      [string]$UzenetFirmware = 'vendor/uzenet',
      [string]$OutputDirectory = 'default',
      [switch]$FourCatRenderTest,
      [switch]$ParityOnly)
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
    $flags=@('-mmcu=atmega644','-std=gnu99','-Os','-Wall','-Wextra','-DF_CPU=28636360UL','-fsigned-char','-ffunction-sections','-fdata-sections','-fno-toplevel-reorder','-DVIDEO_MODE=13','-DINTRO_LOGO=0','-DSOUND_MIXER=1','-DMUSIC_VSYNC_PROCESS=0','-DSOUND_CHANNEL_5_ENABLE=1','-DSCROLLING=0','-DEXTENDED_PALETTE=1','-DVRAM_TILES_H=30','-DSCREEN_TILES_V=26','-DVRAM_TILES_V=26','-DFIRST_RENDER_LINE=28','-DRAM_TILES_COUNT=56','-DMAX_SPRITES=0','-I.','-I../../kernel','-include','kitty_mode13/config.h')
    $objects=@()
    if($FourCatRenderTest) { $flags+='-DKITTY_FOUR_CAT_RENDER_TEST=1' }
    if($ParityOnly) { $flags+='-DKITTY_SPRITE_PARITY_ONLY=1' }
    $flags+=@('-DSPRITES_AUTO_PROCESS=0','-DKITTY_NETWORK=1','-DUART=2','-DUART_RX_BUFFER_SIZE=32','-DUART_TX_BUFFER_SIZE=8',('-I'+(Join-Path $UzenetFirmware 'client')),('-I'+(Join-Path $UzenetFirmware 'include')))
    & $Python tools/generate_cat_audio.py
    if($LASTEXITCODE -ne 0) { throw 'Cat PCM generation failed' }
    & $Python tools/generate_assets.py
    if($LASTEXITCODE -ne 0) { throw 'Packed asset generation failed' }
    & $Python tools/generate_net_compat.py
    if($LASTEXITCODE -ne 0) { throw 'Network compatibility generation failed' }
    & $Python tools/prepare_sound_core.py ../../kernel/uzeboxSoundEngineCore.s "$OutputDirectory/kitty_sound_core.s"
    if($LASTEXITCODE -ne 0) { throw 'Inline mixer preparation failed' }
    & $Python tests/test_net_compat.py
    if($LASTEXITCODE -ne 0) { throw 'Network compatibility regression failed' }
    foreach($source in @('KittyBros.c','../../kernel/uzeboxCore.c','../../kernel/uzeboxVideoEngine.c','../../kernel/uzeboxVideoEngineCore.s',"$OutputDirectory/kitty_sound_core.s",'kitty_network.c','kitty_roster.c','kitty_drop.c','kitty_link.c',(Join-Path $UzenetFirmware 'client/un_pad.c'),(Join-Path $UzenetFirmware 'client/un_minimal_avr.S'))) {
        $object=$OutputDirectory+'/'+[IO.Path]::GetFileNameWithoutExtension($source)+'.o'
        $extra=@(); if($source.EndsWith('.s')) { $extra=@('-x','assembler-with-cpp') }
        if($source -eq 'KittyBros.c' -or $source -eq 'kitty_network.c' -or $source -eq 'kitty_roster.c' -or $source -eq 'kitty_drop.c' -or $source -eq 'kitty_link.c') { $extra+='-fstack-usage' }
        & (Join-Path $AvrBin 'avr-gcc.exe') @flags @extra -c $source -o $object
        if($LASTEXITCODE -ne 0) { throw "Compile failed: $source" }
        $objects+=$object
    }
    & (Join-Path $AvrBin 'avr-gcc.exe') -mmcu=atmega644 "-Wl,--gc-sections,-Map=$OutputDirectory/KittyBros.map" -T ../../kernel/uzebox_linkscript.x @objects -o "$OutputDirectory/KittyBros.elf"
    if($LASTEXITCODE -ne 0) { throw 'Link failed' }
    & $Python tools/check_mode13_layout.py $OutputDirectory
    if($LASTEXITCODE -ne 0) { throw 'Mode 13 layout validation failed' }
    & (Join-Path $AvrBin 'avr-objcopy.exe') -O ihex -R .eeprom "$OutputDirectory/KittyBros.elf" "$OutputDirectory/KittyBros.hex"
    if($LASTEXITCODE -ne 0) { throw 'HEX generation failed' }
    & (Join-Path $AvrBin 'avr-objcopy.exe') -O ihex -j .eeprom '--set-section-flags=.eeprom=alloc,load' '--change-section-lma' '.eeprom=0' --no-change-warnings "$OutputDirectory/KittyBros.elf" "$OutputDirectory/KittyBros.eep"
    if($LASTEXITCODE -ne 0) { throw 'EEPROM generation failed' }
    & (Join-Path $AvrBin 'avr-objdump.exe') -h -S "$OutputDirectory/KittyBros.elf" | Set-Content -Encoding ascii "$OutputDirectory/KittyBros.lss"
    if($LASTEXITCODE -ne 0) { throw 'Listing generation failed' }
    & (Join-Path $AvrBin 'avr-size.exe') -C --mcu=atmega644 "$OutputDirectory/KittyBros.elf"
    if($LASTEXITCODE -ne 0) { throw 'Size report failed' }
    & $Python tools/package_assets.py $OutputDirectory
    if($LASTEXITCODE -ne 0) { throw 'Asset payload generation failed' }
    $packer=Join-Path $PSScriptRoot '../../tools/packrom/packrom.exe'
    if(Test-Path $packer) {
        & $packer "$OutputDirectory/KittyBros.hex" "$OutputDirectory/KittyBros.uze" "$OutputDirectory/KittyBros.properties"
        if($LASTEXITCODE -ne 0) { throw 'ROM packaging failed' }
        & $Python tools/package_assets.py $OutputDirectory --verify
        if($LASTEXITCODE -ne 0) { throw 'ROM package validation failed' }
    }
} finally { Pop-Location }


