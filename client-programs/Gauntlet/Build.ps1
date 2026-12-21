param([switch]$Capture, [switch]$Test, [string]$Python)
$ErrorActionPreference = 'Stop'
if (-not $Python) {
    $bundledPython = Join-Path $env:USERPROFILE '.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
    if (Test-Path -LiteralPath $bundledPython) { $Python = $bundledPython }
    else { $Python = 'python' }
}
Push-Location $PSScriptRoot
try {
    $buildArgs = @('tools/build.py')
    if ($Capture) { $buildArgs += '--capture' }
    & $Python @buildArgs
    if ($LASTEXITCODE -ne 0) { throw 'Gauntlet build failed' }
    if ($Test) {
        & $Python tools/check_level_art.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet enemy CHR checks failed' }
        & $Python tools/check_frontend.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet title and selection checks failed' }
        & $Python tools/check_menu_gameplay.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet pause, stun and firing checks failed' }
        & $Python tools/check_routes.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet route-map checks failed' }
        & $Python tools/check_characters.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet character checks failed' }
        & $Python tools/check_startup.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet single-player startup checks failed' }
        & $Python tools/check_startup.py --listen
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet unpaired UART startup checks failed' }
        & $Python tools/check_emulator.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet emulator checks failed' }
        & $Python tools/check_ai_reference.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet NES pursuit/generation reference checks failed' }
        & $Python tools/check_pursuit.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet pursuit, shared slots and corridor checks failed' }
        & $Python tools/check_seams.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet horizontal seam traversal checks failed' }
        & $Python tools/check_floor_switches.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet pressure plate and visible floor checks failed' }
        & $Python tools/check_monsters.py --player
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet player checks failed' }
        & $Python tools/check_av.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet animation/audio checks failed' }
        & $Python tools/check_combat_reference.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet NES combat reference checks failed' }
        & $Python tools/check_class_combat.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet class combat checks failed' }
        & $Python tools/check_combat.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet combat/sample/error checks failed' }
        & $Python tools/check_demons.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet ghost and demon checks failed' }
        & $Python tools/check_progression.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet treasure progression and timer checks failed' }
        & $Python tools/check_timer_stress.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet timer and incremental scrolling checks failed' }
        & $Python tools/check_timer_stress.py --classes 2 2
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet Wizard projectile timing checks failed' }
        & $Python tools/check_elf.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet elf/exit checks failed' }
        & $Python tools/check_coop.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet co-op checks failed' }
        & $Python tools/check_online_avr.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet Uzenet AVR checks failed' }
        & $Python tools/check_levels.py
        if ($LASTEXITCODE -ne 0) { throw 'Gauntlet all-level checks failed' }
    }
} finally { Pop-Location }
