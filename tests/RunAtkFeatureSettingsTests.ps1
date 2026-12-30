$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root '_scratch\atk-feature-settings-tests'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$exe = Join-Path $buildDir 'AtkFeatureSettingsTests.exe'
$vcvars = Find-VcVars64
if (-not $vcvars) { throw 'No standard vcvars64.bat was found.' }
$compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
    '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/utf-8',
    "/Fe$exe", "/Fo$buildDir\", (Join-Path $PSScriptRoot 'AtkFeatureSettingsTests.cpp')
)
if ($compileExit -ne 0) {
    throw "ATK feature settings test compilation failed: $compileExit"
}
& $exe
if ($LASTEXITCODE -ne 0) {
    throw "ATK feature settings tests failed: $LASTEXITCODE"
}
