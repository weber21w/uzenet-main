param([switch]$WithIntro)
$ErrorActionPreference = 'Stop'
$wslDistro = if ($env:MK_WSL_DISTRO) { $env:MK_WSL_DISTRO } else { 'Ubuntu-22.04' }
Set-Location $PSScriptRoot
$pythonExe = $env:PYTHON
if (-not $pythonExe) { $pythonExe = Join-Path $env:USERPROFILE '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe' }
if (-not (Test-Path -LiteralPath $pythonExe)) { throw 'Set PYTHON to Python with NumPy and Pillow installed.' }
foreach ($script in @('capture_assets','capture_walks','capture_physics','capture_frontend','capture_bosses','probe_boss_casts','probe_boss_bursts','probe_skull_contacts','export_skull_reference','capture_combat','capture_endings','capture_movement','capture_sequences','capture_mechanics','capture_strikes','capture_arenas','capture_scroll','export_actors','export_combat','export_endings','export_movement','export_sequences','export_mechanics','export_strikes','export_blood','export_pose_directory','export_hud','export_continue','export_fatalities','export_frontend','capture_close','export_close','export_close_windows','capture_dynamics','export_throws','export_audio','export_bosses','export_frontend','export_audio','export_world','export_scroll','compress_world_rows','export_commercial','check_extraction','export_physics','probe_contacts','probe_hitstop','export_contacts','export_special_rules','export_dynamics','probe_slide','probe_slide_block','export_slide','capture_throw_victims','export_throw_victims','pack_throw_victims','probe_endurance','export_endurance','probe_ring','probe_ring_commands','export_ring','export_boss_timing','export_fatal_sprites','probe_teleport','probe_teleport_contacts','export_teleport','export_directional_jumps','capture_reported_fixes','export_combat_art_fixes','prepare_recovery','probe_recovery','export_recovery','install_recovery','export_pit_fixes','export_fatal_cache','build_actors','check_fatal_cache','check_fighter_loading','check_teleport','check_three_mixer','check_audio_stream','check_loading','check_retained_scroll','check_world','check_single','check_select_reveal','check_challenger','check_audio_menu','check_rounds','check_finish_transition','check_recovery','check_recovery_render','check_finishers','check_hidden_roster','check_reptile','check_boss_moves','check_hitstop','check_close_special','check_dynamics','check_throw_roots','check_throw_art','check_slide','check_endurance','check_ring','check_match_flow','check_punch_blood')) {
    if ($script -eq 'build_actors' -and $WithIntro) { & $pythonExe tools/build_actors.py --with-intro }
    else { & $pythonExe "tools/$script.py" }
    if ($LASTEXITCODE) { throw "$script failed; demo not published." }
}
& $pythonExe tools/check_pacing.py
if ($LASTEXITCODE) { throw 'Gameplay pacing verification failed; demo not published.' }
if ($WithIntro) { foreach ($mode in @('', '--skip','--pressure')) {
    & $pythonExe tools/check_commercial.py $mode
    if ($LASTEXITCODE) { throw "Commercial $mode check failed; demo not published." }
}
}
if ((Get-Content build/actors/build.json -Raw | ConvertFrom-Json).network_enabled) {
    $networkTest = ((& wsl -d $wslDistro -- wslpath -a ((Join-Path $PSScriptRoot 'tools/check_network_game.py').Replace('\','/'))) | Out-String).Trim()
    if ($LASTEXITCODE -or -not $networkTest) { throw 'Cannot resolve the WSL network test path.' }
    & wsl -d $wslDistro -- python3 $networkTest
    if ($LASTEXITCODE) { throw 'Uzenet integration verification failed; demo not published.' }
    foreach ($route in @('relay','direct')) {
        & wsl -d $wslDistro -- env "MK_NET_SOCKET=$route" python3 $networkTest
        if ($LASTEXITCODE) { throw "Uzenet live $route verification failed; demo not published." }
    }
}
New-Item -ItemType Directory -Force default | Out-Null
& $pythonExe tools/publish_actors.py
if ($LASTEXITCODE) { throw "Publication verification failed." }
# The copied emulator is retained in default.
if (-not (Test-Path default/config.cfg)) {
    Set-Content default/config.cfg "SpiRamPagesMode=8`nFrameMerge=0`nRenderPath=3`nFrameRateLimiter=1`nDisplayGameOnly=1`nAudioMasterVolume=100"
}
Write-Host 'Verified independent fighter demo published. Run RunActors.cmd.'



