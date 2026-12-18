param(
    [ValidateSet('sfa2','uzespy')][string]$Client = 'sfa2',
    [string]$Distribution = 'Ubuntu-22.04',
    [switch]$Headless
)
$ErrorActionPreference = 'Stop'
$scriptPath = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot 'run-local-test.sh')).Replace('\','/')
$linuxPath = & wsl.exe -d $Distribution -- wslpath -a -u $scriptPath
if ($LASTEXITCODE -ne 0) { throw 'Cannot translate launcher path into WSL' }
$arguments = @('-d', $Distribution, '--', 'bash', ($linuxPath | Out-String).Trim(), '--client', $Client)
if ($Headless) { $arguments += '--headless' }
& wsl.exe @arguments
exit $LASTEXITCODE
