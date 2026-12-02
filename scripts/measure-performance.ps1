[CmdletBinding(DefaultParameterSetName='Passive')]
param(
    [Parameter(ParameterSetName='Live', Mandatory)][switch]$Exercise,
    [Parameter(ParameterSetName='Probe', Mandatory)][switch]$Probe,
    [Parameter(ParameterSetName='Offline', Mandatory)][switch]$Offline,
    [Parameter(ParameterSetName='Offline')][uint32]$Seed = 20261202,
    [Parameter(ParameterSetName='Offline')][switch]$Raw,
    [Parameter(ParameterSetName='Passive')][ValidateRange(1,300)][int]$Seconds = 5
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$benchmark = Join-Path $projectRoot 'build\native-performance.exe'
function Read-Benchmark([string[]]$Arguments) {
    if (!(Test-Path -LiteralPath $benchmark -PathType Leaf)) { throw 'Run scripts/check.ps1 or use the x64 package.' }
    $PSNativeCommandUseErrorActionPreference = $false
    $output = & $benchmark @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Native benchmark failed ($LASTEXITCODE): $output" }
    return ($output -join "`n" | ConvertFrom-Json)
}
if ($Probe) {
    Read-Benchmark @('--probe') | ConvertTo-Json
    return
}
if ($Offline) {
    $arguments = @('--offline', '--seed', "$Seed")
    if ($Raw) { $arguments += '--raw' }
    Read-Benchmark $arguments | ConvertTo-Json -Depth 6
    return
}

$session = (Get-Process -Id $PID).SessionId
function Get-Snapshots {
    Get-Process explorer,Magnify -ErrorAction SilentlyContinue | Where-Object SessionId -eq $session | ForEach-Object {
        try {
            [pscustomobject]@{
                id=$_.Id; name=$_.ProcessName; started=$_.StartTime; tick=[Diagnostics.Stopwatch]::GetTimestamp()
                cpu=$_.TotalProcessorTime.TotalSeconds; working=$_.WorkingSet64; private=$_.PrivateMemorySize64
                handles=$_.Handles; threads=$_.Threads.Count
            }
        } catch [InvalidOperationException] { return } # The process exited before sampling.
    }
}
$before = @{}
Get-Snapshots | ForEach-Object { $before[$_.id] = $_ }
$watch = [Diagnostics.Stopwatch]::StartNew()
$handoff = $null
if ($Exercise) { $handoff = Read-Benchmark @('--live') }
else { Start-Sleep -Seconds $Seconds }
$rows = @(foreach ($after in Get-Snapshots) {
    $first = $before[$after.id]
    if (!$first -or $first.started -ne $after.started) { continue }
    $interval = ($after.tick - $first.tick) / [double][Diagnostics.Stopwatch]::Frequency
    if ($interval -le 0) { continue }
    [pscustomobject]@{
        process=$after.name; pid=$after.id; sampleSeconds=[Math]::Round($interval,3)
        cpuPercentOneCore=[Math]::Round(($after.cpu-$first.cpu)/$interval*100,3)
        workingSetMiB=[Math]::Round($after.working/1MB,2)
        workingSetDeltaMiB=[Math]::Round(($after.working-$first.working)/1MB,3)
        privateMiB=[Math]::Round($after.private/1MB,2); privateDeltaMiB=[Math]::Round(($after.private-$first.private)/1MB,3)
        handleDelta=$after.handles-$first.handles; threads=$after.threads
    }
})
[pscustomobject]@{
    mode=$PSCmdlet.ParameterSetName.ToLowerInvariant(); exercise=[bool]$Exercise
    elapsedSeconds=[Math]::Round($watch.Elapsed.TotalSeconds,3); processes=$rows; handoff=$handoff
} | ConvertTo-Json -Depth 6
