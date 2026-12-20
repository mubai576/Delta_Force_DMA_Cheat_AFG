param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'IntelLocalBackendTests.exe'
$testSource = Join-Path $PSScriptRoot 'IntelLocalBackendTests.c'
$backendSource = Join-Path $PSScriptRoot '../Driver/IntelLocal/intel_local_backend.c'
$stubDirectory = Join-Path $PSScriptRoot 'intel_local_stubs'
$protocolDirectory = Join-Path $PSScriptRoot '../Memory'
if (Get-Command $Compiler -ErrorAction SilentlyContinue) {
    & $Compiler -x c -std=c11 -Wall -Wextra -Werror "-I$stubDirectory" "-I$protocolDirectory" $testSource $backendSource -o $testExecutable
    $compileExit = $LASTEXITCODE
} else {
    $vcvars = Find-VcVars64
    if (-not $vcvars) { throw 'clang++ was not found and no standard vcvars64.bat was found.' }
    $compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
        '/nologo', '/TC', '/std:c11', '/W4', '/WX',
        "/I$stubDirectory", "/I$protocolDirectory",
        "/Fe$testExecutable", "/Fo$buildDirectory\", $testSource, $backendSource
    )
}
if ($compileExit -ne 0) { throw "Intel local backend test compilation failed: $compileExit" }
foreach ($scenario in @('active', 'init-failure', 'inactive', 'zero-cpus', 'thread-failure', 'vendor', 'irql')) {
    & $testExecutable $scenario
    if ($LASTEXITCODE -ne 0) { throw "Intel local backend test '$scenario' failed: $LASTEXITCODE" }
}
