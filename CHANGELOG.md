# Changelog

## 4.0.0 — 2026-12-02

- While ordinary keys are typed into the same focused control, the mouse integration can briefly suppress Magnifier's synthetic pointer movements and clipping requests that would move the pointer. Real pointer movement, switching controls and command shortcuts release protection. This also covers printable keys in web editors that do not expose a Win32 caret. Windhawk has an opt-out.
- The **Compatibility** submenu shows which integrations are active. **Use Windows controls only** hands control back to Magnifier without resetting the current zoom. The menu remains available to switch back.
- Missing shell swipe symbols can leave Task View observation active. A verified Magnifier UI window can recover an existing full-screen session when the renderer window procedure is unavailable. The diagnostic JSON reports compatibility per component.
- Added an opt-in typing fixture, a passive viewport movement diagnostic, a Spanish quick-start guide and a GitHub issue template.

## 3.0.0 — 2026-12-02

- Open a native Windows quick menu with Win + Alt + M, or Win + Ctrl + Alt + M if the first shortcut is occupied. Adjust zoom, mouse, touchpad, point reading, border and keyboard increments. The numeric keypad still requires the Windows key. Menu preferences belong to the signed-in user and can be reset to the Windhawk values.
- During a three-finger pinch, small changes in contact radius accumulate against the last accepted radius. Moving the fingers together can keep the pinch active without sending repeated zoom targets. A meaningful reversal takes effect on its input frame.
- On the per-monitor backend, an already applied scale is acknowledged without repeating the native setter. A final pinch request delivered after lift also preserves the pointer during that call, then returns control to Windows for caret and pointer tracking.
- Standard wheel notches use direct multiplication or division. The benchmark suite covers ordinary and high-resolution wheel input, contact assembly, recognition, passive resource usage, host message latency and opt-in native zoom acknowledgements.

## 2.0.0 — 2026-12-02

- The Windows package includes a read-only installation verifier. It checks the registered version and library, compares the installed source and DLL with the release manifest, and can confirm that Explorer, the gesture gate and Magnifier are running. Existing installations retain their Windhawk mod ID and preferences.
- The Windows build and artifact upload now use GitHub Actions that target the runner's Node.js 24 runtime.

## 1.9.0 — 2026-12-02

- The diagnostic host provides `--status-json` for checking Explorer, the gesture gate and Magnifier independently. A stopped host can be inspected without creating a shared mapping, starting Magnifier or changing the zoom level.

## 1.8.0 — 2026-12-02

- Disabling Better Magnifier with the installer, or turning off its integrated hiding, returns control to Magnifier Headless when the installer had disabled it. Existing preferences, an absent registry value and manual changes are preserved. Failed updates restore the previous ownership state.

## 1.7.0 — 2026-12-02

- Wheel events retain their original capture time. A delayed host discards expired zoom and window-switch input after 200 ms. The cold-start window also expires 1.5 seconds after capture. Fresh input keeps working after a stall.

## 1.6.0 — 2026-12-02

- Hybrid touchpad reports now keep their scan time with the assembled frame. Continuations from different scans are discarded even when the first packet omits its timestamp. Untimed frames use the local clock for pinch acceleration.

## 1.5.0 — 2026-12-02

- A rejected touchpad frame cannot reuse the direction of a previous horizontal swipe and switch windows.
- Repeated pinch or wheel input respects the 1.5-second delay after Magnifier fails to start. An intentional close still allows a new gesture to reopen it immediately.
- Cancelled gestures must be released on the originating touchpad. A second touchpad can start a fresh pinch independently. Fingers held across unlock must be lifted before zoom resumes.

## 1.4.0 — 2026-12-02

- Failed upgrades restore the previous mod configuration and files. A failed first install removes the new mod key and DLL.
- Windhawk receives a distinct settings change marker after all preferences have been saved, including for two updates in the same second.
- Concurrent installers for this mod are rejected while installation or recovery is in progress.
- The diagnostic host reports a zero heartbeat age when a host update overlaps sampling. An unavailable heartbeat is reported as `-1` milliseconds.
- Includes the fixes made after 1.3.0 for loading Magnifier, preserving touchpad settings across unlock, and unloading the previous mod.

## 1.3.0 — 2026-12-01

- Renamed back to **Better Magnifier**. Local installs preserve `local@kde-pinch-zoom` and existing zoom/input settings.
- Removed legacy dialog dark mode (`darkLegacyWindows`), classic applet `@include` targets, unused `smoothing`/`mouseFollow`/`edgeMargin` setting reads, and `-lgdi32`. Secondary Explorer folder processes unload immediately without hooks.
- Removed the Windows build `26200` hard-lock: symbol resolution works across Windows 10 (2004+, build `19041+`) and Windows 11 x64 via Windhawk's cache and Microsoft PDBs, including `s_WindowProc`/`StaticWndProc` reload recovery (verified by `GWLP_USERDATA` prologue scan), click-to-read hooks, 4- and 5-argument `StartSwipe`, and `OptionsKeeper` range validation.
- Discovers and live-probes `GetMagnificationDesktopMonitorMagnification` dynamically from `user32.dll` and auto-promotes to authoritative UI-level per-monitor zoom at runtime (`IsPerMonitorZoomEngaged` or live monitor-scale probe), while suppressing `PerMonitorZoomManager::SaveToRegistry` writes during pinch and wheel updates.
- Hot-path fixes and optimizations: `WM_MOUSEMOVE` fast-path for high-polling mice, signed tick-skew handling in side-wheel scrolling and button chords, precomputed HID slot physical dimensions and deduplicated pinch radius math, adaptive 16 ms / 250 ms `ZoomBorder` polling when idle at 100 %, zero-allocation window eligibility, and scoped HID arrival/removal handling.

## 1.2.0 — 2026-11-26

- Adds verified local Magnify and Explorer profiles for Windows 11 25H2, build 26200.9974. Pinch and wheel use the Magnifier path that sets the active monitor's level.
- Without a local profile, the adapter searches exact signatures and uses the Windhawk symbol cache. Pointer protection is an optional group; native tracking remains available if that function changes.
- The first pinch is held until it can be sent to Magnifier if Magnifier's state changes during startup.
- Magnifier waits until each target is fully written before receiving it. Reset to 100 % keeps priority.
- The border uses each monitor's position and scale to keep its thickness while zoomed.
- Windows draws popup menus again. The optional theme applies to supported dialogs and property sheets.

## 1.1.0 — 2026-11-26

- The first zoom change confirms the target once it reaches the renderer. A deferred start processes the latest pending request, even if the fingers were already lifted.
- Core, touchpad, mouse and dark mode are selectable in Windhawk and in the x64 installer. The border can be red, blue or yellow and has its own toggle.
- The left + right button chord has its own toggle. Pen and touch compatibility events pass straight to Windows.
- Native zoom requires Windows 11 x64, build 26200. Existing settings are kept on update.

## 1.0.0 — 2026-11-26

- Better Magnifier is renamed **Better Visual**. Local installs keep their ID and settings.
- The wheel keeps the mode on when returning to 100 %; a pinch back to 100 % turns it off. Switching from wheel to pinch discards pending movement, and a zoom-in gesture keeps at least the level confirmed by Magnifier.
- Pointer protection is released as soon as the pinch ends or tracking is lost.
- The border keeps five physical pixels. All four sides update together and the transparent window is excluded from pointer hit-testing.
- The side wheel scrolls vertically while the mode is on. The converted event leaves the input hook and is tagged so it does not re-enter zoom.
- Dark theme for supported classic Windows 11 interfaces. Follows the Windows app mode and respects high contrast.
- Unified test execution; detailed output kept with `-Verbose`. The installer reads targets from the metadata and checks that the previous DLL unloaded before switching.

## 0.8.3 — 2026-11-26 (experimental)

- The mode stays on after a pinch while the view is zoomed and turns off at 100 %. The manual chord keeps the current level.
- The installer waits for the previous mod to unload cleanly. If Windhawk keeps the DLL loaded, it reverts to the previous selection.
- Magnifier is hidden once both components are ready. The border uses a static WARP resource and frees its resources after the in-flight update finishes.

## 0.8.2 — 2026-11-25 (experimental)

- The left + right chord toggles mouse mode at the current level. With the mode on, middle click returns to 100 % and the side wheel scrolls content vertically.
- The main wheel keeps every delta and adjusts the target from the first frame with a short transition. Pinch starts from the visible magnification and cancels pending wheel movement. Pointer protection expires if the touchpad loses the release report.
- DirectComposition compensates the screen transform with fractional geometry so the border keeps five physical pixels even at high zoom.
- Control limited to one host per session; mod-owned windows and HID registration are cleaned up; visibility and settings updates are delivered to each window's owning thread.

## 0.8.0 — 2026-11-25 (experimental)

- Simultaneous left + right click toggles zoom mode; the plain wheel zooms while it is on. Three-finger pinch, Win+wheel and Win+plus/minus (including numpad) are kept.
- Thin, independent red border with Windows capture exclusion. Window capture shares the app without desktop zoom.
- The reader reuses buffers for HID reports and avoids allocations in the three-finger recognizer.

## 0.7.5 — 2026-11-09 (experimental)

Release bundling the fixes after 0.7.0. Intermediate versions were not published as releases.

- Fix for disconnection when temporary Magnify instances open: native metadata isolated until the real UI is authenticated, per-process lease, owner-gated cleanup. Relays neither replace the renderer PID nor clear shared state on exit.
- The Start mask is also applied before forwarding Win-UP when that keypress was used with the mouse. Robust to Win auto-repeat and left/right pairs. Win alone and keyboard shortcuts still pass without synthesized modifiers.
- A new wheel trajectory uses the real capture time, capped at 16 ms, and skips the empty first 100 % send. Keeps fine deltas and reversal rules; does not inject Win+plus to activate the engine.
- Filters asynchronous echoes from the native setter during a managed target. Prevents image snap-back and cancellation of wheel/held keyboard; the first tap and explicit native commands keep priority.
- Win+middle click confirms the return to 100 % on the active renderer, even if the native UI setter defers its update. Avoids marking complete a reset that still looked zoomed.
- Adaptive tracking for free-spin wheels: default gain 50 % per notch and a separate fast limit of 1000 %/s, 40 ms transition and pending travel, normal precision unchanged, momentum cancelled on reversal. Adjustable; disable with `wheelFreeSpinMaxRate=0`.
- Diagnostics for Start masks and window-switch results, with protocol v14 to separate data from earlier revisions.

## 0.7.0 — 2026-11-09 (experimental)

- Default wheel gain 35 %, keeping fractional deltas and the rate limit.
- Full window cycling per notch, including bursts, with asynchronous focus confirmation; failures neither advance the order nor restart two-window loops.
- Win+wheel profile for zoom, Win+middle click to 100 % and Ctrl+Alt+wheel to cycle windows. Previous Ctrl+Alt profile configurable. Optional extra maximize/restore/minimize actions, off by default.
- Dedicated thread for short hooks, resync after lock, and a key-polling-free path for normal mouse movement; observed keyboard always passes through. One neutral mask per consumed Win press; no synthesized modifiers. DOWN/UP paired even if the modifier is released first.
- Progressive held keyboard after 200 ms, without multiplying native jumps. Continuous factor, bounded clock, stops at the visible level/position; reversal without dragging ahead-of-time targets.
- UI at 100 % ready for the first zoom without requiring an existing renderer. Shared fine priming for pinch, wheel and keyboard requests; lens/docked modes keep native controls.
- The desktop is no longer mistaken for Task View. Multitasking suspends/restores global zoom; new explicit input wins, keeping the trajectory and discarding stale revisions.
- Cold first pinch limited to 3 % and to the same gesture still being active; startup wheel intent limited to one notch and 1.5 s; cancelled by reset, new gesture, session and native commands. Free spin without deferred queues.
- Optional, reversible suppression of "read from here" and its special cursor, tied to the exact identity of the verified Magnify. Ordinary clicks and Narrator are not intercepted.
- Renewed tests and an independent three-agent review. Hardware checks and limitations are in `docs/VALIDATION.md`.

## 0.6.1 — 2026-11-08 (experimental)

- Holding Win+plus/minus applies ×2 to repeats, configurable 1–4, including OEM and numpad keys. The first tap, Magnifier buttons and global keyboard repeat are unchanged.
- Release locks the decimal factor and position Windows was rendering, discarding stale repeats. New wheel/pinch input or reset cancels tracking without overwriting its result.
- The change requires verified capabilities and falls back to native behavior otherwise. Pausing the mod also disables acceleration.
- 277 automated checks, including 42 new specific ones. Installed locally; physical validation of the new feature pending.

## 0.6.0 — 2026-11-08 (experimental)

- Default wheel sensitivity 20 %, fine first decimal step and configurable rate control for free-spin wheels. Per-revision bounded accumulator; 200 ms expiry without a per-delta message queue.
- Terminal gesture cancellation: no Continue/Finish after Cancel or a failed Start. Cleanup on failed Continue. Side activation via SetForegroundWindow without implicit Alt/Ctrl+Tab.
- Native keyboard commands override multitasking suspension, including a still-pending one.
- Offline profiles tied to exact binary identity, section validation and independent capabilities. Native Magnifier stays operational if an interface is incompatible.
- Optional startup-indicator suppression through a public Shell interface; a failure there does not block opening Magnifier.
- 235 automated checks. The user confirmed key/click recovery, the first step and controlled free-spin wheel alongside pinch and keyboard.

## 0.5.0 — 2026-11-08 (experimental)

- New name: Better Magnifier. Keeps the mod ID so existing installs update.
- Ctrl+Alt+wheel with proportional travel, high-resolution deltas and a finite decimal transition. Configurable sensitivity and duration.
- Keyboard, pinch, multitasking, pause and session changes invalidate the trajectory and stale wheel events. Pointer protection between frames.
- Native Magnifier processes each event once; the global hook only wakes a closed Magnifier and does not replay stale travel.
- Early shell module load, bounded retries and separation of lock and sleep. Win+Esc keeps Magnifier closed until new physical input.
- 172 local automated checks. The user confirmed smooth wheel, input alternation and close/reopen. Check after a Windows restart pending.

## 0.4.0 — 2026-11-08 (experimental)

- Direct window switching with horizontal swipes, configurable, one window per gesture, no per-window zoom profiles.
- Global zoom across window switches. Task View and Show desktop appear temporarily at 100 %, restoring level and position when the last of those views closes.
- Fixes late/repeated native gesture start, single cancellation of a late-confirmed pinch, and starts with provisional contact data.
- Temporary renderer rebuilds are no longer treated as Magnifier closing. Native factor changes also rebase the pinch even when they bypass the UI controls.
- Pointer protection covers ClipCursor, which can move the pointer without a synthetic move. Slow pinch verified; keyboard behavior kept.
- 135 automated checks, including real callbacks with a simulated backend. Installed locally with both components READY. The user confirmed slow pinch, keyboard, swipes and zoom restore on this machine.

## 0.3.2 — 2026-11-08 (experimental)

- Configurable pointer protection, on by default: blocks Magnifier's synthetic moves during a pinch and while three fingers stay down.
- Keeps real mouse movement, native keyboard behavior and normal swipes.
- Diagnostics report the number and origin of skipped adjustments without storing finger coordinates.
- 27 native adapter tests, plus 48 core and 21 runtime/ABI: 96 total.
- The user confirmed the decimal path was smooth and, later, that the pointer stayed put and windows stopped jumping during a held pinch.

## 0.3.1 — 2026-11-08 (experimental)

Pending: hardware smoothness and unexpected pointer movement. This iteration is not considered stable.

- Continuous decimal factors during pinch; single priming per interface and thread/base-version control to avoid stale requests.
- Integration with the native Magnifier engine, keeping Windows shortcuts and animations, including numpad.
- Level sync between keyboard and pinch. Native changes invalidate stale requests and are adopted before the next finger movement.
- Configurable speed-based acceleration; HID timing and immediate response when reversing at a limit.
- Default 400 % cap removed. Native mode uses the Windows range, up to 1600 %.
- Mouse tracking through the native Windows controller, respecting its accessibility settings.
- Built-in hiding of the Magnifier window and touch controls, on by default and reversible.
- Win+Esc leaves Magnifier closed. A new pinch can start it; travel received during startup is discarded to avoid jumps.
- Native helper woken by input notifications, idle wait. Windows build check in both processes.
- Installer keeps settings, checks source/DLL match and restores the previous configuration on error.
- Removed duplicate updates, false keyboard changes and native work restarts on repeated percentages. Safe teardown of the internal message window, including the reentrant case.
- 48 core tests, 21 runtime/ABI, 20 native adapter and an optional integration test with five checks.

## 0.2.0

- Native gesture filter in Explorer to tell pinches from multitasking swipes.

## 0.1.0

- Prototype with HID recognition and zoom through the standalone API. Physical testing showed conflicts and lag.
