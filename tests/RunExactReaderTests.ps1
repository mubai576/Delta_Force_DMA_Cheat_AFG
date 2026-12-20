param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'ExactReaderTests.exe'
$testSource = Join-Path $PSScriptRoot 'ExactReaderTests.cpp'
if (Get-Command $Compiler -ErrorAction SilentlyContinue) {
    & $Compiler -std=c++17 -Wall -Wextra -Werror $testSource -o $testExecutable
    $compileExit = $LASTEXITCODE
} else {
    $vcvars = Find-VcVars64
    if (-not $vcvars) { throw 'clang++ was not found and no standard vcvars64.bat was found.' }
    $obj = Join-Path $buildDirectory 'ExactReaderTests.obj'
    $compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
        '/nologo', '/std:c++17', '/EHsc', '/W4', '/utf-8',
        "/Fe$testExecutable", "/Fo$obj", $testSource
    )
}
if ($compileExit -ne 0) { throw "Exact reader test compilation failed: $compileExit" }
& $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Exact reader tests failed: $LASTEXITCODE" }
