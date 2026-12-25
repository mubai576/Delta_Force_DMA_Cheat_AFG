$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root '_scratch\radar-server-tests'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$exe = Join-Path $buildDir 'RadarServer.exe'
$vcvars = Find-VcVars64
if (-not $vcvars) { throw 'No standard vcvars64.bat was found.' }
$deps = Join-Path (Split-Path -Parent $root) 'deps\vcpkg\installed\x64-windows'
$compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
    '/nologo', '/std:c++17', '/EHsc', '/utf-8', '/W4', '/WX',
    '/I', (Join-Path $root 'Radar'),
    '/I', (Join-Path $deps 'include'),
    "/Fe$exe", "/Fo$buildDir\",
    (Join-Path $root 'Server\RadarServer.cpp'),
    '/link', "/LIBPATH:$(Join-Path $deps 'lib')", 'libz.lib', 'ws2_32.lib'
)
if ($compileExit -ne 0) { throw "RadarServer compilation failed: $compileExit" }
$zlibDll = Join-Path $deps 'bin\libz.dll'
if (Test-Path $zlibDll) { Copy-Item $zlibDll (Join-Path $buildDir 'libz.dll') -Force }
& python (Join-Path $PSScriptRoot 'RadarServerIntegrationTest.py') --server $exe --web-root (Join-Path $root 'web')
if ($LASTEXITCODE -ne 0) { throw "RadarServer integration tests failed: $LASTEXITCODE" }
