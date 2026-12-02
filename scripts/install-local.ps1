[CmdletBinding()]
param(
    [switch]$Disable,
    [ValidateSet('On','Off')][string]$Core,
    [ValidateSet('On','Off')][string]$Touchpad,
    [ValidateSet('On','Off')][string]$Mouse,
    [ValidateSet('On','Off')][string]$MouseChord,
    [ValidateSet('On','Off')][string]$Border,
    [ValidateSet('Red','Blue','Yellow')][string]$BorderColor,
    [ValidateRange(1,100)][Nullable[int]]$WheelStep,
    [ValidateRange(0,150)][Nullable[int]]$Acceleration,
    [ValidateRange(0,409600)][Nullable[int]]$MaximumZoom
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$resultPath = Join-Path $projectRoot 'build\install-result.json'
$modId = 'local@kde-pinch-zoom'
$registryPath = 'SOFTWARE\Windhawk\Engine\Mods\' + $modId
$result = @{ success = $false; action = 'install'; message = '' }
$machine = $null
$key = $null
$previous = $null
$previousSettings = $null
$settingsChanged = $false
$previousSource = $null
$sourceDestination = $null
$modified = $false
$sourceChanged = $false
$copiedNewDll = $false
$installedDll = $null
$legacyChange = @{ Key = $null; Previous = $null; Changed = $false }
$installLock = $null
$anotherInstall = $false
function Enter-InstallLock {
    param([string]$Name)
    $mutex = [Threading.Mutex]::new($false, $Name)
    try {
        if ($mutex.WaitOne(0)) { return $mutex }
    } catch [Threading.AbandonedMutexException] {
        # Windows transfers ownership to this thread when the former installer died.
        return $mutex
    }
    $mutex.Dispose()
}
function Save-Values($RegistryKey) {
    $saved = @{}
    if ($null -ne $RegistryKey) {
        foreach ($name in $RegistryKey.GetValueNames()) {
            $saved[$name] = @{ Value = $RegistryKey.GetValue($name, $null, 'DoNotExpandEnvironmentNames'); Kind = $RegistryKey.GetValueKind($name) }
        }
    }
    return $saved
}
function Sync-LegacyHeadless($Machine, $ModKey, [bool]$UseIntegratedHiding, $Change) {
    $markerName = 'LegacyHeadlessWasDisabled'
    $saved = $ModKey.GetValue($markerName, $null)
    if (!$UseIntegratedHiding -and $null -eq $saved) { return }
    $Change.Key = $Machine.OpenSubKey('SOFTWARE\Windhawk\Engine\Mods\magnifier-headless', $true)
    if ($Change.Key) {
        $disabled = $Change.Key.GetValue('Disabled', $null)
        if ($UseIntegratedHiding) {
            # A user-disabled mod needs no change or new ownership marker.
            if ($disabled) { return }
            # Older versions recorded 0 (enabled) or 1 (already disabled).
            # 2 preserves the implicit enabled state where Disabled did not exist.
            $saved = if ($null -eq $disabled) { 2 } else { 0 }
            $ModKey.SetValue($markerName, $saved, 'DWord')
            $ModKey.Flush()
            $Change.Key.SetValue('Disabled', 1, 'DWord')
        } elseif ($saved -in 0, 2 -and $disabled -eq 1) {
            if ($saved -eq 2) { $Change.Key.DeleteValue('Disabled', $false) }
            else { $Change.Key.SetValue('Disabled', 0, 'DWord') }
        } else {
            # It was already disabled, or the user has since re-enabled it.
            $ModKey.DeleteValue($markerName, $false)
            return
        }
        $Change.Previous = $disabled
        $Change.Changed = $true
        $Change.Key.Flush()
        if ($UseIntegratedHiding) { return }
    }
    $ModKey.DeleteValue($markerName, $false)
}
function Undo-ModInstall {
    if ($modified) {
        $key.SetValue('Disabled', 1, 'DWord')
        $key.Flush()
        if ($null -ne $previous) {
            Restore-Values $key $previous 'Disabled'
            if ($settingsChanged -and $null -ne $previousSettings) {
                $restoreSettings = $key.CreateSubKey('Settings', $true)
                try { Restore-Values $restoreSettings $previousSettings } finally { $restoreSettings.Close() }
            } elseif ($settingsChanged) {
                $key.DeleteSubKey('Settings', $false)
            }
        }
        if ($sourceChanged) {
            if ($null -ne $previousSource) {
                [IO.File]::WriteAllBytes($sourceDestination, $previousSource)
            } elseif (Test-Path -LiteralPath $sourceDestination -PathType Leaf) {
                Remove-Item -LiteralPath $sourceDestination
            }
        }
        if ($legacyChange.Changed) {
            if ($null -eq $legacyChange.Previous) { $legacyChange.Key.DeleteValue('Disabled', $false) }
            else { $legacyChange.Key.SetValue('Disabled', $legacyChange.Previous, 'DWord') }
            $legacyChange.Key.Flush()
        }
        if ($null -eq $previous) {
            # First install: return to the original absence of this mod.
            $key.Close()
            $machine.DeleteSubKeyTree($registryPath, $false)
        } else {
            if ($previous.ContainsKey('Disabled')) {
                $key.SetValue('Disabled', $previous['Disabled'].Value, $previous['Disabled'].Kind)
            } else { $key.DeleteValue('Disabled', $false) }
            $key.Flush()
        }
    }
    # Staging happens before registry changes. It also needs undoing if host inspection fails.
    if ($copiedNewDll -and (Test-Path -LiteralPath $installedDll -PathType Leaf)) {
        Remove-Item -LiteralPath $installedDll -Force
    }
}
function Restore-Values($RegistryKey, $Saved, [string]$Skip = $null) {
    foreach ($name in $RegistryKey.GetValueNames()) {
        if ((!$Skip -or $name -ne $Skip) -and -not $Saved.ContainsKey($name)) { $RegistryKey.DeleteValue($name, $false) }
    }
    foreach ($name in $Saved.Keys) {
        if (!$Skip -or $name -ne $Skip) { $RegistryKey.SetValue($name, $Saved[$name].Value, $Saved[$name].Kind) }
    }
}
function Set-SettingsChangeTime($RegistryKey, [long]$UnixSeconds = [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()) {
    $stamp = $UnixSeconds -band [int]::MaxValue
    $priorStamp = $RegistryKey.GetValue('SettingsChangeTime', -1)
    if ($priorStamp -ge $stamp) { $stamp = ([long]$priorStamp + 1) -band [int]::MaxValue }
    $RegistryKey.SetValue('SettingsChangeTime', [int]$stamp, 'DWord')
}
function Get-LoadedModLibraries([int]$Session, [string[]]$ProcessNames) {
    $processes = Get-Process -Name $ProcessNames -ErrorAction SilentlyContinue
    foreach ($process in $processes) {
        try {
            if ($process.SessionId -ne $Session) { continue }
            foreach ($module in $process.Modules) {
                if ($module.ModuleName -like ($modId + '_*.dll')) {
                    [pscustomobject]@{ Library = $module.ModuleName; Host = "$($process.ProcessName) [$($process.Id)]" }
                }
            }
        } catch {
            if (-not $process.HasExited) { throw }
        } finally {
            $process.Dispose()
        }
    }
}
function Wait-PreviousModUnloaded([int]$Session, [string[]]$ProcessNames, [string]$NewLibrary) {
    $timeout = [Diagnostics.Stopwatch]::StartNew()
    do {
        $remaining = @(Get-LoadedModLibraries $Session $ProcessNames | Where-Object Library -ne $NewLibrary)
        if ($remaining.Count -eq 0) { return }
        Start-Sleep -Milliseconds 180
    } while ($timeout.Elapsed.TotalSeconds -lt 8)
    $hostNames = ($remaining.Host | Sort-Object -Unique) -join ', '
    $hint = if ($hostNames -match 'Magnify') { ' Close Magnifier with Win + Esc and run the installer again.' } else { '' }
    throw "The previous Windhawk DLL is still loaded in $hostNames. The version was not switched.$hint"
}
try {
    $principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'Windhawk stores machine-wide mods in HKLM. Run this script as administrator.'
    }
    $installLock = Enter-InstallLock 'Global\Windhawk.local-kde-pinch-zoom.install'
    if ($null -eq $installLock) {
        $anotherInstall = $true
        throw 'Another Better Magnifier install or disable is in progress. Retry when it finishes.'
    }
    $machine = [Microsoft.Win32.RegistryKey]::OpenBaseKey('LocalMachine', 'Registry64')
    if ($Disable) {
        $result.action = 'disable'
        $key = $machine.OpenSubKey($registryPath, $true)
        if ($null -eq $key) { throw 'This local mod is not installed.' }
        $previous = Save-Values $key
        $modified = $true
        $key.SetValue('Disabled', 1, 'DWord')
        $key.Flush()
        Sync-LegacyHeadless $machine $key $false $legacyChange
        $result.success = $true
        $result.message = 'Disabled local@kde-pinch-zoom.'
    } else {
        $sourcePath = Join-Path $projectRoot 'mods\kde-pinch-zoom.wh.cpp'
        $dllPath = Join-Path $projectRoot 'build\kde-pinch-zoom.dll'
        $manifestPath = Join-Path $projectRoot 'build\build-info.json'
        foreach ($path in @($sourcePath, $dllPath, $manifestPath)) {
            if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing file: $path. Run scripts/check.ps1 first." }
        }
        $source = Get-Content -LiteralPath $sourcePath -Raw -Encoding UTF8
        $version = [regex]::Match($source, '(?m)^// @version\s+(\S+)').Groups[1].Value
        if ($version -notmatch '^(0\.[345678]\.\d+|[1-9]\d*\.\d+\.\d+)$') { throw 'Unsupported Better Magnifier version.' }
        $includes = @([regex]::Matches($source, '(?m)^// @include[ \t]+([A-Za-z0-9._-]+\.exe)[ \t]*\r?$') |
            ForEach-Object { $_.Groups[1].Value })
        if ($includes -notcontains 'explorer.exe' -or $includes -notcontains 'magnify.exe') {
            throw 'Missing required Explorer or Magnifier target in the mod metadata.'
        }
        $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
        $sourceHash = (Get-FileHash -LiteralPath $sourcePath -Algorithm SHA256).Hash
        $dllHash = (Get-FileHash -LiteralPath $dllPath -Algorithm SHA256).Hash
        if ($manifest.version -ne $version -or $manifest.sourceSha256 -ne $sourceHash -or $manifest.dllSha256 -ne $dllHash) {
            throw 'Source and DLL do not match this build. Run scripts/check.ps1 again.'
        }
        $settingsRoot = $machine.OpenSubKey('SOFTWARE\Windhawk')
        if ($null -eq $settingsRoot) { throw 'Installed Windhawk was not found.' }
        $settingsRoot.Close()
        $dataRoot = Join-Path $env:ProgramData 'Windhawk'
        $modsPath = Join-Path $dataRoot 'Engine\Mods\64'
        $sourcesPath = Join-Path $dataRoot 'ModsSource'
        if (-not (Test-Path -LiteralPath $modsPath -PathType Container)) { throw 'Windhawk x64 mod directory was not found.' }
        $fingerprint = $dllHash.Substring(0, 12).ToLowerInvariant()
        $libraryName = $modId + '_' + $version + '_' + $fingerprint + '.dll'
        $existing = $machine.OpenSubKey($registryPath)
        if ($null -ne $existing) {
            $previous = Save-Values $existing
            $existingSettings = $existing.OpenSubKey('Settings')
            if ($existingSettings) {
                try { $previousSettings = Save-Values $existingSettings } finally { $existingSettings.Close() }
            }
            $existing.Close()
        }
        $sourceDestination = Join-Path $sourcesPath ($modId + '.wh.cpp')
        if (Test-Path -LiteralPath $sourceDestination) { $previousSource = [IO.File]::ReadAllBytes($sourceDestination) }
        $installedDll = Join-Path $modsPath $libraryName
        if (-not (Test-Path -LiteralPath $installedDll -PathType Leaf)) {
            Copy-Item -LiteralPath $dllPath -Destination $installedDll
            $copiedNewDll = $true
        }
        if ((Get-FileHash -LiteralPath $installedDll -Algorithm SHA256).Hash -ne $manifest.dllSha256) {
            throw 'The destination DLL does not match the checked build.'
        }
        $previousIncludes = if ($previous -and $previous.ContainsKey('Include')) { $previous.Include.Value -split '\|' }
        $processNames = @((@('explorer.exe', 'magnify.exe') + @($previousIncludes)) |
            Where-Object { $_ -match '^[A-Za-z0-9._-]+\.exe$' } |
            ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) } | Sort-Object -Unique)
        $session = (Get-Process -Id $PID).SessionId
        $olderLibraries = @(Get-LoadedModLibraries $session $processNames | Where-Object Library -ne $libraryName)
        $key = $machine.CreateSubKey($registryPath, $true)
        $modified = $true
        if ($olderLibraries.Count -gt 0 -or $key.GetValue('LibraryFileName', '') -ne $libraryName) {
            # Let Windhawk finish unloading the previous hosts before exposing new IPC.
            $key.SetValue('Disabled', 1, 'DWord')
            $key.Flush()
            if ($olderLibraries.Count -gt 0) { Wait-PreviousModUnloaded $session $processNames $libraryName }
        }
        $sourceChanged = $true
        Copy-Item -LiteralPath $sourcePath -Destination $sourceDestination -Force
        $key.SetValue('LibraryFileName', $libraryName, 'String')
        $key.SetValue('Architecture', 'amd64', 'String')
        $key.SetValue('Include', ($includes -join '|'), 'String')
        $key.SetValue('Exclude', '', 'String')
        $key.SetValue('Version', $version, 'String')
        $settingsChanged = $true
        $settings = $key.CreateSubKey('Settings', $true)
        try {
            $defaults = @{enabled=1; observeOnly=0; sensitivity=100; acceleration=35; invertPinch=0; threshold=3;
                maxZoom=0; suppressStartupFeedback=1; smoothWheel=1; winWheel=1; wheelWindowSwitch=1; windowButtons=0; disableReading=1; wheelStep=20; instantHorizontalSwitch=1; normalZoomInOverview=1; keyboardInterop=1; keyboardStep=0; keyboardHoldMultiplier=2; hideMagnifier=1; keepPointerStable=1;
                fallbackHeight=60; debugLogging=0;
                disableTouchpad=0; disableMouse=0; disableMouseChord=0; hideZoomBorder=0; zoomBorderColor='red'}
            foreach ($obsolete in @('darkLegacyWindows', 'smoothing', 'mouseFollow', 'edgeMargin')) {
                $settings.DeleteValue($obsolete, $false)
            }
            foreach ($name in $defaults.Keys) {
                if ($null -eq $settings.GetValue($name, $null)) {
                    $kind = if ($defaults[$name] -is [string]) { 'String' } else { 'DWord' }
                    $settings.SetValue($name, $defaults[$name], $kind)
                }
            }
            if ($Core) { $settings.SetValue('enabled', [int]($Core -eq 'On'), 'DWord') }
            if ($Touchpad) { $settings.SetValue('disableTouchpad', [int]($Touchpad -eq 'Off'), 'DWord') }
            if ($Mouse) { $settings.SetValue('disableMouse', [int]($Mouse -eq 'Off'), 'DWord') }
            if ($MouseChord) { $settings.SetValue('disableMouseChord', [int]($MouseChord -eq 'Off'), 'DWord') }
            if ($Border) { $settings.SetValue('hideZoomBorder', [int]($Border -eq 'Off'), 'DWord') }
            if ($BorderColor) { $settings.SetValue('zoomBorderColor', $BorderColor.ToLowerInvariant(), 'String') }
            if ($null -ne $WheelStep) { $settings.SetValue('wheelStep', [int]$WheelStep, 'DWord') }
            if ($null -ne $Acceleration) { $settings.SetValue('acceleration', [int]$Acceleration, 'DWord') }
            if ($null -ne $MaximumZoom) { $settings.SetValue('maxZoom', [int]$MaximumZoom, 'DWord') }
            $useIntegratedHiding = $settings.GetValue('enabled', 1) -and $settings.GetValue('keyboardInterop', 1) -and
                $settings.GetValue('hideMagnifier', 1) -and -not $settings.GetValue('observeOnly', 0)
        } finally { $settings.Close() }
        if ($useIntegratedHiding) { Sync-LegacyHeadless $machine $key $true $legacyChange }
        # Windhawk reloads settings when this marker changes. Publish it after all preferences.
        Set-SettingsChangeTime $key
        $key.SetValue('Disabled', 0, 'DWord')
        $key.Flush()
        if (!$useIntegratedHiding) { Sync-LegacyHeadless $machine $key $false $legacyChange }
        Get-ChildItem -LiteralPath $modsPath -Filter ($modId + '_*.dll') -File -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -ne $libraryName } |
            ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
        $result.success = $true
        $result.message = "Configured local@kde-pinch-zoom $version. Windhawk manages loading the configured Windows hosts."
        $result.library = $libraryName
    }
} catch {
    $result.message = $_.Exception.Message
    if ($modified -or $copiedNewDll) {
        try {
            Undo-ModInstall
            $result.rollback = 'Restored the previous mod configuration.'
        } catch {
            $result.rollback = $_.Exception.Message
            Write-Warning "Rollback failed: $($result.rollback)"
        }
    }
} finally {
    if ($legacyChange.Key) { $legacyChange.Key.Close() }
    if ($null -ne $key) { $key.Close() }
    if ($null -ne $machine) { $machine.Close() }
    if (!$anotherInstall) {
        try {
            [IO.File]::WriteAllText($resultPath, ($result | ConvertTo-Json -Compress), [Text.UTF8Encoding]::new($false))
        } catch { Write-Warning "Could not write $resultPath. $($_.Exception.Message)" }
    }
    if ($null -ne $installLock) { $installLock.ReleaseMutex(); $installLock.Dispose() }
}
Write-Output $result.message
if (-not $result.success) { exit 1 }
