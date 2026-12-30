$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root '_scratch\atk-vmexit-wire-tests'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$exe = Join-Path $buildDir 'AtkVmExitWireTests.exe'
$vcvars = Find-VcVars64
if (-not $vcvars) { throw 'No standard vcvars64.bat was found.' }
$compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
    '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/utf-8',
    "/Fe$exe", "/Fo$buildDir\", (Join-Path $PSScriptRoot 'AtkVmExitWireTests.cpp')
)
if ($compileExit -ne 0) {
    throw "ATK VMEXIT wire test compilation failed: $compileExit"
}
& $exe
if ($LASTEXITCODE -ne 0) {
    throw "ATK VMEXIT wire tests failed: $LASTEXITCODE"
}
