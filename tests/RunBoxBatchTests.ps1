param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'BoxBatchTests.exe'
$testSource = Join-Path $PSScriptRoot 'BoxBatchTests.cpp'
if (Get-Command $Compiler -ErrorAction SilentlyContinue) {
    & $Compiler -std=c++17 -Wall -Wextra -Werror -DWIN32_LEAN_AND_MEAN -DNOMINMAX $testSource -o $testExecutable
    $compileExit = $LASTEXITCODE
} else {
    $vcvars = Find-VcVars64
    if (-not $vcvars) { throw 'clang++ was not found and no standard vcvars64.bat was found.' }
    $obj = Join-Path $buildDirectory 'BoxBatchTests.obj'
    $compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
        '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/utf-8',
        '/DWIN32_LEAN_AND_MEAN', '/DNOMINMAX',
        "/Fe$testExecutable", "/Fo$obj", $testSource
    )
}
if ($compileExit -ne 0) { throw "Box batch test compilation failed: $compileExit" }
& $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Box batch tests failed: $LASTEXITCODE" }
