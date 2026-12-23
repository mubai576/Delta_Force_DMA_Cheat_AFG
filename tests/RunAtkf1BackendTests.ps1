param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'Atkf1BackendTests.exe'
$testSource = Join-Path $PSScriptRoot 'Atkf1BackendTests.cpp'
$backendSource = Join-Path $PSScriptRoot '../Memory/Atkf1Backend.cpp'
if (Get-Command $Compiler -ErrorAction SilentlyContinue) {
    & $Compiler -std=c++17 -Wall -Wextra -Werror -DWIN32_LEAN_AND_MEAN -DNOMINMAX $testSource $backendSource -o $testExecutable
    $compileExit = $LASTEXITCODE
} else {
    $vcvars = Find-VcVars64
    if (-not $vcvars) { throw 'clang++ was not found and no standard vcvars64.bat was found.' }
    $compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
        '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/utf-8',
        '/DWIN32_LEAN_AND_MEAN', '/DNOMINMAX',
        "/Fe$testExecutable", "/Fo$buildDirectory\", $testSource, $backendSource
    )
}
if ($compileExit -ne 0) { throw "ATKF1 backend test compilation failed: $compileExit" }
& $testExecutable
if ($LASTEXITCODE -ne 0) { throw "ATKF1 backend tests failed: $LASTEXITCODE" }
