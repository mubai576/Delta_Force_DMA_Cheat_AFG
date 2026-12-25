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

# Runtime files required by the application's ATKF1 backend:
#   atkf1.dll                  -> atkf1d.exe client library (pipe/QUIC)
#   leechcore_device_atkf1.dll -> LeechCore device provider loaded by leechcore.dll
#   msquic.dll                 -> required only for atkf1://quic=... device specs
$runtimeFiles = @('atkf1.dll', 'leechcore_device_atkf1.dll', 'msquic.dll')
foreach ($name in $runtimeFiles) {
    $sourcePath = Join-Path $Source $name
    if (-not (Test-Path -LiteralPath $sourcePath -PathType Leaf)) {
        throw "Missing ATKF1 runtime file: $sourcePath"
    }
    Copy-Item -LiteralPath $sourcePath -Destination (Join-Path $Destination $name) -Force
    Write-Host "Copied $name -> $Destination"
}

# Keep the application's newer leechcore.dll/VMM.dll; ATKF1 ships the same LeechCore
# 2.23.5 family, and the adapter is built against those headers.
Write-Host "ATKF1 runtime synced. Start atkf1d.exe before using --backend atkf1."
