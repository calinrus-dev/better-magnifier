# Better Magnifier reference

[Home](../README.md) · [Downloads](https://github.com/calinrus-dev/better-magnifier/releases/tag/v4.0.0) · [Validation](VALIDATION.md)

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

Open **Compatibility** (**Compatibilidad** in Spanish) with Magnifier running in full-screen view. It shows whether the zoom engine is connected, whether Explorer's three-finger gesture filter is available and whether Magnifier can protect the pointer during a pinch. These indicators describe the current session. A compatible touchpad and enabled input settings are also required to use three-finger zoom.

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

## Writing and focus tracking

With mouse controls active and pointer protection available, physical typing briefly protects the stationary mouse from Magnifier's own pointer repositioning. The existing input broker records only the last typing time and focused window handle for this decision. It does not record characters. Switching controls, moving the mouse, using a command shortcut, or ending a typing burst releases protection. Windows still decides when to pan to the text cursor. To restore standard pointer behavior even while typing, enable **Allow Magnifier to reposition the mouse while typing** in Windhawk.

To compare the same document using the native controls, open **Compatibility → Use Windows controls only** in the quick menu. This hands the active zoom level to Windows. Use the same menu to resume Better Magnifier at the current level.

1. Press **Win + Ctrl + M** to open Windows Magnifier settings. Select **Full screen** under **View**.
2. Under **Have Magnifier follow my**, select **Text cursor**. Under **Keep the text cursor**, choose **Within the edges of the screen**. Windows then pans as the insertion point approaches the edge of the view.
3. If you also use the mouse to pan, keep **Mouse pointer** selected and choose **Within the edges of the screen** for the pointer. **Keyboard focus** follows the active control as you navigate, for example when you press Tab. **Narrator cursor** follows Narrator while it reads. Choose the sources you use. [Microsoft’s guide to Magnifier views](https://support.microsoft.com/en-us/accessibility/windows/magnifier/chapter-2-choosing-view)

Flicker or unexpected movement while typing is under investigation. To narrow down a report, use a blank document at the zoom level where it happens. Note whether the whole view moves, only the insertion point blinks, or the zoom level changes. Compare typing with the mouse stationary to typing immediately after a pinch. If you try different Windows tracking settings, change one option at a time and record the result. [Report an issue](https://github.com/calinrus-dev/better-magnifier/issues/new?template=bug-report.md)

## View and capture

The DirectComposition border compensates each monitor's zoom to keep a target thickness of five physical pixels on all four sides. It requests capture exclusion from Windows. In the OBS test, **Window Capture** and **Display Capture** with Windows Graphics Capture (WGC) shared content without the desktop magnification. DXGI captured the magnification on that machine. [Validation](VALIDATION.md) marks which measurements belong to earlier versions.

## Diagnostics

For an intermittent jump while writing, open a blank document, zoom in, and run `build\native-performance.exe --observe-writing` from the extracted x64 package. Return to the document and type for 20 seconds. The command counts viewport excursions of at least 16 source pixels that return to within 4 pixels of their starting point in 1.5 seconds, while the foreground window, monitor, zoom and mouse position stay the same. It reports aggregate counts without reading keystrokes or text. Check `magnifiedSamples` and `win32CaretSamples` before interpreting a zero. Some editors expose their caret through UI Automation only. A recorded excursion identifies movement, not the component that caused it.

Developers can run `build\native-performance.exe --typing-live` to exercise a separate Win32 text field with directed keyboard messages and sample its caret, pointer and viewport. This visible test requires the mod and full-screen Magnifier. It preserves an existing zoom of at least 150% and otherwise requests a temporary zoom level. If another input takes control, it stops without overwriting the new level.

Use `build\native-performance.exe --typing-manual` to type with a physical keyboard in the same test field for 20 seconds. The summary includes the observed text-length changes, caret events and pointer protection counters. The text is discarded when the window closes.

From the extracted package, run the following command to inspect the active session. It also works with the mod stopped.

```powershell
.\build\pinch-zoom-host.exe --status-json
```

`hostReady`, `gateReady` and `magnifierReady` report the current state of Explorer, the shell gesture filter and Magnifier. Exit 0 means the host is ready, 3 means it is absent or inactive and 1 means the bridge could not be inspected. For a useful snapshot, open Magnifier, select full-screen view and run the command again.

The `compatibility` object in schema version 1 describes the native integrations available in the running session.

| Field | How to read it |
|---|---|
| `nativeResolver`, `shellResolver` | `profile` means a bundled profile matched, `symbols` means symbols were used, and `none` means no resolver is reported for that component. |
| `nativeError`, `shellError` | Diagnostic codes from the Magnifier and shell resolvers. Include the values alongside the readiness flags when reporting a problem. |
| `threeFingerGate` | The shell gesture filter is ready and supports classifying a three-finger swipe. |
| `pinchPointerGuard` | The native Magnifier component is ready and can suppress its own pointer adjustments during a pinch. |

For the numeric zoom level and additional counters, run the human-readable status command.

```powershell
.\build\pinch-zoom-host.exe --status
```

Look for **Native gate: READY** and **Windows Magnifier: READY**. The `actualZoom` field uses the available full-screen or per-monitor reader. A reader can be unavailable on some Windows builds. Use `--reset` to request 100%.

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

The packaged DLL targets x64 Windows. The resolver can try Windows 10 build 19041 and later, including Windows 11. Actual support depends on the Explorer and Magnifier binaries installed by Windows Update. The mod's three-finger input needs a Precision Touchpad that reports individual HID contacts. The native zoom integration uses full-screen Magnifier on the signed-in desktop. Windows handles lens and docked views and the UAC secure desktop. The validation log identifies the builds and hardware exercised in each release. [Tested configurations](VALIDATION.md)

Each bundled fast-path profile verifies the CodeView GUID and age, size, PE timestamp and target sections. When no bundled profile matches, exact MSVC x64 symbols are resolved through Windhawk's cache and Microsoft public PDBs—including 4- and 5-argument `StartSwipe` variants, click-to-read hooks, and per-monitor registry-save guards—before validating section permissions, `GWLP_USERDATA` window-procedure prologues, and runtime `OptionsKeeper` ranges.

For the active-monitor border and per-monitor zoom detection, `GetMagnificationDesktopMonitorMagnification` is discovered dynamically from `user32.dll` and live-probed instead of relying on hardcoded offsets. When Magnifier engages per-monitor zoom (whether via a known profile, `FullscreenMagnifier::IsPerMonitorZoomEngaged`, or live monitor-transform detection on first zoom), Better Magnifier automatically promotes to authoritative UI-level mode, applies active-monitor steps through `HandleSetZoomLevel` without per-frame registry writes, and keeps `Win + +/-` and Task View on native Windows handling.

| What the quick menu reports | What you can use |
|---|---|
| Zoom engine inactive | Open Magnifier with **Win + plus** and select full screen with **Ctrl + Alt + F**. If the component stays inactive, Windows’ own Magnifier shortcuts remain available. |
| Windows handles three-finger gestures | The system keeps its own gestures. The keyboard and wheel can still zoom when their required components are available. |
| Windows handles pointer tracking | Windows controls pointer movement during a pinch. Other available zoom features continue to work. |

Cold start keeps one wheel notch for up to 1.5 seconds, or a first pinch increase of up to 3 % while all three fingers stay down. Lock, sleep and disconnect invalidate pending input. Diagnostics show engine capabilities and state.

**Win** alone still opens Start. During a mouse shortcut consumed by the mod, the observer masks Start activation with a neutral keystroke. If Windows rejects synthetic input due to UIPI, the physical event passes through. [SendInput and UIPI](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-sendinput) · [Menu mask key](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/A_MenuMaskKey.htm)
