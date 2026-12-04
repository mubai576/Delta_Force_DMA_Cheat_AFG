[CmdletBinding()]
param(
    [string]$MSBuild = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe',
    [switch]$WithoutDmaRuntime
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$outputName = if ($WithoutDmaRuntime) { 'x64\LocalBackendRelease' } else { 'x64\DualBackendRelease' }
$output = Join-Path $root $outputName
if ($WithoutDmaRuntime) {
    foreach ($name in @('vmm.dll','leechcore.dll')) {
        $existingRuntime = Join-Path $output $name
        if (Test-Path -LiteralPath $existingRuntime -PathType Leaf) {
            throw "Local-only output already contains a DMA library: $existingRuntime. Use the default dual-backend build for this directory."
        }
    }
}
$intermediate = Join-Path $output 'obj'
$solution = Join-Path $root 'AFG-Cheat-SJZ.sln'
$log = Join-Path $root 'dual-backend-build.log'
& $MSBuild $solution -p:Configuration=Release -p:Platform=x64 "-p:OutDir=$output\" "-p:IntDir=$intermediate\" -m -nologo -verbosity:minimal "-flp:logfile=$log;verbosity=normal;encoding=UTF-8"
if ($LASTEXITCODE -ne 0) { throw "Application build failed: $LASTEXITCODE" }
$originalOutput = Join-Path $root 'x64\Release'
$runtimeNames = @('qrencode.dll','libz.dll','freetype.dll','PhysX.dll','PhysXCommon.dll',
    'PhysXCooking.dll','PhysXFoundation.dll','bz2.dll','libpng16.dll','brotlicommon.dll','brotlidec.dll')
if (-not $WithoutDmaRuntime) { $runtimeNames += @('vmm.dll','leechcore.dll') }
foreach ($name in $runtimeNames) {
    $source = Join-Path $originalOutput $name
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Runtime dependency missing: $source" }
    Copy-Item -LiteralPath $source -Destination (Join-Path $output $name) -Force
}
Write-Host "Built selector: $(Join-Path $output 'AFG-Cheat-SJZ.exe')"
Write-Host 'Original x64\Release executable and the Intel reference driver are unchanged.'
