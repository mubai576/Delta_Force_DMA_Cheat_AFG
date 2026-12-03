param(
    [string]$Compiler = 'clang++'
)
$ErrorActionPreference = 'Stop'
$testSource = Join-Path $PSScriptRoot 'NamePoolTests.cpp'
$testOutput = Join-Path $env:TEMP ('NamePoolTests-' + [guid]::NewGuid().ToString('N') + '.exe')
$resolvedCompiler = Get-Command $Compiler -ErrorAction SilentlyContinue
if (-not $resolvedCompiler) {
    $llvmCompiler = 'C:\Program Files\LLVM\bin\clang++.exe'
    if (Test-Path $llvmCompiler) { $Compiler = $llvmCompiler }
    else { throw 'clang++ was not found. Pass -Compiler with the C++ compiler path.' }
}
& $Compiler -std=c++17 -Wall -Wextra -Werror $testSource -o $testOutput
if ($LASTEXITCODE -ne 0) { throw "NamePool test compilation failed: $LASTEXITCODE" }
& $testOutput
if ($LASTEXITCODE -ne 0) { throw "NamePool tests failed: $LASTEXITCODE" }
Write-Host "Test executable: $testOutput"
