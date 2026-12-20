param([string]$ObjectDirectory = '_scratch\armor-display-confirm\obj')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root '_scratch\armor-imgui-tests'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$exe = Join-Path $buildDir 'PlayerArmorImGuiTests.exe'
$obj = Join-Path $buildDir 'PlayerArmorImGuiTests.obj'
$source = Join-Path $PSScriptRoot 'PlayerArmorImGuiTests.cpp'
$objectDir = Join-Path $root $ObjectDirectory
$objects = @('imgui', 'imgui_draw', 'imgui_tables', 'imgui_widgets', 'imgui_freetype') |
    ForEach-Object { Join-Path $objectDir "$_.obj" }
foreach ($object in $objects) {
    if (-not (Test-Path $object)) {
        throw "Missing application ImGui object: $object. Build Release x64 with /p:IntDir=$ObjectDirectory\ first."
    }
}
$vcvars = Find-VcVars64
if (-not $vcvars) { throw 'No standard vcvars64.bat was found.' }
$args = @('/nologo', '/std:c++17', '/EHsc', '/MD', '/W4', '/WX', '/utf-8',
          "/Fe$exe", "/Fo$obj", $source) + $objects + @(
    '/link', '/OPT:REF', "/LIBPATH:$root\..\deps\vcpkg\installed\x64-windows\lib",
    'freetype.lib', 'user32.lib', 'imm32.lib'
)
$compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs $args
if ($compileExit -ne 0) { throw "ImGui armor test compilation failed: $compileExit" }
$oldPath = $env:PATH
try {
    $env:PATH = "$root\x64\Release;$oldPath"
    & $exe
    if ($LASTEXITCODE -ne 0) { throw "ImGui armor tests failed: $LASTEXITCODE" }
} finally {
    $env:PATH = $oldPath
}
