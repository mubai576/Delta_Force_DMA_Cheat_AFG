param(
    [string]$Compiler = 'clang++'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'MsvcToolchain.ps1')
$testSource = Join-Path $PSScriptRoot 'NamePoolTests.cpp'
$testOutput = Join-Path $env:TEMP ('NamePoolTests-' + [guid]::NewGuid().ToString('N') + '.exe')
$resolvedCompiler = Get-Command $Compiler -ErrorAction SilentlyContinue
if (-not $resolvedCompiler) {
    $llvmCompiler = 'C:\Program Files\LLVM\bin\clang++.exe'
    if (Test-Path $llvmCompiler) {
        $Compiler = $llvmCompiler
        $resolvedCompiler = Get-Item $llvmCompiler
    }
}
if ($resolvedCompiler) {
    & $Compiler -std=c++17 -Wall -Wextra -Werror $testSource -o $testOutput
    $compileExit = $LASTEXITCODE
} else {
    $vcvars = Find-VcVars64
    if (-not $vcvars) { throw 'clang++ was not found and no standard vcvars64.bat was found.' }
    $obj = Join-Path $env:TEMP ('NamePoolTests-' + [guid]::NewGuid().ToString('N') + '.obj')
    $compileExit = Invoke-MsvcCl -VcVars $vcvars -ClArgs @(
        '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/utf-8',
        "/Fe$testOutput", "/Fo$obj", $testSource
    )
}
if ($compileExit -ne 0) { throw "NamePool test compilation failed: $compileExit" }
& $testOutput
if ($LASTEXITCODE -ne 0) { throw "NamePool tests failed: $LASTEXITCODE" }
Write-Host "Test executable: $testOutput"
