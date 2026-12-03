param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'ExactReaderTests.exe'
& $Compiler -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'ExactReaderTests.cpp') -o $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Exact reader test compilation failed: $LASTEXITCODE" }
& $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Exact reader tests failed: $LASTEXITCODE" }
