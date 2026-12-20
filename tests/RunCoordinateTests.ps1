$ErrorActionPreference = 'Stop'

$testsDir = $PSScriptRoot
$root = Split-Path -Parent $testsDir
$buildDir = Join-Path $testsDir 'build'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

$source = Join-Path $testsDir 'CoordinateReaderTests.cpp'
$exe = Join-Path $buildDir 'CoordinateReaderTests.exe'
$obj = Join-Path $buildDir 'CoordinateReaderTests.obj'

$cl = Get-Command cl.exe -ErrorAction SilentlyContinue
if ($null -ne $cl) {
    & cl.exe /nologo /std:c++17 /EHsc /W4 /utf-8 `
        "/I$root\Read" "/Fe$exe" "/Fo$obj" $source
    if ($LASTEXITCODE -ne 0) { throw "cl.exe failed with exit code $LASTEXITCODE" }
} else {
    $vcvarsCandidates = @(
        'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat',
        'C:\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
    )
    if ($env:VSINSTALLDIR) {
        $vcvarsCandidates += (Join-Path $env:VSINSTALLDIR 'VC\Auxiliary\Build\vcvars64.bat')
    }
    $vcvars = $vcvarsCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $vcvars) {
        throw 'cl.exe is not in PATH and no standard vcvars64.bat was found.'
    }
    $command = "call `"$vcvars`" && cl.exe /nologo /std:c++17 /EHsc /W4 /utf-8 /I`"$($root)\Read`" /Fe`"$exe`" /Fo`"$obj`" `"$source`""
    & cmd.exe /d /s /c $command
    if ($LASTEXITCODE -ne 0) { throw "vcvars64/cl.exe failed with exit code $LASTEXITCODE" }
}

& $exe
if ($LASTEXITCODE -ne 0) { throw "CoordinateReaderTests.exe failed with exit code $LASTEXITCODE" }
