# Validation

Review date: 2 December 2026.

## 4.0 compatibility and writing

The compatibility tests remove individual Magnifier and Explorer symbols from the resolver input. With a verified Magnifier UI window procedure and no renderer window procedure or bootstrap callback, the adapter can recover an existing full-screen UI. An adapter test recovers a 175% level without writing to the renderer and rejects the same operation in lens mode. Without a complete three-finger swipe group, Explorer can still observe Task View while Windows receives the original gestures. The generic private-symbol route is limited to the supported NT major family.

The writing fixture uses a real Win32 EDIT window, directed key messages and the resulting native caret events. On the installed 3.0 baseline at 200%, 216 characters produced 216 caret location events and zero keyboard-focus changes while typing. The pointer and the measured viewport were stationary. The caret was outside the measured viewport for 2.062 seconds with Windows keyboard-focus tracking on and 2.064 seconds with it off. Both runs restored the original zoom. This test reproduced the caret leaving view. It did not reproduce the brief return jump reported during physical typing. The settings comparison did not support changing the user's keyboard-focus preference.

The same editor produced a stationary viewport with Windows' separate-per-display and shared zoom modes. Both were checked using the measured global and per-display transforms. Starting at 200% through the native keyboard-command path also left the measured viewport stationary. The original system settings and scale were restored after these experiments.

Broker and adapter regressions exercise physical typing with a simulated focus handle, the absence of a Win32 caret in a web editor, stationary mouse messages, real mouse movement, application shortcuts, Tab navigation, focus changes, stale input and native-only mode. They also verify that only clipping requests that would displace a protected pointer are released. Directed messages in the editor fixture do not go through the global low-level input broker.

The Windows x64 build passed 1,221 C++ checks plus PowerShell installer and file verification tests. The installed 4.0 DLL matched the manifest, all 32 previous Windhawk preferences matched, and the engine, shell gesture filter and pointer protection were available. The Compatibility submenu and its Windows-only action were present on the live Spanish desktop. In the 4.0 directed fixture, the caret again generated 216 events, the viewport stayed stationary, and the caret was outside it for 1.44 seconds. The fixture restored its original 100% zoom. This run registered no physical typing markers.

## 3.0.0 input, viewport and performance audit

The pinch regression moves all three contacts together by 12 mm horizontally and 6 mm vertically while their separation fluctuates by ±0.06 mm. Over 480 reports at 125 Hz, 2.0 generated 480 zoom targets and oscillated by 2.48 percentage points. The 3.0 recognizer emitted zero additional targets and maintained the pinch state until lift. Slow 0.02 mm steps accumulate. An intentional 0.18 mm reversal is accepted on its first report.

Separate native-adapter tests keep nonzero viewport offsets through four targets that round to 125%. They verify that the native setter is skipped and both offsets stay fixed; the subsequent change to 130% is applied. Another regression delivers the last pinch update after finger lift and checks that this call cannot recenter or clip the stationary pointer. These are simulated sensor and renderer tests.

### Offline measurements

The 2.0.0 and 3.0.0 source trees ran the same benchmark harness on Windows 11 x64, Intel Core i7-12700H, Windhawk Clang 20.1.3, `-O2`. Twelve pairs alternated the order of the two executables. Each run used seed 20261202, one pinned logical processor, 24 warm-up batches and 160 measured batches of 4,096 operations. The table gives the median of each version's per-run percentiles. Values are nanoseconds per operation, averaged within each batch.

| Workload | 2.0 P50 | 3.0 P50 | 2.0 P95 | 3.0 P95 | 2.0 P99 | 3.0 P99 |
|---|---:|---:|---:|---:|---:|---:|
| Standard wheel notch | 189.66 | 99.08 | 231.09 | 112.51 | 326.60 | 216.20 |
| High-resolution wheel | 188.07 | 185.71 | 220.36 | 247.07 | 401.07 | 474.78 |
| Three-finger recognition | 170.21 | 169.35 | 193.43 | 191.61 | 263.83 | 277.37 |
| Hybrid HID frame assembly | 11.13 | 11.94 | 12.21 | 12.77 | 17.33 | 20.32 |

The direct wheel-notch calculation had a lower median in all 12 pairs. Both wheel traces and HID assembly retained identical checksums. The pinch checksum changed with the new spatial filter. Screen latency and physical touchpad feel require different measurements.

### Installed Windows 11 measurements

The x64 suite passed 1,191 C++ checks plus PowerShell installation, verification and benchmark checks. After upgrading from 2.0, the installer retained all 32 existing Windhawk settings. The verifier matched the loaded Explorer DLL to the build manifest. The Spanish quick menu opened using the registered fallback, Win + Ctrl + Alt + M. The host continued responding while the menu was open.

| Measurement | 2.0 | 3.0 |
|---|---:|---:|
| Native zoom requests acknowledged | 40/40 | 40/40 |
| Zoom acknowledgement median / P95 / P99 (ms) | 15.54 / 16.08 / 16.27 | 15.65 / 16.18 / 16.83 |
| Initial and restored magnification | 101% | 475% |
| Explorer message round trip, median / P95 / P99 (µs) | 343 / 950 / 1,615 | 372 / 918 / 1,404 |
| Passive CPU, Explorer / Magnifier (% of one core) | 1.83 / 3.66 | 1.24 / 2.17 |

Each zoom test restored its own initial level with zero timeouts. Its timer includes polling for acknowledgement. The Explorer probe sent 256 messages per run and the table takes the middle of three runs for each percentile. Neither measurement includes the time from contact to visible pixels. The two five-second passive samples cover the entire processes. Private memory and handle counts stayed flat in both samples.

## Stabilization plan

### 1.6 through 2.0

| Version | Change | How to check it |
|---|---|---|
| 1.6 | Assemble HID contact frames using their own scan timestamps. | Feed partial, conflicting and untimed reports to the recognizer. |
| 1.7 | Expire wheel events from the moment of capture. | Stall the wheel consumer, advance the clock and check window switching and zoom. |
| 1.8 | Restore the legacy Magnifier Headless setting when integrated hiding is released. | Test takeover, release and rollback with an isolated registry fixture. |
| 1.9 | Report live component readiness in a machine-readable format. | Parse the diagnostic response and check its exit status on Windows. |
| 2.0 | Verify an installed copy against a release package. | Test modified files and run the verifier after a real upgrade. |

Each milestone has its own x64 build, automated suite, commit, tag and release package.

### 1.4 and 1.5

| Milestone | Work | Acceptance check |
|---|---|---|
| 1.4.0 | Make installation and failure recovery predictable. Correct heartbeat diagnostics. | Exercise failed first installs and upgrades in isolation. Build the Windows x64 DLL and run the complete suite. Verify the source and DLL against the manifest inside the release package. |
| 1.5.0 | Fix reproducible gesture and input lifecycle faults. | Reproduce each fault with simulated input, then run the regression and full suite. After upgrade, check the installed version, hashes and the live status of Explorer and Magnifier. |

Physical pinch, wheel feel, mixed-DPI displays and recovery across a real suspend/resume require separate hardware checks.

## 1.6.0–2.0.0 results

- On Windows 11 25H2 x64 with Windhawk 1.7.3, the 1.6.0 build passed 1,135 C++ checks. Each build from 1.7.0 through 2.0.0 passed 1,141: 64 mouse, 82 core, 187 runtime/ABI, 122 broker, 446 native adapter, 27 gate, 14 launch feedback and 199 keyboard hold.
- Installer regressions cover the handoff to Magnifier Headless using a simulated registry. The 2.0 verifier tests cover damaged and missing files, disabled registrations, missing components and an older DLL still loaded in Explorer.
- Before the upgrade, the 2.0 verifier correctly rejected the installed 1.5.0 registration even though the Explorer host, gesture gate and Magnifier all reported ready.

## 1.5.0 status

- On the same Windows 11 x64 system, all 1,133 C++ checks passed: 64 mouse, 80 core, 181 runtime/ABI, 122 broker, 446 native adapter, 27 gate, 14 launch feedback and 199 keyboard hold. The PowerShell rollback, settings and installer lock tests also passed.
- New regressions exercise rejected contact frames after a horizontal swipe, repeated input after a failed Magnifier launch, deliberate close/reopen, device-specific release and gestures held across unlock. Tests use simulated contacts and clocks.

## 1.4.0 status

- On Windows 11 25H2 x64 (26200.9974) with Windhawk 1.7.3, the regular build passed all 1,124 C++ checks with warnings treated as errors: 64 mouse, 77 core, 175 runtime/ABI, 122 broker, 446 native adapter, 27 gate, 14 launch feedback and 199 keyboard hold.
- Installer tests use an in-memory registry and temporary files. They cover failure before registry setup, a failed first install and upgrades with or without prior settings. They also cover two updates in the same second, a backwards clock adjustment and a second installer competing for the lock.

## 1.3.0 status

- **1,107 automated checks passed** (`64` mouse shortcuts, `76` core, `169` runtime/ABI, `121` broker callbacks, `439` native adapter, `25` shell gate, `14` launch feedback, `199` keyboard hold) built with Windhawk 1.7.3 Clang (`-Wall -Wextra -Werror`) and executed under Wine; the `windows-latest` GitHub Actions workflow validates native Windows x64 compilation and all automated test binaries.
- Automated regression checks cover multi-build symbol eligibility (Windows 10 `19041+` and Windows 11), `GWLP_USERDATA` prologue verification on synthetic PE executable sections, dynamic per-monitor attach and cold-prime auto-promotion, `SaveToRegistry` suppression during pinch/wheel frames, `OptionsKeeper` ABI bounds fail-closed checks, `-1 ms` tick-skew handling in side-wheel replay and button chords, `WM_MOUSEMOVE` fast-path forwarding, and `Decision::radius` consistency.
- Physical hardware validation of `1.3.0` on Windows (three-finger pinch, mouse wheel and chord, multi-monitor border, and Windows update/restart checks) is pending user testing on Windows.

## 1.2.0 status

- 1,091 automated checks passed. The production resolver identified the machine's three images, mapped without execution and without downloading symbols.
- Windows 11 25H2 26200.9974. Version 1.1.0 started via symbols and lost the recovery through Magnify window procedures and the point-to-read profile. [Microsoft KB5132061](https://support.microsoft.com/en-au/servicing/os/windows-11/2026/11/kb5132061-windows-11-24h2-25h2-26h2-security-update).
- Current Magnify, twinui.pcshell and Explorer profiles verified against the matching Microsoft PDBs. Functions checked in executable code and the desktop flag in writable data. Earlier profiles preserved.
- The first build updated the global level while Windows used the monitor level. The current profile delivers pinch and wheel to the native controller that applies the active monitor's level. The user confirmed visible zoom with both inputs on 26200.9974.
- A test reproduces losing the first pinch if the Magnifier revision changes between reading state and sending. The fix keeps the request and sends it once after syncing state.
- Another test reproduces losing a request if Magnify receives its sequence number before the write finishes. Delivery waits for complete data. Explicit reset keeps priority.
- The per-monitor reading measured 494 % with the classic reading at 100 %. The border compensates scale and offset of its monitor. Geometry tests project all four sides to five physical pixels with different scales, view offsets and negative origins.
- With the final build installed, the user confirmed the border keeps its thickness on all four sides when zooming in and back toward 100 %.
- Wheel-to-pinch handoff tested with a 235 % target and a 100 % classic reading. The first pinch frame keeps the target; the next reduces zoom gradually.
- Tests cover per-group degradation when optional functions are missing, including pointer protection, and compatibility with verified images. They are separate from physical-hardware gesture tests.

## 1.1.0 status

- 1,028 automated checks passed with the Windhawk x64 compiler.
- The adapter simulates a first zoom whose renderer change is deferred: existing renderer, later renderer creation, fast finger lift and stale-request discard.
- Tests verify touchpad and wheel can be disabled separately, disabling the chord passes clicks through, and events identified as pen or touch are forwarded directly.
- A hidden-window test verified that switching the border to blue and yellow keeps its geometry and capture exclusion, and that it can be hidden and shown again.
- Physical test on the development machine: after updating to 1.1.0, the user made a short pinch, lifted quickly and moved the pointer to an edge. The zoomed view followed the pointer again. Other adapter scenarios use a simulated renderer.

## 1.0.0 status

- 1,007 automated checks passed with Windhawk x64. Input tests cover reaching 100 % by wheel and by pinch, wheel reversal from 100 % and handoff between the two devices, including a first zoom-in pinch with a stale composition sample. Synthetic suites do not touch the desktop.
- Tests verify pointer protection is released immediately, even if the adapter rejects a target and the gesture must be abandoned.
- The broker verifies side scrolling in both directions, its own event passing without recapture, and expiry on disarm or mode change. Uses simulated endpoints.
- A hidden-window border test verified WARP, exclusion affinity, input-disabled window, a simulated move at 1600 % and unload. Geometry tests check five pixels on all four sides. Optical tests documented for 0.8.2 apply to its earlier implementation.
- An isolated test loaded the compiled DLL and checked dialog and edit colors in a Windows DC, and the dark button resource name. It does not open Explorer UI.
- Dark theme follows `AppsUseLightTheme` and is skipped in high contrast. Controls use dark resources available in the system. Private functions are enabled only after verifying library identity and addresses. When Windows updates those binaries, dependent coverage may need a profile review.
- Reviewed: standard context menu, property sheet controls and several built-in Windows 11 applets. The prototype that queried the Shell from DirectUI painting was removed after an unresponsive Explorer window was observed. Control Panel main content and categories keep the Windows style. Windows Tools, the persistent menu bar, third-party apps, modern views and fully owner-drawn controls depend on their own theme.
- Windows provides its own theme for copy, move and delete operations in recent versions; support depends on the system version. [Windows 11 notes](https://support.microsoft.com/en-gb/servicing/os/windows-11/2025/12/december-1-2025-kb5070311-os-builds-26200-7309-and-26100-7309-preview).
- The Windows API can theme the frame and apply resources to controls. The client area of a classic window needs specific handling. [Microsoft documentation](https://learn.microsoft.com/windows/apps/desktop/modernize/apply-windows-themes).

## 0.8.3 status

- 921 checks passed with Windhawk x64. Covered: mode above 100 % after lifting fingers, return to normal size, numpad shortcuts and wheel/pinch/keyboard handoff.
- 0.8.2 startup checked after a restart, with host and Magnifier ready at 100 %. Windows logged an unexpected shutdown with no associated stop code.
- Tested with simulated processes: the installer waits for the previous DLL to exit and aborts if it stays loaded. The script has no restart or process-termination calls.
- A hidden test host created the four strips with WARP and exclusion affinity. Tested reentrant close, recovery on re-enabling the mode and resource reuse during scale changes.

## 0.8.2 status

- 904 checks passed; x64 build with warnings as errors. Tested: mode toggle without changing the factor, fractional deltas, 32 ms interpolation, reversal, middle click and side-wheel conversion. Wheel/pinch handoff verified, including pending requests and a missing release report, with simulated endpoints.
- The Keychron M6 profile on CachyOS was inspected read-only. In KWin 6.8.3 the main wheel uses a factor of 1.2 and the side wheel scrolls vertically in that mode.
- A DirectComposition test measured five physical pixels of saturated red in GDI and Desktop Duplication at 100 %, 800 % and 1600 %. The optical check used a temporary strip and restored the initial view. The production renderer verified capture exclusion on its four strips in a separate test.
- The Windhawk service was set to automatic start and running. Startup and unload checks cover controller ownership, adapter resources and messaging. Full Windows restart pending.

## 0.8.0 status

- 747 checks passed; x64 build with `-Wall -Wextra -Werror`. Broker, adapter and recognition tests use simulated input.
- On Windows 11 25H2 (26200.9711), a test window kept its four color regions, position and size in Windows Graphics Capture per window and per monitor, going from 100 % to 150 % with native Magnifier. GDI and Desktop Duplication (DXGI) captured the magnification on this machine. In OBS, the Windows Graphics Capture method shares the image without local magnification.
- The border requests capture exclusion from the compositor before showing. Zoom mode availability and capture validation require full-screen Magnifier.
- Local 0.8.0 install verified by source and DLL SHA-256. Host and Magnifier reported READY with mouse hooks loaded. During use, the wheel was active and zoom reached 154.99 %. Guided physical test of pinch and button chord pending.
- With the mode on, the compositor confirmed four visible 2-pixel strips with exclusion affinity 0x11. The border was absent from WGC (window and monitor) and DXGI (monitor) test frames.

## 0.7.5 status

- 0.7.0 regression observed on the machine: the shared PID belonged to a Magnify instance that exited with code 0, while another instance was alive with `MagUIClass`, full screen and the mod's endpoint. Native shortcuts still updated counters, but the host considered the backend disconnected. Reassigning only the PID to the validated owner restored READY without simulating keys or changing zoom. This temporary recovery is not presented as a permanent fix.
- The user confirmed Start appeared when releasing Win after using the wheel. The hook now keeps the consumed-mouse mark and masks the release before `CallNextHookEx`, including Win auto-repeat and L/R pairs. Tests use fake endpoints; `keybd_event` does not report success, so the release counter records attempts.
- First wheel: an extra host-owned frame was identified, not a 120-unit threshold. The initial trajectory uses the real capture with at most 16 ms lead and skips the no-op 100 % RPC. Unmeasured latency is not attributed to Windows, and Win+plus is not simulated.
- 705 checks passed: 86 core, 64 mouse helpers, 118 runtime/ABI, 59 broker callbacks, 140 native adapter, 25 shell, 14 launch and 199 progressive keyboard. DLL, host and integration built with `-Wall -Wextra -Werror`. Visible integration not run.
- NativeMapping keeps a private registry before the UI. Adversarial tests cover concurrent candidates, exiting relay, rejected lease, fallback publication, late callbacks, allowed metadata, preserved configuration/requests and a single worker start after UI authentication.
- Installed locally with source/DLL SHA-256 comparison and enabled version. Components reported READY, nativeCaps=0x7f, gateCaps=0x7, lastError=0. A later passive capture logged initial and release mask pairs without SendInput failures; the release counter is still only an attempt, not proof that Start stayed closed.
- An earlier passive capture showed real snap-backs (102.61 → 100.50 %) without new native commands. Delayed asynchronous setters were isolated: they no longer reach the renderer while the managed target is active. Tests cover late echoes and explicit-command priority without blocking mouse tracking.
- The user reported Win+middle click did not reset the image. A path published 100 % after the UI setter even if it deferred the renderer change; the echo filter could then discard that pending change. Reset now syncs the active native renderer before confirming. The test uses a fake UI with deferred update; no real input.
- After fixing asynchronous zoom echoes, the user confirmed smooth wheel and held keyboard. A later 39.98 s passive capture logged three held presses, including numpad keys: − for 1875 ms (449.46 → 102.31 %), + for 1546 ms (102.11 → 516.13 %) and − for 1875 ms (516.13 → 103.86 %). The freeze counter advanced in the same sample or within 32 ms after release; not an exact physical latency measure. That capture logged no new wheel events. Private CSVs are not distributed.
- New free-spin adaptation: tests for delta subdivision, fast volume, explicit 8×/s limit, 40 ms plus one frame finish, one-unit reversal, cancellation, clock discontinuity and edge exit. A fake microbenchmark of 10,000 mailbox entries took 223 µs on this machine; it does not measure full cost or hardware latency.
- The user confirmed the free-spin revision with 35 % gain and 700 %/s fast limit tracked spin and braked well, then asked for more travel: final 0.7.5 uses 50 % and 1000 %/s. After installing, the user confirmed enough zoom and good braking.
- With the final DLL installed and hash-checked, the user confirmed Win+middle click returns to normal size and allows zooming again.
- Pending: physical confirmation of Start after Win+wheel. Full Windows restart untested. Simulated-backend checks do not certify other mouse/touchpad models or future updates.

## 0.7.0 status

- **629 automated checks passed**: 77 core, 59 mouse helpers, 103 runtime/ABI, 49 real broker callbacks with fake APIs, 110 native adapter, 25 shell, 14 launch and 192 progressive keyboard. Full x64 build with `-Wall -Wextra -Werror`; Live test built, not run.
- Functional revision installed and SHA-256-checked against its manifest; version 0.7.0 enabled. Later packaging only fixed the embedded README title: all DLL code and data sections match the installed one; only build metadata differ. Gate/Native/full-screen UI and mouse/reading hooks READY, nativeCaps=0x7f, gateCaps=0x7, offline resolvers, lastError=0. Diagnostics logged physical wheel events after install; this does not replace user confirmation.
- Passive sample of the final revision, 5.05 s, no synthetic stimuli: main Explorer 0.62 % of one core, second Explorer 0.00 %, Magnify 0.00 %. Working sets: 639.3/154.6/193.8 MiB. Private memory and handles unchanged in all three processes. Whole processes: does not isolate mod cost, measure GPU/physical latency or prove absence of leaks.
- Startup contract refactor: a validated full-screen UI at 100 % can receive the first target; the renderer is required after the initial setter. Shared fine targets for pinch, wheel and keyboard IPC; a priming failure gets no ACK and no infinite retries.
- Desktop independent of Task View; snapshot kept until the restore is published, even if the shell signal is withdrawn earlier. A new wheel trajectory does not invalidate its own revision when restoring the view.
- Progressive keyboard tested with fake clock and renderer: native first tap, initial delay, increasing logarithmic speed, limits, stopped frame, visible release, ahead-of-time targets and direct reversal. Assertion count includes per-frame checks, not independent hardware scenarios.
- Window cycling: two aggregated notches produce two switches without other input; A→B→C→A and reverse keep order even if MRU changes. Asynchronous focus confirmation, rejection/timeout without advancing, queue of up to six steps expiring in 200 ms, discard on reversal. Menus, dropdowns and tooltips filtered. Fake activation APIs; no real app navigation.
- Win mouse profile: physical L/R state, Win+S/space/zoom pass through, one mask per consumed press, retryable failure, fractional deltas, limited window switching, expired debt and reversal, DOWN/UP ownership kept when modifiers are released.
- Cold first pinch limited to 3 %, timer delivery without new HID movement, cancellation on lift, close, input/device/session change or expiry.
- Startup wheel with a fake test-process PID (Magnify not opened); expiry, cancellation, no stale replay. Unsupported backend keeps native controls; no custom transform is used as a replacement.
- Read-from-here suppression checked against symbols and disassembly of the exact Magnify. Only three private entries, no persistent binding reset or global cursor write. Unknown identity or incomplete group: originals kept.
- Real broker callbacks exercised with fake Win32 endpoints: no hooks installed, no real SendInput/PostMessage, including partial mask failure, duplicate DOWN, changing keys/capabilities and recovery after losing UP during lock.
- Visible integration built but not run. Automated tests generate no keys, clicks or oscillations on the desktop.

The user rated the pinch and overall behavior of the first 0.7 revision positively, reporting insufficient wheel gain and lost window-cycle steps; the final revision uses 35 % and focus confirmation.

Pending: physical confirmation of the latest wheel/cycle tuning, OEM and numpad hold/release, first start, UAC/elevated apps, mixed DPI, other machines and full Windows restart. 0.6.0 baseline results are not counted as 0.7 validation.

## 0.6.1 status

- 277 checks without synthetic keys, clicks or zoom on the desktop: the 235 baseline plus 42 for held keyboard.
- Native first tap, ×2 repeat acceleration, UI buttons, both Win keys, OEM and numpad, layout VK carried by WM_HOTKEY and 32-bit timestamps with bounded validity via a 64-bit clock.
- Release before a queued repeat, visible factor/position, tracker reactivation if the target hit 100 % while the view is still zoomed, cancellation by new input or session/view changes.
- Timer failure, missing capabilities, close/reentrancy, reader changing revision or cancelling, UI/renderer state and activeUpdates drain. Freezing writes no custom API transform.
- Native cadence kept: the current binary limits repeated hotkeys with the same ID to about 125 ms; the change increases the step, not global keyboard speed. Release is detected on the next UI turn, roughly one frame; zero physical latency is not claimed.
- Installed and hash-checked. A 45 s passive capture logged no presses of the observed keys; it does not show the physical result of the new feature.

Pending: physical confirmation of hold/release, tracking and alternation with wheel/pinch. Baseline hardware, restart and Windows version limitations still apply.

## 0.6.0 status

- 75 core, 53 runtime/ABI, 68 native adapter, 25 shell and 14 public launch tests: 235 checks without zoom or synthetic keys/clicks.
- Bursts of 10,000 entries, fractional deltas, signed extremes, saturation, reversal, expiry and packets published during a frame. Small first delta with single priming and fine decimal delivery in the same UI turn.
- Shell protocol tested against a fourth contact after cancel, compatibility rejection, failed initial/deferred Start and failed Continue. A terminal gesture is not reactivated.
- Explicit keyboard tested with overview already suspended and still pending: restores and wins, without snapping back to 100 %.
- Profiles tested against differing GUID/age/timestamp, non-executable sections, out-of-image targets and truncated CodeView. The machine's three profiles verified by mapping files as resources, without executing their entry points.
- Optional symbol failures keep the core; wheel without gate works. An unverified or lost backend receives no fallback public transforms, including from pause/reset.
- Public COM feedback API checked against SDK 26100 and with a fake launcher, without opening real processes.

0.5.0 physical regression: after a positive initial validation, the user reported intermittent Start/Win+S/Win+minus and left click; key recovery confirmed when disabling the mod. Review found an invalid Start→Cancel→Continue/Finish sequence on contact changes, and keyboard commands consumed in overview. Fixes are verified automatically; the regression is not yet attributed to a single cause.

45 s passive cursor log: no WAIT/APPSTARTING observed; it does not confirm the source of the reported blue indicator. The new option only asks to suppress Magnify startup feedback; other apps' cursors are kept.

Final 0.6.0 installed with SHA-256-verified DLL. Diagnostics: nativeCaps=0x7f, gateCaps=0x7, all three resolvers on verified offline profile, no error. The user confirmed Start, Win+S, Win+plus/minus and normal clicks before/after zoom; also the small first step from 100 %, fast free spin and reversal, alternating with pinch.

Pending: full Windows restart, sleep, new side activation with SetForegroundWindow and other machines/displays. The previous mod was left disabled during the fix and the new revision was enabled for that check. No visible zoom oscillations run.

## 0.5.0 status

- 65 core, 33 runtime/ABI, 56 native adapter and 18 shell filter tests: 172 total. Simulated backend, desktop unchanged.
- Wheel tested with fractional deltas, burst accumulation, intermediate decimal trajectory, finish, reversal, limits and cancellation.
- Real host tested with fake backend: rejects events older than a pinch/reset or keyboard change, keeps several new notches from the same revision and does not turn a wake event into delayed zoom.
- Native wheel callback tested with successful/failed delivery, opt-out, missing host and multitasking. No second native zoom is applied.
- Session tests separate connect, lock and sleep. Startup tests cover retry limits, recovery by new input, Win+Esc and temporary renderer rebuild.
- `MagnifierUI::HandleMouseWheelZoom(int)` and delta/120 use verified against public symbols and disassembly of this machine's Magnify.
- Windhawk service observed running with automatic start. No Windows restart, sign-out or physical sleep during this review.

Installed with both components READY, SHA-256-verified DLL and controller owned by the main Explorer. A second folder Explorer was detected and excluded so it does not compete for shared state or recovery shortcuts. Recovery of existing UI/renderers tested with fake callbacks without writing zoom.

The user confirmed smooth Ctrl+Alt+wheel, reversal and alternation with pinch/keyboard without the reported bugs, and Win+Esc staying closed for five seconds with response to a new gesture. Physical confirmation on this machine; does not certify long-term stability.

5.03 s passive sample: main Explorer 0.31 % of one core, Magnify 0.00 %. Working sets 549.9 MiB and 195.1 MiB; handles changed by −33 and 0. Whole processes, not isolated mod cost; does not measure wheel latency or prove absence of leaks.

Pending: fresh session after Windows restart, physical sleep and other machines/displays. No visible synthetic oscillations run.

## 0.4.0 status

Built and installed on the development machine. Diagnostics report READY for the shell filter and native Magnifier, no init error. Installed DLL SHA-256 matches the build artifact. The user confirmed on this machine slow sustained pinch without the observed bugs, alternation with Win + plus/minus, direct side switching, up/down gestures and level/position restore after multitasking.

- 52 core, 21 runtime/ABI, 44 native adapter and 18 shell filter tests: 135 total.
- Shell filter tested with its real functions and fake callbacks: on-time start, no replay, single cancellation, unknown contacts and four fingers, single side switch and independent visibility reasons.
- Simulated backend covers Task View at 100 %, overlapping suspend reasons, provisional gestures inside an already suspended view, snapshot preservation and level/position restore.
- Distinction between live native process and temporarily unavailable renderer checked. A renderer target updated by keyboard is not overwritten by a stale options cache.
- ClipCursor protection tested during pinch update and hold; keyboard and later release keep native behavior.
- Signals verified with public symbols and the current binary: Task View is bit 0x2 of MultitaskingViewVisibilityService::ViewShown/ViewDismissed. Show desktop uses Explorer's g_fDesktopRaised. No reliance on window titles or guessing the shell foreground.
- MoveTo receives full this, 16-aligned RECT and bool. The animation target is updated so a pending transition does not return to a stale position.

Pending: other touchpad models, other Windows versions and multi-monitor setups. The physical check comes from user feedback; it does not certify long-term stability. Visible automated zoom oscillation tests not repeated.

## 0.3.2 history

The interface path with integer percentages showed stutter and pointer drift; it was disabled and Windows preferences restored. The next revision keeps the decimal factor in intermediate frames and uses the interface only to enter/exit zoom. The user then confirmed the decimal path was smooth and tracking and keyboard alternation worked. After the protection added in 0.3.2, the user confirmed the pointer stayed put and windows stopped jumping during a held pinch. Passing tests alone does not establish perceived smoothness.

- x64 build with Clang 20.1.3 from Windhawk 1.7.3 and `-Wall -Wextra -Werror`.
- 48 recognizer tests: speed-based acceleration, HID timing, reversal at limits, keyboard zoom changes, native classification and discard of travel received during startup.
- 21 runtime/ABI checks: external zoom adoption, recovery at 100 %, anchors after external changes and pointer movement during a pinch in API mode.
- 27 native adapter checks with simulated backend: single priming, distinct unquantized decimal factors, one write per request, discard of bases older than priming/keyboard, separation of internal changes from real commands, correct thread, recovery, reentrant close and cursor protection, synchronous and deferred, during hold. Keyboard and swipes are verified to be outside that protection.
- 5 integration tests run against an earlier iteration of the real installed Magnifier: target from the pinch controller, fast changes, IPC increment from the pinch level, return to pinch and recovery at 100 %. The actually rendered factor is checked with `MagGetFullscreenTransform`. The IPC increment is not a physical keypress.
- Mod installed in Explorer and Magnify; both helpers report `READY`, window hidden, no error. The previous `magnifier-headless` mod is disabled and still installed.
- Option names identified in the Magnify binary: FollowMouse (16), FollowFocus (17), FollowCaret (18), FollowNarrator (19) and FullScreenTrackingMode (29). Disassembly confirmed mode 1 centers the mouse. The experiment calling the options updater directly was removed after a regression. The final mod keeps native tracking preferences.
- Independent review found, and allowed fixing, the double write path, internal changes mistaken for keyboard, restarts on repeated percentages and an unload race. The message window is destroyed on its thread; a reentrant close keeps the DLL code until the process exits.
- Magnifier hooks neither block `MagSetFullscreenTransform` nor replace shortcut behavior. Entering/exiting zoom uses `MagnifierUI::HandleSetZoomLevel(long)`; intermediate decimal factors use `FullscreenMagnifier::ChangeMagnificationFactor(float,CPoint*)`. The captured render thread must match the callback thread before calling it. UI command hooks observe native changes to rebase the recognizer.
- The user confirmed "works well" alternating pinch, numpad Win+minus and pinch in the native integration before the latest close/start tweaks.
- After a report of reopening with Win+Esc, automatic restart was removed. After a report of a jump when starting from closed, travel accumulated during the wait and requests from a previous instance were discarded. The user then confirmed Win+Esc stays closed with touchpad and keys untouched for five seconds. Physical latency of that start is unconfirmed; opening Magnify is not claimed to be instant.

## 0.3.2 physical check

The second reviewer found that `Magnifier::MoveMouse(CPoint)` generates synthetic mouse input and that a deferred restore exists. This function is skipped only during a pinch update, or while the host is alive, identifies a pinch and three contacts remain down. A native keyboard call keeps its behavior, even with fingers down. The protection injects no compensating input and does not modify Windows tracking preferences.

Installed source and DLL match the local build by SHA-256. Both helpers are `READY`. User confirmation covers this machine, not all hardware variants.

## Observed resource usage

5.05 s passive sample with the decimal path loaded: Explorer 0.31 % of one core, Magnify 0.62 %. Working sets 444.6 MiB and 194.8 MiB; handles did not grow in that sample. Whole processes, not isolated mod cost; five seconds do not prove absence of leaks or long-term stability.

An earlier visible test sent 300 targets with zero timeouts, but belonged to a retired iteration. Its polling was limited by Sleep granularity, so it is not presented as physical latency or final-version performance. No automated oscillations were repeated after the user's complaint.

0.3.2 passive sample, 5.05 s: Explorer 1.55 % of one core, Magnify 0 % at sample resolution; no private memory growth in either. Working sets: 487.0 and 194.8 MiB. Desktop activity explains why these samples are not isolated comparisons of mod cost.

## Pending in 0.3.2

- Long, repeated cold-start, finger-hold and tracking tests on other machines.
- Generalize physical checks to other devices and conditions; current confirmations are for this machine.
- Settings changes from the Windhawk UI, including reversible hiding.
- The four native swipes, two/four-finger gestures, lock and sleep in the final version.
- Mixed-DPI monitors and elevated apps.

Integration tests briefly change zoom and are optional. They do not run in CI or on build. Synthetic tests alone do not prove physical touchpad quality.

## History

## 0.2.0 status

- 37 recognizer and filter-state tests, including jump-free start, fixed zoom point and suppression of a multitasking gesture classified as a pinch.
- 12 runtime and mod ABI export checks.
- Windows reports `TouchpadGesturesController.IsSupported` as true on this machine.
- Microsoft public symbols and disassembly of the installed version confirm the signatures used by the four hooks. The `StartSwipe` context is passed as an 8-byte value on x64.
- Native filter installed and loaded in Explorer; state memory returns `Native gate: READY` and the correct shell PID.
- A native hook call with three contacts was received and forwarded through the original Windows path.
- During a 0.2 capture, the reader received 585 reports, assembled 196 frames and recognized a pinch without decode errors.
- Permanent execution of the built-in Explorer thread verified: `Native gate: READY`, `hostEnabled=1` and heartbeat updated. No external test host needed.
- The 0.2 build and its checks also pass on GitHub Actions, run `42421864166`.
- Feel and conflict suppression in physical gestures of the final version await user confirmation.

An extra zoom API test stopped on detecting another active magnification. The installer closes this session's previous Magnifier and restores 100 % before enabling the mod.

## 0.1 history

The physical test recognized 6 pinches and 2 swipes in 1,505 frames. The user reported conflicts with multitasking, lag and poor tracking feel. This version misses the goal; the synthetic tests it passed did not cover real coexistence with Windows.

## Earlier 0.1 prototype checks

- x64 build with Clang 20.1.3 bundled with Windhawk 1.7.3.
- Build with `-Wall -Wextra -Werror`.
- 31 tests for the recognizer, zoom limits, swipe rejection, contact changes, invalid data, noise, timing and HID report assembly.
- Standalone host and mod DLL build.
- 12 runtime checks: HID units and coordinates, PE load without running code and ABI exports used by Windhawk.
- Extra build with the official mods repository compatibility script, using the distributable file's metadata and options.

## Development machine and initial checks

- Windows 11 25H2, build 26200.9711.
- Raw Input enumeration identifies a compatible Precision Touchpad HID descriptor.
- A 60 s capture detected the device but received zero reports: no proof of physical gesture recognition.
- The zoom API accepts 110 %, returns the applied magnification and can restore 100 %.
- The build script does not modify the gesture registry. Values observed before testing: three-finger swipes enabled and four-finger swipes configured.

## Pending manual validation

- Tracking quality, perceived latency and zoom tied to finger movement in 0.2.
- Settings changes from the Windhawk UI.
- A pinch must not also trigger a native Windows swipe.
- Three-finger app switching left/right, show desktop down and multitasking up, before and after zooming.
- Two-finger app zoom and four-finger gestures keep their behavior.
- Recovery shortcuts, pause/resume and disabling the mod while the desktop is zoomed.
- Sleep, session lock and device removal while zoomed.
- Elevated apps, multiple displays and different DPI scales.

A successful build or synthetic test must not be read as proof of these conditions.

The Windhawk UI was opened during the check, but its controls did not respond to automation. Version 0.2 was later installed via the elevated local script; recording this does not imply usage quality is validated.
