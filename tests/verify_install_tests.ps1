$ErrorActionPreference = 'Stop'
$script = Join-Path (Split-Path -Parent $PSScriptRoot) 'scripts\verify-install.ps1'
. $script

function Assert([bool]$Condition, [string]$Message) {
    if (!$Condition) { throw $Message }
}
function Assert-Failure([scriptblock]$Action, [string]$Expected) {
    try { & $Action | Out-Null }
    catch {
        if ($_.Exception.Message -like "*$Expected*") { return }
        throw "Expected '$Expected', got '$($_.Exception.Message)'."
    }
    throw "Expected a failure containing '$Expected'."
}

$fixture = Join-Path ([IO.Path]::GetTempPath()) ('better-magnifier-verify-' + [guid]::NewGuid().ToString('N'))
$build = Join-Path $fixture 'build'
$source = Join-Path $fixture 'ModsSource\local@kde-pinch-zoom.wh.cpp'
$dllDirectory = Join-Path $fixture 'Engine\Mods\64'
try {
    foreach ($directory in $build, (Split-Path -Parent $source), $dllDirectory) {
        $null = [IO.Directory]::CreateDirectory($directory)
    }
    [IO.File]::WriteAllText($source, 'source')
    $hostPath = Join-Path $build 'pinch-zoom-host.exe'
    [IO.File]::WriteAllText($hostPath, 'mock host')
    $dll = Join-Path $dllDirectory 'pending.dll'
    [IO.File]::WriteAllText($dll, 'dll')
    $manifest = @{
        version = '2.0.0'
        sourceSha256 = (Get-FileHash -LiteralPath $source).Hash
        dllSha256 = (Get-FileHash -LiteralPath $dll).Hash
        hostSha256 = (Get-FileHash -LiteralPath $hostPath).Hash
    }
    $library = 'local@kde-pinch-zoom_2.0.0_' + $manifest.dllSha256.Substring(0, 12).ToLowerInvariant() + '.dll'
    Rename-Item -LiteralPath $dll -NewName $library
    $dll = Join-Path $dllDirectory $library
    $registered = @{Version = '2.0.0'; LibraryFileName = $library; Disabled = 0}
    $probe = { throw 'Unexpected runtime probe.' }
    function Verify([switch]$Running) {
        Confirm-InstalledMod $manifest $registered $fixture $build -RequireRunning:$Running -ReadStatus $probe -ReadExplorer $readExplorer
    }
    $result = Verify
    Assert ($result.Enabled -and $result.Version -eq '2.0.0' -and !$result.RuntimeVerified) 'Enabled installation misreported.'
    $registered.Disabled = 1
    Assert (!(Verify).Enabled) 'A correct disabled installation failed verification.'
    Assert-Failure { Verify -Running } 'disabled'
    $registered.Disabled = 'unknown'
    Assert-Failure { Verify } 'Invalid Disabled'
    $registered.Disabled = 0
    $registered.Version = '1.9.0'
    Assert-Failure { Verify } 'registered version'
    $registered.Version = '2.0.0'
    $registered.LibraryFileName = '..\outside.dll'
    Assert-Failure { Verify } 'registered DLL name'
    $registered.LibraryFileName = $library
    [IO.File]::WriteAllText($dll, 'broken')
    Assert-Failure { Verify } 'SHA-256'
    [IO.File]::WriteAllText($dll, 'dll')
    [IO.File]::WriteAllText($source, 'changed')
    Assert-Failure { Verify } 'SHA-256'
    Remove-Item -LiteralPath $source
    Assert-Failure { Verify } 'missing'
    [IO.File]::WriteAllText($source, 'source')
    $manifest.version = '..\anything'
    Assert-Failure { Verify } 'manifest'
    $manifest.version = '2.0.0'

    $status = [pscustomobject]@{schemaVersion = 1; shellPid = 810; hostReady = $true; gateReady = $true; magnifierReady = $true; magnifierError = 0; bridgeError = 0}
    $probe = { param($Path) Assert ($Path -eq $hostPath) 'Wrong host path'; $status }
    $sessionId = [Diagnostics.Process]::GetCurrentProcess().SessionId
    $loaded = [pscustomobject]@{ModuleName = $library; FileName = $dll}
    $oldLibrary = 'local@kde-pinch-zoom_1.9.0_000000000000.dll'
    $oldModule = [pscustomobject]@{ModuleName = $oldLibrary; FileName = (Join-Path $dllDirectory $oldLibrary)}
    $shell = [pscustomobject]@{Id = 810; ProcessName = 'explorer'; SessionId = $sessionId; Modules = @($loaded)}
    $readExplorer = { param($ProcessId) Assert ($ProcessId -eq $shell.Id) 'Wrong shell PID'; $shell }
    Assert ((Verify -Running).RuntimeVerified) 'READY status failed verification.'
    $shell.Modules = @($oldModule)
    Assert-Failure { Verify -Running } 'expected DLL'
    $shell.Modules = @($loaded, $oldModule)
    Assert-Failure { Verify -Running } 'expected DLL'
    $shell.Modules = @([pscustomobject]@{ModuleName = $library; FileName = (Join-Path $fixture $library)})
    Assert-Failure { Verify -Running } 'expected DLL'
    $shell.Modules = @($loaded)
    $shell.ProcessName = 'other'
    Assert-Failure { Verify -Running } 'Explorer'
    $shell.ProcessName = 'explorer'
    $shell.SessionId = $sessionId + 1
    Assert-Failure { Verify -Running } 'session'
    $shell.SessionId = $sessionId
    foreach ($invalidPid in $null, -1, 0, '810', [long]2147483648) {
        $status.shellPid = $invalidPid
        Assert-Failure { Verify -Running } 'shellPid'
    }
    $status.shellPid = 810
    $goodReader = $readExplorer
    $readExplorer = { [pscustomobject]@{Id = 811; ProcessName = 'explorer'; SessionId = $sessionId; Modules = @($loaded)} }
    Assert-Failure { Verify -Running } 'shellPid'
    $readExplorer = { throw 'Access denied.' }
    Assert-Failure { Verify -Running } '64-bit PowerShell'
    $readExplorer = $goodReader
    foreach ($field in 'hostReady', 'gateReady', 'magnifierReady') {
        $status.$field = $false
        Assert-Failure { Verify -Running } $field
        $status.$field = 'true'
        Assert-Failure { Verify -Running } $field
        $status.$field = $true
    }
    foreach ($field in 'magnifierError', 'bridgeError', 'schemaVersion') {
        $old = $status.$field
        $status.$field = 5
        Assert-Failure { Verify -Running } $field
        $status.$field = $null
        Assert-Failure { Verify -Running } $field
        $status.$field = $old
    }
    $probe = { throw 'Shared state is unavailable.' }
    Assert-Failure { Verify -Running } 'unavailable'
    [IO.File]::WriteAllText($hostPath, 'changed')
    Assert-Failure { Verify -Running } 'SHA-256'
    Assert ((Verify).Enabled) 'File verification unnecessarily needed a working diagnostic host.'
    $fakeHost = Join-Path $fixture 'diagnostic.cmd'
    [IO.File]::WriteAllLines($fakeHost, @('@echo off', 'if not "%1"=="--status-json" exit /b 1', 'echo {"schemaVersion":1}', 'exit /b 0'))
    Assert ((Read-RunningStatus $fakeHost).schemaVersion -eq 1) 'Diagnostic JSON command failed.'
    [IO.File]::WriteAllLines($fakeHost, @('@echo off', 'exit /b 3'))
    Assert-Failure { Read-RunningStatus $fakeHost } 'unavailable'
    [IO.File]::WriteAllLines($fakeHost, @('@echo off', 'exit /b 7'))
    Assert-Failure { Read-RunningStatus $fakeHost } 'exit 7'
    Write-Output 'Installation verification checks passed (offline files, registry values and runtime status).'
} finally {
    if (Test-Path -LiteralPath $fixture) {
        $absolute = (Resolve-Path -LiteralPath $fixture).ProviderPath
        if ((Split-Path -Parent $absolute) -ne [IO.Path]::GetTempPath().TrimEnd('\') -or
            (Split-Path -Leaf $absolute) -notmatch '^better-magnifier-verify-[0-9a-f]{32}$') { throw 'Unexpected test directory.' }
        Remove-Item -LiteralPath $absolute -Recurse -Force
    }
}
