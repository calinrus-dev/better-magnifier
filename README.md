# Better Magnifier

Continuous desktop zoom for Windows 10 and 11 x64 on top of the native Magnifier. Windhawk mod inspired by KWin: three-finger pinch, mouse wheel or keyboard.

[**Download 3.0.0**](https://github.com/calinrus-dev/better-magnifier/releases/tag/v3.0.0) · [Settings & diagnostics](docs/REFERENCE.md) · [Validation](docs/VALIDATION.md)

[![Build and tests](https://github.com/calinrus-dev/better-magnifier/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/calinrus-dev/better-magnifier/actions/workflows/ci.yml)

> **Scope:** Supports Windows 10 (2004+, build `19041+`) and Windows 11 x64 with Windhawk 1.7.3 and full-screen Magnifier. Resolves exact symbols through Windhawk's cache and Microsoft PDBs, with bundled fast-path profiles for verified images. Pinch requires a Precision Touchpad with HID contacts. [Compatibility across Windows updates](docs/REFERENCE.md#compatibility-across-windows-updates).

## Features

- **Input:** three-finger pinch, mouse wheel, `Win + +/-` (including numpad); pointer tracking stays in Windows Magnifier.
- **Mouse zoom mode:** toggled by a left + right click chord (configurable); 5 px click-through border (red, blue, yellow or hidden), excluded from screen capture.
- **Global scale:** preserved across window switches; two- and four-finger gestures untouched.
- **Modular:** enable zoom core, touchpad and mouse controls independently in Windhawk **Settings**.

## Install

**From Windhawk.** Download [better-magnifier.wh.cpp](https://github.com/calinrus-dev/better-magnifier/releases/download/v3.0.0/better-magnifier.wh.cpp), choose **Create a New Mod**, replace the template and compile. Upgrading an older install edits the existing mod in place; the Windhawk mod ID (`local@kde-pinch-zoom`) is kept for upgrade compatibility.

**Prebuilt x64 package.** Extract [better-magnifier-3.0.0-windows-x64.zip](https://github.com/calinrus-dev/better-magnifier/releases/download/v3.0.0/better-magnifier-3.0.0-windows-x64.zip) ([SHA256SUMS.txt](https://github.com/calinrus-dev/better-magnifier/releases/download/v3.0.0/SHA256SUMS.txt)) and run from an elevated PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/install-local.ps1
```

Preserves existing settings, accepts component/border flags, and rolls back if Windhawk is still unloading the previous DLL. See [local install and update](docs/REFERENCE.md#local-install-and-update).

To check the installed version and files, run the following command from the extracted x64 package. Add `-RequireRunning` with Magnifier open to check the running components as well.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/verify-install.ps1
```

## Controls

Open the Windows quick menu with **Win + Alt + M**. If that shortcut is taken, Better Magnifier tries **Win + Ctrl + Alt + M**. The x64 diagnostic host can also open it with `build\pinch-zoom-host.exe --menu`. The menu offers zoom commands, input preferences, point reading, the zoom border and Windows Magnifier settings.

| Input | Action |
|---|---|
| Three-finger pinch | Zoom in/out continuously; returning to 100 % exits zoom mode |
| Left + right click | Toggle mouse zoom mode at current scale |
| Main wheel / `Win + wheel` | Zoom while mode is on; at 100 % mode stays armed |
| Wheel click | Reset to 100 % and turn mode off |
| Side wheel | Vertical scroll while mode is on |
| `Win + +` / `Win + -` | Native step on tap; accelerated hold on classic Magnifier builds |
| `Ctrl + Alt + Shift + F9` / `F10` | Pause/resume mod · Reset to 100 % |
| `Win + Esc` | Close Magnifier |

A horizontal three-finger swipe can switch windows directly. Tracking options live in **Settings → Accessibility → Magnifier**. In OBS, **Window Capture** shares an app at normal scale; for monitors see [results by capture method](docs/REFERENCE.md#view-and-capture).

## Development

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check.ps1
```

Runs automated tests against simulated input and compiles the mod. Physical tests and observed compatibility: [docs/VALIDATION.md](docs/VALIDATION.md).

[Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [GPL-3.0-or-later](LICENSE) · [Third-party notices](THIRD_PARTY.md)
