# Better Visual reference

[Home](../README.md) · [Downloads](https://github.com/calinrus-dev/better-magnifier/releases/tag/v1.2.0) · [Validation](VALIDATION.md)

## Local install and update

The prebuilt package uses the standard Windhawk x64 installation. Keep the `build`, `mods` and `scripts` folders together. The installer verifies the source and DLL against `build/build-info.json` and writes the result to `build/install-result.json`.

- **Update.** Windhawk unloads the previous DLL before switching to the new one. If the DLL stays loaded, the previous configuration is restored. If Windhawk hangs while closing the mod, retry with Magnifier closed via **Win + Esc**.
- **Existing Magnifier Headless Mode.** The installer disables `magnifier-headless` and keeps it installed. When compiling in Windhawk, disable that mod before enabling Better Visual to avoid two hide controllers.
- **Disable.** Use **Disable** in Windhawk or run the installer with `-Disable`. If Magnifier is still open when the mod unloads, its controls are restored.
- **Settings from the console.** `-WheelStep 20` sets a 20 % step on an existing install. `-Acceleration 35 -MaximumZoom 0` sets pinch acceleration and uses the native limit.

Components can be selected from PowerShell. Example: pinch and keyboard with a blue border:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/install-local.ps1 -Core On -Touchpad On -Mouse Off -DarkMode Off -BorderColor Blue
```

`-Core`, `-Touchpad`, `-Mouse`, `-MouseChord`, `-DarkMode` and `-Border` accept `On` and `Off`. `-BorderColor` accepts `Red`, `Blue` and `Yellow`. Omitted settings keep their previous value, or the default on a new install. Dark mode only: `-Core Off -DarkMode On`.

Windhawk loads the mod into Explorer at sign-in. Magnifier is prepared in the background at 100 % and can be reopened after closing with a pinch, **Win + wheel** or **Win + plus**. Symbol resolution can take a while on first start.

## Windhawk settings

Names match the mod's **Settings** tab.

### Optional features

- **Desktop zoom core** runs full-screen Magnifier and keyboard zoom. Touchpad and mouse controls depend on it.
- **Disable touchpad controls** returns three-finger gestures to Windows. Core and wheel follow their own settings.
- **Disable mouse controls** restores default Windows mouse behavior. Pinch and keyboard can still zoom.
- **Disable left/right click zoom toggle** keeps the wheel and passes ordinary clicks straight through. With the chord on, the first button can wait up to 45 ms. Mouse messages that Windows identifies as pen or touch pass through. [Identifying pen and touch events](https://learn.microsoft.com/windows/win32/tablet/system-events-and-mouse-messages)
- **Dark mode for classic Windows dialogs** has its own setting, independent of the zoom controls.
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

### Magnifier and theme

- **Hide Windows Magnifier window and touch controls** hides the Magnifier UI while its engine stays available. **Suppress Magnifier startup feedback cursor** asks Windows to skip the blue startup indicator.
- **Disable Magnifier click-to-read and its reading cursor** prevents Magnifier reading via **Ctrl + Alt + left click** on supported binaries. If reading was already active, exit it or reopen Magnifier. Narrator and other reading shortcuts are unaffected.
- **Native Windows Magnifier integration** combines pinch, continuous wheel and shortcuts. Turn it off to use the standard Magnifier controls.
- **Dark mode for classic Windows dialogs** follows the Windows app theme and respects high contrast. It applies to specific dialogs and property sheets in Explorer and several Windows applets. Menus, the Control Panel home page and categories use native Windows resources.

## View and capture

**Settings → Accessibility → Magnifier** controls tracking of the mouse pointer, keyboard focus, text cursor and Narrator. With the pointer kept **within the edges of the screen**, the view pans when the pointer nears an edge. With it **centered on the screen**, the view pans continuously as the pointer moves.

The DirectComposition border compensates each monitor's zoom to keep a target thickness of five physical pixels on all four sides. It requests capture exclusion from Windows. In the OBS test, **Window Capture** and **Display Capture** with Windows Graphics Capture (WGC) shared content without the desktop magnification. DXGI captured the magnification on that machine. [Validation](VALIDATION.md) marks which measurements belong to earlier versions.

## Diagnostics

Run from the x64 package folder:

```powershell
.\build\pinch-zoom-host.exe --status
```

Check for **Native gate: READY** and **Windows Magnifier: READY**. `actualZoom` is the level reported by Magnifier. `--reset` requests 100 %. Resolution values `1` and `2` mean verified local profile and symbol resolution, respectively.

To inspect HID reports and count gestures for 30 seconds, run `.\build\pinch-zoom-host.exe --diagnose --seconds 30` with the Windhawk host disabled. Diagnostics count reports without storing finger coordinates.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/measure-performance.ps1
```

By default this samples five seconds of CPU and memory for the whole Explorer and Magnify processes. With `-Exercise`, a visible test changes zoom temporarily and restores the initial level; run it when touchpad and mouse can stay untouched. Measured latency is IPC delivery, bounded by the polling interval.

## Compatibility after Windows updates

The HID reader and gesture filter run in Explorer. The Magnify component talks to that controller to apply targets to full-screen Magnifier. Native zoom integration on Windows 11 x64 uses local profiles for the images of builds 26200.9711 and 26200.9974 with Windhawk 1.7.3. Pinch requires a Precision Touchpad with HID contacts. Dark mode has its own compatibility check. Lens and docked modes and the UAC secure desktop are out of scope. See [validation](VALIDATION.md) for pending combinations such as mixed DPI and different monitors.

Each local profile verifies the CodeView GUID and age, size, PE timestamp and target sections. Binary identity decides whether a profile can be used. When build 26200 has no matching profile, exact signatures are searched through the Windhawk cache and Microsoft PDBs. Addresses are validated before each function group is enabled.

On 26200.9974, Magnifier applies active-monitor levels in one-percentage-point steps. The mod accumulates wheel and pinch input before delivering those levels. Holding Win + plus/minus uses native Windows repeat. Task View follows Windows behavior on this profile.

If Windows changes an optional function, the engine keeps every feature whose function group is still complete. For example, without verified pointer protection, native tracking is used. Without the shell filter, the touchpad keeps its normal gestures and keyboard and wheel can still zoom if the engine is available. Without the core, the visible Magnifier and its standard shortcuts are used.

Cold start keeps one wheel notch for up to 1.5 seconds, or a first pinch increase of up to 3 % while all three fingers stay down. Lock, sleep and disconnect invalidate pending input. Diagnostics show engine capabilities and state.

**Win** alone still opens Start. During a mouse shortcut consumed by the mod, the observer masks Start activation with a neutral keystroke. If Windows rejects synthetic input due to UIPI, the physical event passes through. [SendInput and UIPI](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-sendinput) · [Menu mask key](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/A_MenuMaskKey.htm)
