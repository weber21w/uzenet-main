param([switch]$Apply)
$ErrorActionPreference = 'Stop'
$taskProjectRoot = [IO.Path]::GetFullPath((Split-Path $PSScriptRoot -Parent)).TrimEnd('\')
$taskNativeRoot = Join-Path $taskProjectRoot 'default\native'
$taskHeading = Get-Content -LiteralPath (Join-Path $taskProjectRoot 'README.md') -TotalCount 1
if ($taskHeading -notmatch 'local build (\d+); published build (\d+)') { throw 'Cannot identify protected builds.' }
$taskCurrentBuild = [int]$Matches[1]
$taskPublishedBuild = [int]$Matches[2]
$taskRetainedDirectories = @('kernel', "publish$taskPublishedBuild")
foreach ($taskBuild in @($taskCurrentBuild, ($taskCurrentBuild - 1), $taskPublishedBuild)) {
    $taskArchives = @(Get-ChildItem -LiteralPath $taskNativeRoot -Directory | Where-Object { $_.Name -match "^iteration\d+-build$taskBuild`$" })
    if ($taskArchives.Count -ne 1) { throw "Expected one archive for protected build $taskBuild." }
    $taskRetainedDirectories += $taskArchives[0].Name
}
$taskProtectedFiles = @('default\JOUST78.UZE','default\JOUST78.elf','default\JOUST78.hex','default\audio-complete\JOUST.SFX')
$taskHashes = @{}
foreach ($taskRelative in $taskProtectedFiles) {
    $taskHashes[$taskRelative] = (Get-FileHash -LiteralPath (Join-Path $taskProjectRoot $taskRelative) -Algorithm SHA256).Hash
}
$taskPlan = [Collections.Generic.List[object]]::new()
function Add-TaskCleanupItem([IO.FileSystemInfo]$Item, [string]$AllowedRoot, [string]$Reason) {
    $taskResolvedRoot = [IO.Path]::GetFullPath((Resolve-Path -LiteralPath $AllowedRoot).Path).TrimEnd('\')
    $taskResolvedPath = [IO.Path]::GetFullPath((Resolve-Path -LiteralPath $Item.FullName).Path)
    if (-not $taskResolvedPath.StartsWith($taskResolvedRoot + '\', [StringComparison]::OrdinalIgnoreCase)) { throw "Unsafe cleanup target: $taskResolvedPath" }
    if ($Item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Refusing cleanup through link: $taskResolvedPath" }
    if ($Item.PSIsContainer) {
        $taskChildren = @(Get-ChildItem -LiteralPath $taskResolvedPath -Recurse -Force)
        if ($taskChildren | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }) { throw "Linked child in cleanup target: $taskResolvedPath" }
        $taskFiles = @($taskChildren | Where-Object { -not $_.PSIsContainer })
        $taskBytes = ($taskFiles | Measure-Object Length -Sum).Sum
        $taskCount = $taskFiles.Count
    } else { $taskBytes = $Item.Length; $taskCount = 1 }
    $taskPlan.Add([pscustomobject]@{Path=$taskResolvedPath; AllowedRoot=$taskResolvedRoot; Directory=[bool]$Item.PSIsContainer; Files=$taskCount; Bytes=[long]$taskBytes; Reason=$Reason})
}
foreach ($taskDirectory in Get-ChildItem -LiteralPath $taskNativeRoot -Directory -Force) {
    if ($taskDirectory.Name -notin $taskRetainedDirectories) { Add-TaskCleanupItem $taskDirectory $taskNativeRoot 'Superseded build or disposable test run' }
}
$taskNativeNames = @('JOUST78.elf','JOUST78.hex','JOUST78.map','size.txt','sram_budget.txt','video_config.h','native_symbols.h','network-source-sha256.txt','packrom.log')
foreach ($taskFile in Get-ChildItem -LiteralPath $taskNativeRoot -File -Force) {
    if ($taskFile.Name -in $taskNativeNames -or $taskFile.Extension -eq '.json' -or $taskFile.Name -match '_preview\.png$|_video_check\.txt$') { continue }
    Add-TaskCleanupItem $taskFile $taskNativeRoot 'Regenerable compiler output, fixture, or raw capture'
}
$taskDefaultRoot = Join-Path $taskProjectRoot 'default'
foreach ($taskDirectory in Get-ChildItem -LiteralPath $taskDefaultRoot -Directory -Force) {
    if ($taskDirectory.Name -eq 'native' -or $taskDirectory.Name -match '^(audio|arcade)' -or $taskDirectory.Name -eq 'rom-audio') { continue }
    Add-TaskCleanupItem $taskDirectory $taskDefaultRoot 'Old deployment, build variant, or visual experiment'
}
foreach ($taskFile in Get-ChildItem -LiteralPath $taskDefaultRoot -File -Force) {
    if ($taskFile.Name -eq 'JOUST78-local.UZE' -or $taskFile.Name -eq 'browser-source.tar.gz' -or $taskFile.Name -match '^browser.*\.(png|log)$') {
        Add-TaskCleanupItem $taskFile $taskDefaultRoot 'Superseded local ROM or browser diagnostic capture'
    }
}
# The old demo remains a source checkout. Only compiled objects, dependency
# files, Python caches and the explicitly named generated test binaries go.
$taskCheckoutRoots = @($taskProjectRoot, 'C:\uzebox-master\demos\Joust')
foreach ($taskCheckoutRoot in $taskCheckoutRoots) {
    if (-not (Test-Path -LiteralPath $taskCheckoutRoot -PathType Container)) { continue }
    $taskScanRoots = @($taskCheckoutRoot)
    foreach ($taskSub in @('src','uzebox','tests','tools','include','generated')) {
        $taskSubPath = Join-Path $taskCheckoutRoot $taskSub
        if (Test-Path -LiteralPath $taskSubPath -PathType Container) { $taskScanRoots += $taskSubPath }
    }
    foreach ($taskScanRoot in $taskScanRoots) {
        $taskItems = @(Get-ChildItem -LiteralPath $taskScanRoot -Force)
        if ($taskScanRoot -ne $taskCheckoutRoot) { $taskItems = @(Get-ChildItem -LiteralPath $taskScanRoot -Force -Recurse) }
        foreach ($taskItem in $taskItems) {
            if ($taskItem.PSIsContainer -and $taskItem.Name -eq '__pycache__') { Add-TaskCleanupItem $taskItem $taskCheckoutRoot 'Python cache' }
            elseif (-not $taskItem.PSIsContainer -and $taskItem.FullName -notmatch '[\\/]__pycache__[\\/]' -and ($taskItem.Extension -in @('.o','.d','.su','.pyc','.pyo') -or $taskItem.Name -in @('joust7800_tests','joust7800_tests.exe'))) {
                Add-TaskCleanupItem $taskItem $taskCheckoutRoot 'Compiled object, dependency file, or generated test executable'
            }
        }
    }
}
$taskReportPath = Join-Path $taskNativeRoot 'cleanup-2026-10-31.json'
$taskReport = [ordered]@{Applied=[bool]$Apply; CurrentBuild=$taskCurrentBuild; RetainedNativeDirectories=$taskRetainedDirectories; RemovedFiles=($taskPlan | Measure-Object Files -Sum).Sum; RemovedBytes=($taskPlan | Measure-Object Bytes -Sum).Sum; ProtectedSha256=$taskHashes; Items=@($taskPlan.ToArray())}
if ($Apply) {
    foreach ($taskItem in $taskPlan) {
        # Recheck the exact absolute target immediately before each deletion.
        $taskNow = [IO.Path]::GetFullPath((Resolve-Path -LiteralPath $taskItem.Path).Path)
        if (-not $taskNow.StartsWith($taskItem.AllowedRoot + '\', [StringComparison]::OrdinalIgnoreCase)) { throw "Target escaped its cleanup root: $taskNow" }
        Remove-Item -LiteralPath $taskNow -Recurse -Force
    }
    foreach ($taskRelative in $taskProtectedFiles) {
        if ((Get-FileHash -LiteralPath (Join-Path $taskProjectRoot $taskRelative) -Algorithm SHA256).Hash -ne $taskHashes[$taskRelative]) { throw "Protected artifact changed: $taskRelative" }
    }
    $taskReport | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $taskReportPath -Encoding utf8
}
[pscustomobject]@{Applied=[bool]$Apply; Targets=$taskPlan.Count; Files=$taskReport.RemovedFiles; ReclaimedMiB=[math]::Round($taskReport.RemovedBytes/1MB,2); RetainedBuilds="$taskCurrentBuild, $($taskCurrentBuild-1), $taskPublishedBuild"; ProtectedHashesVerified=[bool]$Apply} | Format-List
