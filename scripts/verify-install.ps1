[CmdletBinding()]
param([switch]$RequireRunning)

function Get-RegisteredMod {
    $machine = [Microsoft.Win32.RegistryKey]::OpenBaseKey('LocalMachine', 'Registry64')
    try {
        $key = $machine.OpenSubKey('SOFTWARE\Windhawk\Engine\Mods\local@kde-pinch-zoom', $false)
        if (!$key) { throw 'Better Magnifier is not registered in Windhawk x64.' }
        try {
            return @{
                Version = $key.GetValue('Version', $null)
                LibraryFileName = $key.GetValue('LibraryFileName', $null, 'DoNotExpandEnvironmentNames')
                Disabled = $key.GetValue('Disabled', 0)
            }
        } finally { $key.Dispose() }
    } finally { $machine.Dispose() }
}

function Confirm-FileDigest([string]$Path, [string]$Digest) {
    if ($Digest -notmatch '^[0-9a-f]{64}\z') { throw "Invalid SHA-256 in the package manifest for $Path." }
    if (!(Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing file: $Path." }
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Digest) { throw "SHA-256 mismatch: $Path." }
}

function Read-RunningStatus([string]$Path) {
    $PSNativeCommandUseErrorActionPreference = $false
    $json = & $Path --status-json
    if ($LASTEXITCODE -eq 3) { throw 'Runtime shared state is unavailable.' }
    if ($LASTEXITCODE -ne 0) { throw "Runtime diagnostic failed (exit $LASTEXITCODE)." }
    return ($json -join "`n" | ConvertFrom-Json -ErrorAction Stop)
}

function Confirm-ExplorerLibrary($ShellPid, [string]$LibraryPath, [scriptblock]$ReadExplorer) {
    if (($ShellPid -isnot [int] -and $ShellPid -isnot [long]) -or $ShellPid -le 0 -or $ShellPid -gt [int]::MaxValue) {
        throw "Invalid shellPid in the runtime diagnostic: '$ShellPid'."
    }
    if (![Environment]::Is64BitProcess) { throw 'Use 64-bit PowerShell to inspect the Explorer modules.' }
    $process = $null
    try {
        $process = & $ReadExplorer $ShellPid
        if ($process.Id -ne $ShellPid -or $process.ProcessName -ne 'explorer') { throw 'shellPid does not identify Explorer.' }
        if ($process.SessionId -ne [Diagnostics.Process]::GetCurrentProcess().SessionId) { throw 'Explorer is in another session.' }
        $modules = $process.Modules
        if (!$modules) { throw 'The module list is unavailable.' }
        $loaded = @($modules | Where-Object { $_.ModuleName -like 'local@kde-pinch-zoom_*.dll' })
        $matches = $loaded.Count -eq 1 -and $loaded[0].ModuleName -eq [IO.Path]::GetFileName($LibraryPath) -and
            [string]::Equals($loaded[0].FileName, $LibraryPath, [StringComparison]::OrdinalIgnoreCase)
    } catch {
        throw "Could not inspect Explorer PID $ShellPid. Use 64-bit PowerShell in its session. $($_.Exception.Message)"
    } finally {
        if ($process -is [IDisposable]) { $process.Dispose() }
    }
    if (!$matches) { throw "Explorer PID $ShellPid must load the expected DLL without a second mod build: $LibraryPath." }
}

function Confirm-InstalledMod($Manifest, $Registered, [string]$DataRoot, [string]$BuildRoot,
    [switch]$RequireRunning, [scriptblock]$ReadStatus = ${function:Read-RunningStatus},
    [scriptblock]$ReadExplorer = { param($ProcessId) Get-Process -Id $ProcessId -ErrorAction Stop }) {
    if ($Manifest.version -isnot [string] -or $Manifest.version -notmatch '^\d+\.\d+\.\d+\z' -or
        $Manifest.dllSha256 -isnot [string] -or $Manifest.dllSha256 -notmatch '^[0-9a-f]{64}\z') {
        throw 'Invalid version or DLL hash in the package manifest.'
    }
    if ($Registered.Version -isnot [string] -or $Registered.Version -ne $Manifest.version) {
        throw "Registered version does not match $($Manifest.version)."
    }
    $modId = 'local@kde-pinch-zoom'
    $library = '{0}_{1}_{2}.dll' -f $modId, $Manifest.version, $Manifest.dllSha256.Substring(0, 12).ToLowerInvariant()
    if ($Registered.LibraryFileName -isnot [string] -or $Registered.LibraryFileName -ne $library) {
        throw "Registered DLL name does not match $library."
    }
    if ($Registered.Disabled -isnot [int]) { throw 'Invalid Disabled value in the Windhawk registration.' }
    $enabled = $Registered.Disabled -eq 0
    Confirm-FileDigest (Join-Path $DataRoot "ModsSource\$modId.wh.cpp") $Manifest.sourceSha256
    $dllPath = Join-Path $DataRoot "Engine\Mods\64\$library"
    Confirm-FileDigest $dllPath $Manifest.dllSha256

    if ($RequireRunning) {
        if (!$enabled) { throw 'Installed files are valid, but the mod is disabled in Windhawk.' }
        $executable = Join-Path $BuildRoot 'pinch-zoom-host.exe'
        Confirm-FileDigest $executable $Manifest.hostSha256
        $status = & $ReadStatus $executable
        foreach ($field in 'schemaVersion', 'bridgeError', 'magnifierError') {
            $expected = if ($field -eq 'schemaVersion') { 1 } else { 0 }
            $value = $status.$field
            if (($value -isnot [int] -and $value -isnot [long]) -or $value -ne $expected) {
                throw "Runtime diagnostic requires $field=$expected (reported '$value')."
            }
        }
        foreach ($field in 'hostReady', 'gateReady', 'magnifierReady') {
            if ($status.$field -isnot [bool] -or !$status.$field) { throw "Runtime diagnostic requires $field=true." }
        }
        Confirm-ExplorerLibrary $status.shellPid $dllPath $ReadExplorer
    }
    [pscustomobject]@{Version = $Manifest.version; Enabled = $enabled; FilesVerified = $true; RuntimeVerified = [bool]$RequireRunning}
}

if ($MyInvocation.InvocationName -ne '.') {
    $ErrorActionPreference = 'Stop'
    $build = Join-Path (Split-Path -Parent $PSScriptRoot) 'build'
    $manifest = Get-Content -LiteralPath (Join-Path $build 'build-info.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    $registered = Get-RegisteredMod
    $data = Join-Path ([Environment]::GetFolderPath('CommonApplicationData')) 'Windhawk'
    Confirm-InstalledMod $manifest $registered $data $build -RequireRunning:$RequireRunning
}
