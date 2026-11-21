param(
    [Parameter(Mandatory)][string]$Rom,
    [ValidateRange(1, 2147483647)][int]$Frames = 300,
    [ValidateSet(0, 1)][int]$Regions = 1,
    [switch]$Hash,
    [switch]$Timing,
    [string]$Trace,
    [string]$Pcm,
    [ValidateSet('Ref', 'Resident', 'Mcu', 'McuPrg', 'McuChr', 'McuCache',
                 'Mcu565Full', 'Mcu8888Half', 'Mcu8888Full')][string]$Only
)
$ErrorActionPreference = 'Stop'
$profiles = @{
    Ref = 'ref'; Resident = 'resident'; Mcu = 'mcu'; McuPrg = 'mcu-prg'
    McuChr = 'mcu-chr'; McuCache = 'mcu-cache'; Mcu565Full = 'mcu-565-full'
    Mcu8888Half = 'mcu-8888-half'; Mcu8888Full = 'mcu-8888-full'
}
if (($Trace -or $Pcm) -and !$Only) { throw 'Select one profile with -Only when writing verification output.' }
if (Test-Path -LiteralPath $Rom) { $Rom = (Resolve-Path -LiteralPath $Rom).Path }
if ($Trace) { $Trace = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Trace) }
if ($Pcm) { $Pcm = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Pcm) }
Push-Location $PSScriptRoot
try {
    xmake f -m release -y | Out-Null
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    foreach ($name in $(if ($Only) { $Only } else { 'Ref', 'Mcu' })) {
        $target = 'nes-bench-' + $profiles[$name]
        if ($Timing) { $target += '-time'; $Regions = 0 }
        xmake build $target | Out-Host
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        $arguments = @($Rom, '--frames', $Frames, '--regions', $Regions)
        if ($Hash) { $arguments += '--hash', '1' }
        if ($Trace) { $arguments += '--trace', $Trace }
        if ($Pcm) { $arguments += '--pcm', $Pcm }
        & (Join-Path $PSScriptRoot "out/bin/$target") @arguments
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
} finally { Pop-Location }
