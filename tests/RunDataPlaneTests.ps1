$ErrorActionPreference = 'Stop'

$testsDir = $PSScriptRoot
$root = Split-Path -Parent $testsDir
$buildDir = Join-Path $testsDir 'build'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

. (Join-Path $testsDir 'MsvcToolchain.ps1')

$vcvars = Find-VcVars64
if (-not $vcvars) {
    throw 'No vcvars64.bat found.'
}

$exe = Join-Path $buildDir 'DataPlaneTests.exe'
$source = Join-Path $testsDir 'DataPlaneTests.cpp'
$code = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
    '/nologo',
    '/std:c++17',
    '/EHsc',
    '/W4',
    '/utf-8',
    "/I$root",
    "/Fe$exe",
    "/Fo$buildDir\",
    $source
)
if ($code -ne 0) {
    throw "cl.exe failed with exit code $code"
}

& $exe
if ($LASTEXITCODE -ne 0) {
    throw "DataPlaneTests.exe failed with exit code $LASTEXITCODE"
}
