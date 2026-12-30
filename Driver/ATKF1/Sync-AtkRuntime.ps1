[CmdletBinding()]
param(
    [string]$Source = 'D:\Project\driver\ATKF1\build\user',
    [string]$Destination
)

$ErrorActionPreference = 'Stop'
if (-not $Destination) {
    $root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
    $Destination = Join-Path $root 'x64\Release'
}
if (-not (Test-Path -LiteralPath $Destination -PathType Container)) {
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
}

# Runtime files required by the application's ATK backend:
#   ATK.dll                  -> ATK user-mode client library (pipe/QUIC/L2)
#   ATKd.exe                 -> local agent; must forward the latest
#                               ATK_WCMD_PROTECT_CTRL/STATUS commands
#   leechcore_device_atk.dll -> LeechCore device provider loaded by leechcore.dll
#   msquic.dll               -> required for atk://quic=... device specs
$runtimeFiles = @('ATK.dll', 'ATKd.exe', 'leechcore_device_atk.dll', 'msquic.dll')
foreach ($name in $runtimeFiles) {
    $sourcePath = Join-Path $Source $name
    if (-not (Test-Path -LiteralPath $sourcePath -PathType Leaf)) {
        throw "Missing ATK runtime file: $sourcePath"
    }
    Copy-Item -LiteralPath $sourcePath -Destination (Join-Path $Destination $name) -Force
    Write-Host "Copied $name -> $Destination"
}

# Remove stale pre-rename ATKF1 runtime DLLs from the destination.
foreach ($legacy in @('atkf1.dll', 'leechcore_device_atkf1.dll')) {
    $legacyPath = Join-Path $Destination $legacy
    if (Test-Path -LiteralPath $legacyPath -PathType Leaf) {
        Remove-Item -LiteralPath $legacyPath -Force
        Write-Host "Removed legacy $legacy from $Destination"
    }
}

# Keep the application's newer leechcore.dll/VMM.dll; ATK ships the same
# LeechCore family, and the adapter is built against those headers.
Write-Host "ATK runtime synced. Start ATKd.exe before using --backend atk."
