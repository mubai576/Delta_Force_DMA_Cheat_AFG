$ErrorActionPreference = 'Stop'

$root = [System.IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
$violations = [System.Collections.Generic.List[string]]::new()

function Add-Violation {
    param([string]$Message)
    $violations.Add($Message)
}

function Test-PathWithin {
    param(
        [string]$Path,
        [string]$Directory
    )
    $directoryWithSeparator = $Directory.TrimEnd('\', '/') +
        [System.IO.Path]::DirectorySeparatorChar
    return $Path.StartsWith(
        $directoryWithSeparator,
        [System.StringComparison]::OrdinalIgnoreCase)
}

$coreRoot = Join-Path $root 'Core'
$dataRoot = Join-Path $root 'Data'
$allowedRoots = @($coreRoot, $dataRoot)
$sourceExtensions = @('.h', '.hpp', '.cpp')

$dataSources = Get-ChildItem -Path @($coreRoot, $dataRoot) -Recurse -File |
    Where-Object { $sourceExtensions -contains $_.Extension }

foreach ($source in $dataSources) {
    $relative = $source.FullName.Substring($root.Length).TrimStart('\', '/')
    $text = Get-Content -LiteralPath $source.FullName -Raw -Encoding UTF8

    $includePattern = '(?m)^\s*#\s*include\s*"([^"]+)"'
    foreach ($match in [regex]::Matches($text, $includePattern)) {
        $include = $match.Groups[1].Value
        $resolved = [System.IO.Path]::GetFullPath(
            (Join-Path $source.DirectoryName $include))
        $allowed = $false
        foreach ($allowedRoot in $allowedRoots) {
            if ((Test-PathWithin -Path $resolved -Directory $allowedRoot)) {
                $allowed = $true
                break
            }
        }
        if (-not $allowed) {
            Add-Violation "${relative}: quoted include escapes Core/Data: $include"
        }
    }

    $forbiddenPattern =
        '(?i)\b(VMMDLL_|DmaData|AtkChain|AtkThreadXState|ID3D11|ImGui|GData)\b'
    $forbidden = [regex]::Match($text, $forbiddenPattern)
    if ($forbidden.Success) {
        Add-Violation "${relative}: forbidden platform/game token '$($forbidden.Value)'"
    }
}

$featuresRoot = Join-Path $root 'Features'
if (Test-Path -LiteralPath $featuresRoot) {
    $featureSources = Get-ChildItem -Path $featuresRoot -Recurse -File |
        Where-Object { $sourceExtensions -contains $_.Extension }
    $featureForbidden =
        '(?i)(^|[/\\])(Memory|Game|Read|Update|Platform[/\\]Memory)([/\\]|$)|' +
        '\b(VMMDLL_|DmaData|AtkBackend|AtkChain|AtkThreadXState|GData)\b'
    foreach ($source in $featureSources) {
        $relative = $source.FullName.Substring($root.Length).TrimStart('\', '/')
        $text = Get-Content -LiteralPath $source.FullName -Raw -Encoding UTF8
        foreach ($line in ($text -split "`r?`n")) {
            if ($line -match '^\s*#\s*include\s*["<]') {
                $match = [regex]::Match($line, $featureForbidden)
                if ($match.Success) {
                    Add-Violation "${relative}: feature imports forbidden module: $($line.Trim())"
                }
            }
        }
        $forbidden = [regex]::Match(
            $text,
            '(?i)\b(VMMDLL_|DmaData|AtkBackend|AtkChain|AtkThreadXState|GData)\b')
        if ($forbidden.Success) {
            Add-Violation "${relative}: forbidden platform/game token '$($forbidden.Value)'"
        }
    }
}

if ($violations.Count -gt 0) {
    foreach ($violation in $violations) {
        Write-Output "FAIL: $violation"
    }
    throw "Architecture checks failed with $($violations.Count) violation(s)."
}

$legacyCameraRoots = @(
    (Join-Path $root 'AimBot'),
    (Join-Path $root 'Draw'),
    (Join-Path $root 'Function'),
    (Join-Path $root 'Read'),
    (Join-Path $root 'RTModel'),
    (Join-Path $root 'Update')
)
$legacyCameraPattern = '\b(?:GData::(?:ACamera|AMatrix)|CamLock|ScatterCamera)\b'
$legacyCameraSources = Get-ChildItem -Path $legacyCameraRoots -Recurse -File |
    Where-Object { $sourceExtensions -contains $_.Extension }
foreach ($source in $legacyCameraSources) {
    $relative = $source.FullName.Substring($root.Length).TrimStart('\', '/')
    $text = Get-Content -LiteralPath $source.FullName -Raw -Encoding UTF8
    $legacyCamera = [regex]::Match($text, $legacyCameraPattern)
    if ($legacyCamera.Success) {
        Add-Violation "$relative`: legacy camera path '$($legacyCamera.Value)' reintroduced"
    }
}

$legacyPositionRoots = @(
    (Join-Path $root 'AimBot'),
    (Join-Path $root 'Draw'),
    (Join-Path $root 'Game'),
    (Join-Path $root 'Memory'),
    (Join-Path $root 'Menu'),
    (Join-Path $root 'Read'),
    (Join-Path $root 'RTModel'),
    (Join-Path $root 'Update'),
    (Join-Path $root 'web')
)
$legacyPositionExtensions = @('.h', '.hpp', '.cpp', '.js', '.html')
$legacyPositionPattern =
    '(?i)\b(?:GameCoordinates|game_coordinates|coord_current|coord_shadow|' +
    'coord_new|coord_20261105|dfcoord|CoordinateCollectFps|' +
    'PrepareCoordinateDecode|CoordEncryptionState|AFG_COORD_[A-Z0-9_]+|' +
    'CoordinateDecodePool|SharedCoordinateDecodePool|' +
    'COORD_CACHE_MS|coordCache|coordValid|coordLimit|realCoordinate|' +
    'aimCoordinate|kCoordLimit)\b|\[COORD-[A-Z-]+\]'
$legacyPositionSources = Get-ChildItem -Path $legacyPositionRoots -Recurse -File |
    Where-Object { $legacyPositionExtensions -contains $_.Extension }
foreach ($source in $legacyPositionSources) {
    $relative = $source.FullName.Substring($root.Length).TrimStart('\', '/')
    $text = Get-Content -LiteralPath $source.FullName -Raw -Encoding UTF8
    $legacyPosition = [regex]::Match($text, $legacyPositionPattern)
    if ($legacyPosition.Success) {
        Add-Violation "$relative`: legacy position name '$($legacyPosition.Value)' reintroduced"
    }
}

$positionDecodeSource = Join-Path $root 'Update\Update.cpp'
$positionDecodeText =
    Get-Content -LiteralPath $positionDecodeSource -Raw -Encoding UTF8
$retiredPositionPoolPattern =
    '\b(?:PositionDecodePool|SharedPositionDecodePool|kPositionDecodeWorkerCount)\b'
$retiredPositionPool =
    [regex]::Match($positionDecodeText, $retiredPositionPoolPattern)
if ($retiredPositionPool.Success) {
    Add-Violation "Update/Update.cpp: retired concurrent position worker '$($retiredPositionPool.Value)' reintroduced"
}
if ($positionDecodeText -notmatch 'GamePositions::RunCooperativePositionDecode') {
    Add-Violation 'Update/Update.cpp: position decode must enter RunCooperativePositionDecode'
}

$functionSource = Join-Path $root 'Function\Function.cpp'
$functionText = Get-Content -LiteralPath $functionSource -Raw -Encoding UTF8
$removedAtkConfig =
    [regex]::Match($functionText, '\bATK_(?:AutoEnableVT|HID_|Screen_|Protect_)')
if ($removedAtkConfig.Success) {
    Add-Violation "Function/Function.cpp: removed ATK config key '$($removedAtkConfig.Value)' reintroduced"
}

if ($functionText -match '反截图') {
    Add-Violation 'Function/Function.cpp: 反截图 must not be persisted in config'
}

$structSource = Join-Path $root 'struct.h'
$structText = Get-Content -LiteralPath $structSource -Raw -Encoding UTF8
if ($structText -notmatch 'bool\s+反截图\s*=\s*true\s*;') {
    Add-Violation 'struct.h: 反截图 must default to enabled'
}

if ($violations.Count -gt 0) {
    foreach ($violation in $violations) {
        Write-Output "FAIL: $violation"
    }
    throw "Architecture checks failed with $($violations.Count) violation(s)."
}

Write-Output 'PASS: Core/Data/Features dependency and legacy naming checks'
