function Find-VcVars64 {
    $candidates = @(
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
        $candidates += (Join-Path $env:VSINSTALLDIR 'VC\Auxiliary\Build\vcvars64.bat')
    }
    return ($candidates | Where-Object { Test-Path $_ } | Select-Object -First 1)
}

function Invoke-MsvcCl {
    param(
        [Parameter(Mandatory = $true)][string]$VcVars,
        [Parameter(Mandatory = $true)][string[]]$ClArgs
    )
    $quoted = $ClArgs | ForEach-Object {
        $arg = $_ -replace '(\\*)"', '$1$1\"'
        if ($arg.EndsWith('\')) { $arg += '\' }
        '"' + $arg + '"'
    }
    $command = "call `"$VcVars`" >nul && cl.exe " + ($quoted -join ' ')
    & cmd.exe /d /s /c $command 2>&1 | Out-Host
    return $LASTEXITCODE
}
