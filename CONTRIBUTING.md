# Contributing to Better Magnifier

[Home](README.md) · [Reference](docs/REFERENCE.md) · [Validation](docs/VALIDATION.md)

Propose fixes and improvements through an issue or pull request. License: [GPL-3.0-or-later](LICENSE).

## Reporting a bug

- Include the exact Windows build, Windhawk version, device and reproduction steps.
- State whether it happens when Magnifier starts, while it is open, with the keyboard or when switching modes. Attach `--status` output if it helps identify mode, level and active capabilities. Do not attach personal data or full system dumps.
- For wheel bugs, include the mouse model, notched or free-spin mode, shortcut profile and zoom step. Try one notch, a small movement, a fast spin with braking and a reversal. Note which wheel and direction trigger the bug.

## Build and check

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check.ps1
```

For portable Windhawk, add `-WindhawkPath 'D:\Tools\Windhawk'`. The script builds the DLL, diagnostic host and test binaries into `build/`. Automated checks feed simulated input to the recognizer, mouse/keyboard broker, runtime and native adapter. The build can run while the desktop is in use.

The visible integration test is optional and requires the installed mod. It checks native rendering, fast reversals, IPC increments and handoff to pinch. It briefly changes zoom and restores the initial level. Run it when the touchpad, mouse and keyboard can stay untouched.

```powershell
.\build\native-integration.exe --live
```

Document automated tests and physical hardware checks. To extend compatibility, record the Windows and Windhawk versions, architecture and monitor setup used to verify the change.

## Code changes

- Keep a single self-contained file for Windhawk distribution, `mods/kde-pinch-zoom.wh.cpp`. Preserve Windows gesture settings and apply native actions where appropriate.
- When changing the wheel, keep one notch equivalent to its fractional deltas, cancellation on reversal and pending-travel limits. Check handoff with keyboard and pinch.
- Magnify helper processes let the owning instance control state. Delayed callbacks respect the current zoom target.
- To extend private hook support, verify its ABI and bound the supported versions.
