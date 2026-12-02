# Better Magnifier reference

[Home](../README.md) · [Downloads](https://github.com/calinrus-dev/better-magnifier/releases/tag/v3.0.0) · [Validation](VALIDATION.md)

## Local install and update

The prebuilt package uses the standard Windhawk x64 installation. Keep the `build`, `mods` and `scripts` folders together. The installer verifies the source and DLL against `build/build-info.json` and writes the result to `build/install-result.json`.

- **Update.** Windhawk unloads the previous DLL before switching to the new one. If the DLL stays loaded, the previous configuration is restored. If Windhawk hangs while closing the mod, retry with Magnifier closed via **Win + Esc**.
- **Existing Magnifier Headless Mode.** The installer temporarily disables an enabled `magnifier-headless` while Better Magnifier manages the Magnifier window. Running the installer with `-Core Off` or `-Disable` restores the previous enabled state. A previously disabled or uninstalled copy keeps that state.
- **Disable.** Use **Disable** in Windhawk or run the installer with `-Disable`. The Windhawk button changes Better Magnifier only. If Magnifier is still open when Better Magnifier unloads, its controls are restored. To hand control back to a previously enabled Magnifier Headless, run the installer with `-Disable`. If you manage both mods directly in Windhawk, enable one hide controller at a time.
- **Settings from the console.** `-WheelStep 20` sets a 20 % step on an existing install. `-Acceleration 35 -MaximumZoom 0` sets pinch acceleration and uses the native limit.

Components can be selected from PowerShell. Example: pinch and keyboard with a blue border:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/install-local.ps1 -Core On -Touchpad On -Mouse Off -BorderColor Blue
```

`-Core`, `-Touchpad`, `-Mouse`, `-MouseChord` and `-Border` accept `On` and `Off`. `-BorderColor` accepts `Red`, `Blue` and `Yellow`. Omitted settings keep their previous value, or the default on a new install.

Windhawk loads the mod into Explorer and Magnifier at sign-in; secondary Explorer folder windows unload immediately without installing hooks. Magnifier is prepared in the background at 100 % and can be reopened after closing with a pinch, **Win + wheel** or **Win + plus**. Symbol resolution can take a while on first start after a Windows update.

## Windhawk settings

### Windows quick menu

Press **Win + Alt + M** to open the native menu. When another application owns that shortcut, the mod tries **Win + Ctrl + Alt + M**. Run `build\pinch-zoom-host.exe --status-json` to see the registered combination in `menuShortcut`. If both are occupied, `build\pinch-zoom-host.exe --menu` still opens it. Use the arrow keys to navigate, Enter to choose and Esc to dismiss.

The menu can enable the mouse or touchpad independently, permit or suppress Magnifier's read-from-pointer feature, change the keyboard zoom step and choose a border color or switch the border off. A choice is saved for the current Windows user. Resetting the menu preferences restores Windhawk's settings. Windows keeps ownership of the main keyboard and numeric keypad zoom shortcuts.

In Magnifier, the default reading modifier is Ctrl + Alt. Press it with Enter to start or pause reading or click text with it held to read from that point. The Windows settings link opens the native view selector. Windows also switches directly with Ctrl + Alt + F (full screen), L (lens) or D (docked). The mod's continuous gesture zoom uses full-screen view. [Microsoft's Magnifier shortcuts](https://support.microsoft.com/en-us/accessibility/windows/magnifier/keyboard-shortcuts-for-magnifier)

Names match the mod's **Settings** tab.

### Optional features

- **Desktop zoom core** runs full-screen Magnifier and keyboard zoom. Touchpad and mouse controls depend on it.
- **Disable touchpad controls** returns three-finger gestures to Windows. Core and wheel follow their own settings.
- **Disable mouse controls** restores default Windows mouse behavior. Pinch and keyboard can still zoom.
- **Disable left/right click zoom toggle** keeps the wheel and passes ordinary clicks straight through. With the chord on, the first button can wait up to 45 ms. Mouse messages that Windows identifies as pen or touch pass through. [Identifying pen and touch events](https://learn.microsoft.com/windows/win32/tablet/system-events-and-mouse-messages)
- **Active zoom border color** selects red, blue or yellow. **Hide the active zoom border** hides the indicator; zoom stays available.

### Pinch and keyboard

- **Zoom sensitivity (%)** defaults to 100 %. **Pinch acceleration (%)** defaults to 35 %; 0 gives a proportional response. **Pinch activation threshold (%)** defaults to 3 %. **Reverse pinch direction** swaps zoom in and out.
- **Keep the pointer stationary during a pinch** skips Magnifier's synthetic pointer adjustments during the gesture; physical mouse movement still works. Protection ends when the fingers lift or the gesture is lost.
- **Maximum zoom (%)** set to 0 uses the native 100–1600 % range.
- **Keyboard zoom increment (%)** set to 0 keeps the Windows increment. **Progressive keyboard hold speed** defaults to 2: 1 uses standard repeat, 2–4 set the maximum speed. The ramp starts after holding the shortcut for 200 ms. Releasing keeps the visible scale and position.
- **Observe only (recognition without zoom)** tests gesture detection while keeping the current scale.

### Mouse and windows

- **Smooth mouse wheel zoom** controls continuous wheel zoom. **Wheel zoom per notch (%)** defaults to 20 % and accepts 1–100 %. One notch applies a factor of 1.2; fractional deltas count proportionally. Deltas are batched per frame with a 32 ms transition. When a pinch starts, pending wheel input is discarded and a zoom-in gesture keeps at least the last level confirmed by Magnifier.
- **Use Win + mouse wheel for zoom** enables **Win + wheel** and **Win + middle click**; the latter returns to 100 % and turns the mode off. Disabling it switches the zoom modifier to **Ctrl + Alt**.
- **Ctrl+Alt + mouse wheel switches windows** works in the Win profile, with pending travel capped at six steps and 200 ms. **Extra Ctrl+Alt mouse window actions** is off by default; when on, **Ctrl + Alt + middle click** maximizes/restores and **Ctrl + Alt + right click** minimizes.
- The simultaneous left + right click works without modifiers. In elevated windows, Windows receives the clicks directly. With the mode on, the side wheel becomes vertical scrolling; with it off, horizontal input is kept.
- **Switch windows directly with a horizontal three-finger swipe** switches one window per gesture: left goes forward, right goes back. Turn it off to use the Windows side switcher. Up and down swipes keep their Windows action.
- **Show Task View at 100 percent** restores the previous level and position when leaving Task View. Explicit zoom input also restores the previous view. The desktop stays zoomable, including after **Win + D**.

### Magnifier

- **Hide Windows Magnifier window and touch controls** hides the Magnifier UI while its engine stays available. **Suppress Magnifier startup feedback cursor** asks Windows to skip the blue startup indicator.
- **Disable Magnifier click-to-read and its reading cursor** prevents Magnifier reading via **Ctrl + Alt + left click** on supported builds. If reading was already active, exit it or reopen Magnifier. Narrator and other reading shortcuts are unaffected.
- **Native Windows Magnifier integration** combines pinch, continuous wheel and shortcuts. Turn it off to use the standard Magnifier controls.

## View and capture

For writing in full-screen Magnifier, enable **Text cursor** in Windows Magnifier settings and choose **Within the edges of the screen** for the text cursor. With mouse tracking enabled, choosing the same edge behavior for the mouse pointer lets you move it intentionally while typing. The mod leaves those Windows preferences under your control. [Microsoft's guide to Magnifier views](https://support.microsoft.com/en-us/accessibility/windows/magnifier/chapter-2-choosing-view)

**Settings → Accessibility → Magnifier** controls tracking of the mouse pointer, keyboard focus, text cursor and Narrator. With the pointer kept **within the edges of the screen**, the view pans when the pointer nears an edge. With it **centered on the screen**, the view pans continuously as the pointer moves.

The DirectComposition border compensates each monitor's zoom to keep a target thickness of five physical pixels on all four sides. It requests capture exclusion from Windows. In the OBS test, **Window Capture** and **Display Capture** with Windows Graphics Capture (WGC) shared content without the desktop magnification. DXGI captured the magnification on that machine. [Validation](VALIDATION.md) marks which measurements belong to earlier versions.

## Diagnostics

For scripts, `build\pinch-zoom-host.exe --status-json` prints one JSON object. Schema version 1 includes readiness for the Explorer host, gesture gate and Magnifier, their process IDs, the last Magnifier error and the Windows error opening the bridge. Exit 0 means the host is ready, 3 means it is absent or inactive and 1 means the bridge could not be inspected. This check can run with the mod stopped and does not start Magnifier.

Run from the x64 package folder:

```powershell
.\build\pinch-zoom-host.exe --status
```

Check for **Native gate: READY** and **Windows Magnifier: READY**. `actualZoom` is the level reported by Magnifier (or the active monitor on per-monitor builds). `--reset` requests 100 %. Resolution values `1` and `2` mean verified local profile and symbol resolution, respectively.

To inspect HID reports and count gestures for 30 seconds, run `.\build\pinch-zoom-host.exe --diagnose --seconds 30` with the Windhawk host disabled. Diagnostics count reports without storing finger coordinates.

Run `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/verify-install.ps1` from the extracted x64 package to compare the registered version and library name and the installed source and DLL hashes with the package manifest. The check runs without administrator privileges and reports whether Windhawk has the mod enabled. A disabled installation with matching files passes. Add `-RequireRunning` to also verify the packaged diagnostic host and require Explorer, the gesture gate and Magnifier to report ready with zero bridge and Magnifier errors. Use 64-bit PowerShell for this option. It also checks that the reported Explorer process belongs to the current session and has loaded the expected DLL from the Windhawk directory. A failed check exits with a nonzero code.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/measure-performance.ps1
```

The default sample measures CPU, memory and handles for the whole Explorer and Magnify processes. Use `-Seconds 30` for a longer passive observation.

| Option | Measurement |
|---|---|
| `-Offline -Seed 42` | Replays deterministic HID, three-finger and wheel input. Reports throughput and median, P95 and P99 nanoseconds per operation across timed batches after warm-up. Add `-Raw` for individual batches. |
| `-Probe` | Times 256 round trips to the Explorer host's message queue. This can run at the current zoom level. Results are in microseconds. |
| `-Exercise` | Briefly changes the native zoom level. Measures the time from submitting a request to observing its acknowledgement. Keep input still during this test. |

These measurements cover different parts of the input path. Measuring physical motion to visible pixels requires external timing equipment.

## Compatibility across Windows updates

The HID reader and gesture filter run in the desktop shell Explorer process. The Magnify component talks to that controller to apply targets to full-screen Magnifier. Native zoom integration supports Windows 10 (2004+, build `19041+`) and all Windows 11 x64 releases without pinning to a specific Windows build number. Pinch requires a Precision Touchpad with HID contacts. Lens and docked modes and the UAC secure desktop are out of scope. See [validation](VALIDATION.md) for pending combinations such as mixed DPI and different monitors.

Each bundled fast-path profile verifies the CodeView GUID and age, size, PE timestamp and target sections. When no bundled profile matches, exact MSVC x64 symbols are resolved through Windhawk's cache and Microsoft public PDBs—including 4- and 5-argument `StartSwipe` variants, click-to-read hooks, and per-monitor registry-save guards—before validating section permissions, `GWLP_USERDATA` window-procedure prologues, and runtime `OptionsKeeper` ranges.

For the active-monitor border and per-monitor zoom detection, `GetMagnificationDesktopMonitorMagnification` is discovered dynamically from `user32.dll` and live-probed instead of relying on hardcoded offsets. When Magnifier engages per-monitor zoom (whether via a known profile, `FullscreenMagnifier::IsPerMonitorZoomEngaged`, or live monitor-transform detection on first zoom), Better Magnifier automatically promotes to authoritative UI-level mode, applies active-monitor steps through `HandleSetZoomLevel` without per-frame registry writes, and keeps `Win + +/-` and Task View on native Windows handling.

If Windows changes an optional function, the engine keeps every feature whose function group is still complete. For example, without verified pointer protection, native tracking is used. Without the shell filter, the touchpad keeps its normal gestures and keyboard and wheel can still zoom if the engine is available. Without the core, the visible Magnifier and its standard shortcuts are used.

Cold start keeps one wheel notch for up to 1.5 seconds, or a first pinch increase of up to 3 % while all three fingers stay down. Lock, sleep and disconnect invalidate pending input. Diagnostics show engine capabilities and state.

**Win** alone still opens Start. During a mouse shortcut consumed by the mod, the observer masks Start activation with a neutral keystroke. If Windows rejects synthetic input due to UIPI, the physical event passes through. [SendInput and UIPI](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-sendinput) · [Menu mask key](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/A_MenuMaskKey.htm)
