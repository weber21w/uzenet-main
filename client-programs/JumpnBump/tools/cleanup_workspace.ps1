param([switch]$Apply)

# Remove reproducible output only. Keep ROMs, ELF snapshots, measurement data,
# sources, historical baselines, and any file tracked by Git.
$ErrorActionPreference = 'Stop'
$workspace = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$workspacePrefix = $workspace.TrimEnd('\') + '\'
$buildRoot = Join-Path $workspace 'tests/build'
$plan = [Collections.Generic.List[object]]::new()
$tracked = @(git -C $workspace ls-files --full-name)
$repoRoot = (git -C $workspace rev-parse --show-toplevel).Trim()
$trackedAbsolute = @($tracked | ForEach-Object { [IO.Path]::GetFullPath((Join-Path $repoRoot $_)) })

function Add-Disposable([IO.FileSystemInfo]$Item, [string]$Reason) {
    $absolute = [IO.Path]::GetFullPath($Item.FullName)
    if (-not $absolute.StartsWith($workspacePrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Cleanup target escapes workspace: $absolute"
    }
    if ($Item.Attributes -band [IO.FileAttributes]::ReparsePoint) { return }
    if (@($plan | Where-Object { $_.Directory -and $absolute.StartsWith($_.Path.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase) }).Count) { return }
    if ($Item.PSIsContainer) {
        $prefix = $absolute.TrimEnd('\') + '\'
        if (@($trackedAbsolute | Where-Object { $_.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase) }).Count) { return }
        $entries = @(Get-ChildItem -LiteralPath $absolute -Force -Recurse)
        if (@($entries | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }).Count) { return }
        $files = @($entries | Where-Object { -not $_.PSIsContainer })
        $bytes = ($files | Measure-Object -Property Length -Sum).Sum
        $count = $files.Count
    } else {
        if ($absolute -in $trackedAbsolute) { return }
        $bytes = $Item.Length
        $count = 1
    }
    $plan.Add([pscustomobject]@{Path=$absolute; Reason=$Reason; Bytes=[long]$bytes; Files=$count; Directory=[bool]$Item.PSIsContainer})
}

$suites = @(Get-ChildItem -LiteralPath $buildRoot -Directory -Recurse -Force |
    Where-Object { -not ($_.Attributes -band [IO.FileAttributes]::ReparsePoint) })
foreach ($suite in $suites) {
    $core = Join-Path $suite.FullName 'core'
    if ($suite.FullName -notmatch 'reference' -and
        (Test-Path -LiteralPath (Join-Path $core 'cu_avr.c')) -and
        (Test-Path -LiteralPath (Join-Path $core 'cu_types.h'))) {
        Add-Disposable (Get-Item -LiteralPath $core) 'Generated private emulator copy; test tools reconstruct it'
    }
    if ($suite.FullName -notmatch 'reference') {
        $runner = Join-Path $suite.FullName 'runner'
        if (Test-Path -LiteralPath $runner -PathType Leaf) {
            $stream = [IO.File]::OpenRead($runner)
            try { $magic = [byte[]]::new(4); $null = $stream.Read($magic,0,4) } finally { $stream.Dispose() }
            if ([BitConverter]::ToString($magic) -eq '7F-45-4C-46') {
                Add-Disposable (Get-Item -LiteralPath $runner) 'Regenerable native test runner'
            }
        }
    }
}

# A temporary SD directory is disposable only when it contains one ROM and
# an identical retained copy exists outside every temporary SD directory.
$retainedHashes = [Collections.Generic.HashSet[string]]::new()
$retainedRoms = @(Get-ChildItem -LiteralPath (Join-Path $workspace 'default') -File | Where-Object Extension -eq '.uze')
$retainedRoms += @(Get-ChildItem -LiteralPath $buildRoot -File -Filter '*.uze' -Recurse |
    Where-Object { $_.FullName -notmatch '[\\/](sd|core)[\\/]' })
foreach ($rom in $retainedRoms) { $null = $retainedHashes.Add((Get-FileHash -LiteralPath $rom.FullName -Algorithm SHA256).Hash) }
foreach ($suite in $suites) {
    if ($suite.FullName -match 'reference') { continue }
    $sd = Join-Path $suite.FullName 'sd'
    if (-not (Test-Path -LiteralPath $sd -PathType Container)) { continue }
    $contents = @(Get-ChildItem -LiteralPath $sd -Force)
    if ($contents.Count -eq 1 -and -not $contents[0].PSIsContainer -and $contents[0].Extension -eq '.uze') {
        if ($retainedHashes.Contains((Get-FileHash -LiteralPath $contents[0].FullName -Algorithm SHA256).Hash)) {
            Add-Disposable (Get-Item -LiteralPath $sd) 'Temporary SD ROM, byte-identical retained copy verified'
        }
    }
}

foreach ($cache in $suites | Where-Object { $_.Name -eq '__pycache__' -and $_.FullName -notmatch 'reference' }) {
    Add-Disposable $cache 'Python bytecode cache'
}

foreach ($area in @('tools','tests')) {
    $cache = Join-Path $workspace "$area/__pycache__"
    if (Test-Path -LiteralPath $cache -PathType Container) {
        Add-Disposable (Get-Item -LiteralPath $cache) 'Python bytecode cache'
    }
}
$default = Join-Path $workspace 'default'
$release = Get-Content -LiteralPath (Join-Path $workspace 'official-rom.json') -Raw | ConvertFrom-Json
$log = Get-Content -LiteralPath (Join-Path $buildRoot "assembly$($release.build)-build.log")
$link = @($log | Where-Object { $_ -match 'avr-gcc .+ -o JumpnBump\.elf$' })[-1]
if (-not $link) { throw 'Current production link command missing; preserve all objects' }
$activeObjects = @([regex]::Matches($link, '(?<!\S)[\w-]+\.o(?=\s)') | ForEach-Object Value)
$generatedStems = @($activeObjects | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) }) +
    @('JumpnBump','rcproam_spivram_mode','videoModeRcProAm','JnbAudio','JnbUzeNet','uzeboxCore','jnb_bootfs','jnb_diskio')
$activeInputs = @($log | ForEach-Object {
    $match = [regex]::Match($_, '(?:^|\s)-c\s+("[^"]+"|\S+)')
    if ($match.Success) { [IO.Path]::GetFullPath((Join-Path $default $match.Groups[1].Value.Trim('"'))) }
})
$liveSources = @(Get-ChildItem -LiteralPath $workspace -File)
foreach ($area in @('assembly','audio','gameplay','kernel','network','scanlineMixer','videoModeRcProAm')) {
    $liveSources += @(Get-ChildItem -LiteralPath (Join-Path $workspace $area) -File -Recurse)
}
foreach ($file in Get-ChildItem -LiteralPath $default -File) {
    if ($file.Extension -in @('.i','.su') -or ($file.Extension -eq '.o' -and $file.Name -notin $activeObjects)) {
        Add-Disposable $file 'Obsolete compiler output outside the native production link'
    }
    if ($file.Extension -eq '.s' -and $file.BaseName -in $generatedStems -and $file.FullName -notin $activeInputs) {
        $first = Get-Content -LiteralPath $file.FullName -TotalCount 1
        $preprocessed = [regex]::Match($first, '^#\s+\d+\s+"([^\"]+)"')
        $emitted = [regex]::Match($first, '^\s*\.file\s+"([^\"]+)"')
        $hasSource = $false
        if ($preprocessed.Success) {
            $hasSource = Test-Path -LiteralPath (Join-Path $default $preprocessed.Groups[1].Value) -PathType Leaf
        } elseif ($emitted.Success) {
            $hasSource = @($liveSources | Where-Object { $_.Name -eq (Split-Path $emitted.Groups[1].Value -Leaf) }).Count -gt 0
        }
        if ($hasSource) { Add-Disposable $file 'Stale generated assembly; live input is retained and current build does not consume this copy' }
    }
}
foreach ($file in Get-ChildItem -LiteralPath (Join-Path $default 'dep') -File -Filter '*.d') {
    if ($file.BaseName -notin $activeObjects) { Add-Disposable $file 'Dependency output for an object outside the native production link' }
}
$oldSource = Join-Path $workspace 'JumpnBump-PRE.c'
$retainedSource = Join-Path $workspace 'legacy/JumpnBump_PRE_2025-08-25.c'
if ((Test-Path -LiteralPath $oldSource) -and (Test-Path -LiteralPath $retainedSource) -and
    (Get-FileHash -LiteralPath $oldSource).Hash -eq (Get-FileHash -LiteralPath $retainedSource).Hash) {
    Add-Disposable (Get-Item -LiteralPath $oldSource) 'Duplicate historical source; byte-identical copy retained in legacy/'
}

$summary = [pscustomobject]@{
    Applied=[bool]$Apply; Workspace=$workspace; Targets=$plan.Count
    Files=[long](($plan | Measure-Object -Property Files -Sum).Sum)
    Bytes=[long](($plan | Measure-Object -Property Bytes -Sum).Sum)
    Categories=@($plan | Group-Object Reason | ForEach-Object {
        [pscustomobject]@{Reason=$_.Name; Targets=$_.Count; Bytes=[long](($_.Group | Measure-Object Bytes -Sum).Sum)}
    })
}
if ($Apply) {
    $reportPath = Join-Path $workspace 'tests/cleanup_report.json'
    $history = @()
    if (Test-Path -LiteralPath $reportPath) {
        $previous = Get-Content -LiteralPath $reportPath -Raw | ConvertFrom-Json
        $history = @($previous.History | Where-Object { $null -ne $_ })
        $history += [pscustomobject]@{Summary=$previous.Summary;Removed=$previous.Removed;Verification=$previous.Verification}
    }
    foreach ($entry in $plan) {
        # Recheck the absolute boundary immediately before every deletion.
        $resolved = (Resolve-Path -LiteralPath $entry.Path).Path
        if (-not $resolved.StartsWith($workspacePrefix,[StringComparison]::OrdinalIgnoreCase)) { throw "Unsafe cleanup target: $resolved" }
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
    if ($plan.Count) {
        $cumulative = [pscustomobject]@{
            Files=$summary.Files+[long](($history.Summary | Measure-Object Files -Sum).Sum)
            Bytes=$summary.Bytes+[long](($history.Summary | Measure-Object Bytes -Sum).Sum)
        }
        [pscustomobject]@{Summary=$summary; Removed=$plan; Cumulative=$cumulative; History=$history} | ConvertTo-Json -Depth 9 |
            Set-Content -LiteralPath $reportPath -Encoding utf8
    }
} else {
    [pscustomobject]@{Summary=$summary; Planned=$plan} | ConvertTo-Json -Depth 6 |
        Set-Content -LiteralPath (Join-Path $buildRoot 'cleanup-plan.json') -Encoding utf8
}
$summary | ConvertTo-Json -Depth 4
