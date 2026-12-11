param([string]$Python='python3',[string]$UzeboxRoot='C:/uzebox-master',[string]$UzenetRoot='C:/uzenet-master')
$ErrorActionPreference='Stop'
$taskAvr='C:\Program Files (x86)\Atmel\Studio\7.0\toolchain\avr8\avr8-gnu-toolchain\bin'
$env:PATH="$taskAvr;C:\msys\bin;$env:PATH"
$UzeboxRoot=[IO.Path]::GetRelativePath("$PSScriptRoot/default",$UzeboxRoot).Replace('\','/')
$UzenetRoot=[IO.Path]::GetRelativePath("$PSScriptRoot/default",$UzenetRoot).Replace('\','/')
Push-Location "$PSScriptRoot/default"
try {
    & make "PYTHON=$Python" "UZEBOX_ROOT=$UzeboxRoot" "UZENET_ROOT=$UzenetRoot" all
    if($LASTEXITCODE){throw "Build failed ($LASTEXITCODE)"}
} finally {Pop-Location}
