$ErrorActionPreference = 'Stop'

# Load just the functions under test. The installer's machine-wide entry point never runs.
$installer = Join-Path (Split-Path -Parent $PSScriptRoot) 'scripts\install-local.ps1'
$tokens = $null
$errors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile($installer, [ref]$tokens, [ref]$errors)
if ($errors.Count) { throw $errors[0] }
foreach ($functionName in 'Save-Values', 'Restore-Values', 'Undo-ModInstall', 'Set-SettingsChangeTime', 'Enter-InstallLock', 'Sync-LegacyHeadless') {
    $definition = $ast.Find({
        param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $functionName
    }, $false)
    if (!$definition) { throw "Missing installer function $functionName" }
    . ([scriptblock]::Create($definition.Extent.Text))
}

class TestKey {
    [hashtable]$Values = @{}
    [hashtable]$Children = @{}
    [void] SetValue([string]$name, $value, [string]$kind) { $this.Values[$name] = @{ Value = $value; Kind = $kind } }
    [string[]] GetValueNames() { return @($this.Values.Keys) }
    [string] GetValueKind([string]$name) { return $this.Values[$name].Kind }
    [object] GetValue([string]$name, $fallback) { return $this.GetValue($name, $fallback, '') }
    [object] GetValue([string]$name, $fallback, [string]$options) {
        if (!$this.Values.ContainsKey($name)) { return $fallback }
        $item = $this.Values[$name]
        if ($item.Kind -eq 'ExpandString' -and $options -ne 'DoNotExpandEnvironmentNames') {
            return [Environment]::ExpandEnvironmentVariables($item.Value)
        }
        return $item.Value
    }
    [void] DeleteValue([string]$name, [bool]$throwIfMissing) { $this.Values.Remove($name) }
    [TestKey] CreateSubKey([string]$name, [bool]$writable) {
        if (!$this.Children.ContainsKey($name)) { $this.Children[$name] = [TestKey]::new() }
        return $this.Children[$name]
    }
    [TestKey] OpenSubKey([string]$name, [bool]$writable) { return $this.Children[$name] }
    [void] DeleteSubKey([string]$name, [bool]$throwIfMissing) { $this.Children.Remove($name) }
    [void] DeleteSubKeyTree([string]$name, [bool]$throwIfMissing) { $this.Children.Remove($name) }
    [void] Flush() {}
    [void] Close() {}
}
function Assert([bool]$Condition, [string]$Message) { if (!$Condition) { throw $Message } }

# Exercise the exact -Disable entry point with the in-memory registry.
$disable = $ast.Find({
    param($node)
    $node -is [Management.Automation.Language.IfStatementAst] -and $node.Clauses[0].Item1.Extent.Text -eq '$Disable'
}, $true)
$disableCommand = [scriptblock]::Create(($disable.Clauses[0].Item2.Statements.Extent.Text -join [Environment]::NewLine))
function Test-DisableHandoff {
    $machine = [TestKey]::new()
    $registryPath = 'test-mod'
    $managed = $machine.CreateSubKey($registryPath, $true)
    $headless = $machine.CreateSubKey('SOFTWARE\Windhawk\Engine\Mods\magnifier-headless', $true)
    $managed.SetValue('LegacyHeadlessWasDisabled', 0, 'DWord')
    $headless.SetValue('Disabled', 1, 'DWord')
    $result = @{}
    $legacyChange = @{}
    . $disableCommand
    Assert ($result.success -and $managed.Values.Disabled.Value -eq 1) 'Disable did not switch off Better Magnifier.'
    Assert ($headless.GetValue('Disabled', 0) -eq 0) 'Disable left the previously enabled Magnifier Headless switched off.'
    Assert (!$managed.Values.ContainsKey('LegacyHeadlessWasDisabled')) 'Disable retained an obsolete ownership marker.'
}
Test-DisableHandoff

function Test-HidingTransitions {
    $machine = [TestKey]::new()
    $key = $machine.CreateSubKey('test-mod', $true)
    $legacyPath = 'SOFTWARE\Windhawk\Engine\Mods\magnifier-headless'
    $headless = $machine.CreateSubKey($legacyPath, $true)
    $headless.SetValue('CustomOption', 32, 'DWord')
    Sync-LegacyHeadless $machine $key $true @{}
    Assert ($headless.Values.Disabled.Value -eq 1) 'Integrated hiding did not acquire the implicit enabled state.'
    Sync-LegacyHeadless $machine $key $true @{}
    $previous = Save-Values $key
    $legacyChange = @{}
    Sync-LegacyHeadless $machine $key $false $legacyChange
    Assert (!$headless.Values.ContainsKey('Disabled') -and !$key.Values.ContainsKey('LegacyHeadlessWasDisabled')) 'Hiding off did not restore an implicitly enabled mod after an upgrade.'

    $modified = $true
    $settingsChanged = $false
    $sourceChanged = $false
    $copiedNewDll = $false
    $settings = $key.CreateSubKey('Settings', $true)
    $settings.SetValue('wheelStep', 37, 'DWord')
    Undo-ModInstall
    Assert ($headless.Values.Disabled.Value -eq 1 -and $key.Values.LegacyHeadlessWasDisabled.Value -eq 2) 'Failed handoff did not restore ownership.'
    Assert ($key.Children.Settings.Values.wheelStep.Value -eq 37) 'Failed disable changed unrelated local settings.'
    Assert ($headless.Values.CustomOption.Value -eq 32) 'Handoff changed unrelated legacy preferences.'

    $headless.SetValue('Disabled', 0, 'DWord')
    Sync-LegacyHeadless $machine $key $false @{}
    Assert ($headless.Values.Disabled.Value -eq 0 -and $headless.Values.ContainsKey('Disabled')) 'Handoff overwrote a manual change.'
    $headless.SetValue('Disabled', 1, 'DWord')
    Sync-LegacyHeadless $machine $key $true @{}
    Assert (!$key.Values.ContainsKey('LegacyHeadlessWasDisabled')) 'Installer claimed a manually disabled mod.'
    $key.SetValue('LegacyHeadlessWasDisabled', 1, 'DWord')
    Sync-LegacyHeadless $machine $key $false @{}
    Assert ($headless.Values.Disabled.Value -eq 1 -and !$key.Values.ContainsKey('LegacyHeadlessWasDisabled')) 'Migration enabled a legacy mod that was disabled before the original install.'

    $machine.DeleteSubKeyTree($legacyPath, $false)
    $key.SetValue('LegacyHeadlessWasDisabled', 0, 'DWord')
    Sync-LegacyHeadless $machine $key $false @{}
    Assert (!$machine.Children.ContainsKey($legacyPath) -and !$key.Values.ContainsKey('LegacyHeadlessWasDisabled')) 'Handoff recreated a removed mod or kept its marker.'
}
Test-HidingTransitions

$fixture = Join-Path ([IO.Path]::GetTempPath()) ('better-magnifier-rollback-' + [guid]::NewGuid())
$null = [IO.Directory]::CreateDirectory($fixture)
$installedDll = Join-Path $fixture 'new.dll'
$sourceDestination = Join-Path $fixture 'mod.wh.cpp'
try {
    $modified = $false
    $copiedNewDll = $true
    [IO.File]::WriteAllText($installedDll, 'staged')
    Undo-ModInstall
    Assert (!(Test-Path -LiteralPath $installedDll)) 'A failure before registry setup left a staged DLL.'

    $machine = [TestKey]::new()
    $registryPath = 'test-mod'
    $key = $machine.CreateSubKey($registryPath, $true)
    $previous = $null
    $modified = $true
    $sourceChanged = $true
    $previousSource = $null
    $legacyKey = [TestKey]::new()
    $legacyKey.SetValue('Disabled', 1, 'DWord')
    $legacyChange = @{ Key = $legacyKey; Previous = $null; Changed = $true }
    [IO.File]::WriteAllText($sourceDestination, 'new')
    [IO.File]::WriteAllText($installedDll, 'new')
    Undo-ModInstall
    Assert (!$machine.Children.ContainsKey($registryPath)) 'A failed first install left a registered mod.'
    Assert (!$legacyKey.Values.ContainsKey('Disabled')) 'Rollback added a previously absent legacy preference.'
    Assert (!(Test-Path -LiteralPath $sourceDestination)) 'A failed first install left new source.'
    Assert (!(Test-Path -LiteralPath $installedDll)) 'A failed first install left the new DLL.'

    $key = $machine.CreateSubKey($registryPath, $true)
    $key.SetValue('LibraryFileName', 'old.dll', 'String')
    $previous = Save-Values $key
    $previousSettings = $null
    $null = $key.CreateSubKey('Settings', $true)
    $key.SetValue('LibraryFileName', 'new.dll', 'String')
    $key.SetValue('Disabled', 1, 'DWord')
    $previousSource = [byte[]](0, 128, 255)
    [IO.File]::WriteAllText($sourceDestination, 'replacement')
    $legacyChange = @{}
    $settingsChanged = $true
    $copiedNewDll = $false
    [IO.File]::WriteAllText($installedDll, 'already staged earlier')
    Undo-ModInstall
    Assert (!$key.Children.ContainsKey('Settings')) 'Rollback left a new settings key.'
    Assert (!$key.Values.ContainsKey('Disabled')) 'Rollback changed the previous implicit enabled state.'
    Assert ($key.Values.LibraryFileName.Value -eq 'old.dll') 'Rollback did not restore the selected DLL.'
    Assert (([IO.File]::ReadAllBytes($sourceDestination) -join ',') -eq '0,128,255') 'Prior source bytes were lost.'
    Assert (Test-Path -LiteralPath $installedDll) 'Rollback deleted a DLL present before the attempt.'

    $settings = $key.CreateSubKey('Settings', $true)
    $settings.SetValue('wheelStep', 37, 'DWord')
    $settings.SetValue('folder', '%TEMP%\zoom', 'ExpandString')
    $previousSettings = Save-Values $settings
    $settings.SetValue('wheelStep', 20, 'DWord')
    $settings.SetValue('folder', 'new', 'String')
    $settings.SetValue('newOption', 1, 'DWord')
    Undo-ModInstall
    Assert ($settings.Values.wheelStep.Value -eq 37) 'The existing wheel preference was overwritten.'
    Assert ($settings.Values.folder.Value -ceq '%TEMP%\zoom' -and $settings.Values.folder.Kind -eq 'ExpandString') 'Registry string was expanded or changed type.'
    Assert (!$settings.Values.ContainsKey('newOption')) 'A preference added by the failed update survived.'
    Set-SettingsChangeTime $key 1700000000
    Assert ($key.Values.SettingsChangeTime.Value -eq 1700000000) 'Initial settings marker has the wrong timestamp.'
    Set-SettingsChangeTime $key 1700000000
    Assert ($key.Values.SettingsChangeTime.Value -eq 1700000001) 'A second update in the same second reused its settings marker.'
    Set-SettingsChangeTime $key 1699999999
    Assert ($key.Values.SettingsChangeTime.Value -eq 1700000002) 'A clock adjustment reused an earlier settings marker.'
    $key.SetValue('SettingsChangeTime', [int]::MaxValue, 'DWord')
    Set-SettingsChangeTime $key 1700000000
    Assert ($key.Values.SettingsChangeTime.Value -eq 0) 'Settings marker overflow did not wrap to a valid integer.'
    $lockName = 'Local\better-magnifier-test-' + [guid]::NewGuid()
    $first = Enter-InstallLock $lockName
    Assert ($null -ne $first) 'Initial installer lock failed.'
    $otherThread = [PowerShell]::Create()
    try {
        $null = $otherThread.AddScript(${function:Enter-InstallLock}.ToString()).AddArgument($lockName)
        $competing = @($otherThread.Invoke())
        Assert ($competing.Count -eq 0 -and !$otherThread.HadErrors) 'Overlapping installers acquired the same lock.'
    } finally { $otherThread.Dispose(); $first.ReleaseMutex(); $first.Dispose() }
    $retry = Enter-InstallLock $lockName
    Assert ($null -ne $retry) 'Retry could not acquire the released lock.'
    $retry.ReleaseMutex()
    $retry.Dispose()
    'Installer: rollback, settings markers, lock contention and Magnifier Headless handoff passed.'
} finally {
    foreach ($path in $installedDll, $sourceDestination) { [IO.File]::Delete($path) }
    [IO.Directory]::Delete($fixture)
}
