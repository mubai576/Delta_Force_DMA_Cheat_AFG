[CmdletBinding()]
param(
    [string]$ReferenceSource,
    [string]$VisualStudioRoot = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools',
    [string]$WdkRoot = 'C:\Program Files (x86)\Windows Kits\10',
    [string]$WdkVersion = '10.0.26100.0'
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ([string]::IsNullOrWhiteSpace($ReferenceSource)) {
    $sourceDirectoryName = '01-' + [char]0x6E90 + [char]0x7801
    $ReferenceSource = Join-Path (Join-Path (Split-Path -Parent $projectRoot) 'Intel_sys') $sourceDirectoryName
}
$referenceRoot = (Resolve-Path -LiteralPath $ReferenceSource).Path
$buildRoot = Join-Path $PSScriptRoot 'build'
$stageRoot = Join-Path $buildRoot 'reference'
$protocolPath = Join-Path $projectRoot 'Memory\IntelLocalProtocol.h'
$sourceEntry = Join-Path $referenceRoot 'src\driver.c'
$sourceBatch = Join-Path $referenceRoot 'build.bat'

# The original batch/toolchain uses an ASCII work root. Keep every generated
# input, object, log and SYS under this script's own build directory.
if ($stageRoot -cmatch '[^\x00-\x7F]') {
    throw "The project path must be ASCII for the reference batch: $stageRoot"
}
foreach ($required in @($sourceEntry, $sourceBatch, $protocolPath,
    (Join-Path $VisualStudioRoot 'VC\Auxiliary\Build\vcvarsall.bat'),
    (Join-Path $WdkRoot "Lib\$WdkVersion\km\x64\ntoskrnl.lib"))) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Required build input does not exist: $required"
    }
}

$null = New-Item -ItemType Directory -Path $stageRoot -Force
foreach ($directory in @('inc', 'src')) {
    $destination = Join-Path $stageRoot $directory
    $null = New-Item -ItemType Directory -Path $destination -Force
    Get-ChildItem -LiteralPath (Join-Path $referenceRoot $directory) -Force |
        Copy-Item -Destination $destination -Recurse -Force
}
foreach ($module in @('intel_local_bridge', 'intel_local_backend')) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "$module.c") -Destination (Join-Path $stageRoot "src\$module.c") -Force
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "$module.h") -Destination (Join-Path $stageRoot "inc\$module.h") -Force
}
Copy-Item -LiteralPath $protocolPath -Destination (Join-Path $stageRoot 'inc\IntelLocalProtocol.h') -Force

$entryText = [System.IO.File]::ReadAllText($sourceEntry)
if ($entryText -notmatch 'NTSTATUS\s+DriverEntry\s*\(' -or
    $entryText -notmatch 'BOOLEAN\s+TbsHvInit\s*\(') {
    throw 'Reference driver entry/C ABI does not match the expected source layout.'
}
# Keep the standalone entry name out of the linker's DriverEntry selection.
# The bridge calls only the documented TbsHvInit ABI from its worker.
$utf8 = [System.Text.UTF8Encoding]::new($false)
[System.IO.File]::WriteAllText((Join-Path $stageRoot 'src\driver.c'),
    "#define DriverEntry IntelBackendCoreEntry`r`n" + $entryText, $utf8)

$batchText = [System.IO.File]::ReadAllText($sourceBatch)
$modulePattern = '(?m)^set "MODULES=([^"\r\n]+)"\r?$'
if ([regex]::Matches($batchText, $modulePattern).Count -ne 1 -or
    $batchText -notmatch 'intel-backend\.sys') {
    throw 'Reference build batch does not match the expected module/output layout.'
}
$batchText = [regex]::Replace($batchText, $modulePattern, 'set "MODULES=$1 intel_local_bridge intel_local_backend"')
$batchText = $batchText.Replace('intel-backend.sys', 'intel-local-backend.sys')
[System.IO.File]::WriteAllText((Join-Path $stageRoot 'build.bat'), $batchText,
    [System.Text.Encoding]::ASCII)

# Pass toolchain paths through a private wrapper instead of changing persistent
# environment settings. No signing, service installation or loading is performed.
foreach ($value in @($VisualStudioRoot, $WdkRoot, $WdkVersion, $stageRoot)) {
    if ($value -match '[\r\n"%]') {
        throw 'Build paths and versions must not contain newline, quote or percent characters.'
    }
}
$wrapperPath = Join-Path $buildRoot 'invoke-build.cmd'
$wrapperText = @"
@echo off
setlocal DisableDelayedExpansion
set "VS_PATH=$VisualStudioRoot"
set "WDK_ROOT=$WdkRoot"
set "WDK_VER=$WdkVersion"
call "$stageRoot\build.bat"
exit /b %errorlevel%
"@
[System.IO.File]::WriteAllText($wrapperPath, $wrapperText,
    [System.Text.Encoding]::ASCII)

$logPath = Join-Path $buildRoot 'build.log'
& $env:ComSpec /d /c ('"{0}"' -f $wrapperPath) 2>&1 | Tee-Object -FilePath $logPath
$buildExitCode = $LASTEXITCODE
if ($buildExitCode -ne 0) {
    throw "Intel local driver build failed with exit code $buildExitCode. See $logPath"
}
$stagedImage = Join-Path $stageRoot 'build\intel-local-backend.sys'
$outputImage = Join-Path $buildRoot 'intel-local-backend.sys'
if (-not (Test-Path -LiteralPath $stagedImage -PathType Leaf)) {
    throw "The reference build succeeded without producing $stagedImage"
}
Copy-Item -LiteralPath $stagedImage -Destination $outputImage -Force
$hash = Get-FileHash -LiteralPath $outputImage -Algorithm SHA256
Write-Host "Built unsigned driver: $outputImage"
Write-Host "SHA256: $($hash.Hash)"
