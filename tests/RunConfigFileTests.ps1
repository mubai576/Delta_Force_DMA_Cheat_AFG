$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$vcvars = Find-VcVars64
if (-not $vcvars) { throw 'No standard vcvars64.bat was found.' }
$buildDir = Join-Path $PSScriptRoot 'build\config-file'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$exe = Join-Path $buildDir 'ConfigFileTests.exe'
$compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
    '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/utf-8',
    "/Fe$exe", "/Fo$buildDir\", (Join-Path $PSScriptRoot 'ConfigFileTests.cpp')
)
if ($compileExit -ne 0) { throw "Config test compilation failed: $compileExit" }
$caseDir = Join-Path $buildDir ([guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $caseDir | Out-Null
& $exe $caseDir
if ($LASTEXITCODE -ne 0) { throw "Config tests failed: $LASTEXITCODE" }
Remove-Item -LiteralPath $caseDir
