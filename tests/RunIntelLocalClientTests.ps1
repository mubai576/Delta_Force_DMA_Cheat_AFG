param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'IntelLocalClientTests.exe'
$testSource = Join-Path $PSScriptRoot 'IntelLocalClientTests.cpp'
$clientSource = Join-Path $PSScriptRoot '../Memory/IntelLocalClient.cpp'
& $Compiler -std=c++17 -Wall -Wextra -Werror -DWIN32_LEAN_AND_MEAN -DNOMINMAX $testSource $clientSource -o $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Intel local client test compilation failed: $LASTEXITCODE" }
& $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Intel local client tests failed: $LASTEXITCODE" }
