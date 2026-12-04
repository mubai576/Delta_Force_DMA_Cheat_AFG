param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'LocalScatterTests.exe'
& $Compiler -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'LocalScatterTests.cpp') -o $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Local scatter test compilation failed: $LASTEXITCODE" }
& $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Local scatter tests failed: $LASTEXITCODE" }
