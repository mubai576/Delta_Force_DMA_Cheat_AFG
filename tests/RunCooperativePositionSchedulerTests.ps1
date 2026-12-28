param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$buildDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'CooperativePositionSchedulerTests.exe'
$testSource = Join-Path $PSScriptRoot 'CooperativePositionSchedulerTests.cpp'
$root = Split-Path -Parent $PSScriptRoot
$directxInclude = 'C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Include'
$directxLib = 'C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Lib\x64'
$includeArgs = @(
    "/I$root\Imgui\backends",
    "/I$root\Physx 4.1\include",
    "/I$root\Imgui\libs\freetype\include",
    "/I$directxInclude"
)
if (Get-Command $Compiler -ErrorAction SilentlyContinue) {
    & $Compiler -std=c++17 -O2 -Wall -Wextra -Werror `
        -ffunction-sections '-Wl,--gc-sections' `
        -I"$root\Imgui\backends" "-I$root\Physx 4.1\include" `
        "-I$root\Imgui\libs\freetype\include" "-I$directxInclude" `
        $testSource -o $testExecutable
    $compileExit = $LASTEXITCODE
} else {
    $vcvars = Find-VcVars64
    if (-not $vcvars) { throw 'clang++ was not found and no standard vcvars64.bat was found.' }
    $clArgs = @(
        '/nologo', '/std:c++17', '/O2', '/EHsc', '/W3', '/utf-8',
        '/Gy'
    ) + $includeArgs + @(
        "/Fe$testExecutable", "/Fo$buildDirectory\", $testSource,
        '/link', '/OPT:REF', "/LIBPATH:$directxLib"
    )
    $compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs $clArgs
}
if ($compileExit -ne 0) { throw "cooperative scheduler test compilation failed: $compileExit" }
& $testExecutable
if ($LASTEXITCODE -ne 0) { throw "cooperative scheduler tests failed: $LASTEXITCODE" }
