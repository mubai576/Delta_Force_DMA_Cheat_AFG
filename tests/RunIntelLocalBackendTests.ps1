param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'IntelLocalBackendTests.exe'
$testSource = Join-Path $PSScriptRoot 'IntelLocalBackendTests.c'
$backendSource = Join-Path $PSScriptRoot '../Driver/IntelLocal/intel_local_backend.c'
$stubDirectory = Join-Path $PSScriptRoot 'intel_local_stubs'
$protocolDirectory = Join-Path $PSScriptRoot '../Memory'
& $Compiler -x c -std=c11 -Wall -Wextra -Werror "-I$stubDirectory" "-I$protocolDirectory" $testSource $backendSource -o $testExecutable
if ($LASTEXITCODE -ne 0) { throw "Intel local backend test compilation failed: $LASTEXITCODE" }
foreach ($scenario in @('active', 'init-failure', 'inactive', 'zero-cpus', 'thread-failure', 'vendor', 'irql')) {
    & $testExecutable $scenario
    if ($LASTEXITCODE -ne 0) { throw "Intel local backend test '$scenario' failed: $LASTEXITCODE" }
}
