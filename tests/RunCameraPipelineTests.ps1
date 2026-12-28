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

$exe = Join-Path $buildDir 'CameraPipelineTests.exe'
$sources = @(
    (Join-Path $testsDir 'CameraPipelineTests.cpp'),
    (Join-Path $root 'Acquisition\Pipelines\CameraPipeline.cpp'),
    (Join-Path $root 'App\ObservationAccess.cpp'),
    (Join-Path $root 'App\ObservationRuntime.cpp'),
    (Join-Path $root 'Game\Readers\CameraReader.cpp')
)
$clArgs = @(
    '/nologo',
    '/std:c++17',
    '/EHsc',
    '/W4',
    '/WX',
    '/utf-8',
    "/I$root",
    "/Fe$exe",
    "/Fo$buildDir\"
) + $sources
$code = Invoke-MsvcCl -VcVars $vcvars -ClArgs $clArgs
if ($code -ne 0) {
    throw "cl.exe failed with exit code $code"
}

& $exe
if ($LASTEXITCODE -ne 0) {
    throw "CameraPipelineTests.exe failed with exit code $LASTEXITCODE"
}
