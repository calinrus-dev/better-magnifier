# Better Visual

Continuous desktop zoom for Windows 11 x64 on top of the native Magnifier. Windhawk mod inspired by KWin: three-finger pinch, mouse wheel or keyboard, with optional dark mode for classic Windows dialogs.

[**Download 1.2.0**](https://github.com/calinrus-dev/better-visual/releases/tag/v1.2.0) · [Settings & diagnostics](docs/REFERENCE.md) · [Validation](docs/VALIDATION.md)

[![Build and tests](https://github.com/calinrus-dev/better-visual/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/calinrus-dev/better-visual/actions/workflows/ci.yml)

> **Scope:** Bundled native-zoom profiles cover Windows 11 25H2 (builds `26200.9711`, `26200.9974`) with Windhawk 1.7.3 and full-screen Magnifier. Pinch requires a Precision Touchpad with HID contacts. [Compatibility after Windows updates](docs/REFERENCE.md#compatibility-after-windows-updates).

## Features

- **Input:** three-finger pinch, mouse wheel, `Win + +/-` (including numpad); pointer tracking stays in Windows Magnifier.
- **Mouse zoom mode:** toggled by a left + right click chord (configurable); 5 px click-through border (red, blue, yellow or hidden), excluded from screen capture.
- **Global scale:** preserved across window switches; two- and four-finger gestures untouched.
- **Modular:** enable zoom core, touchpad, mouse and dark mode independently in Windhawk **Settings** (dark mode runs standalone for supported classic dialogs and property sheets, respecting high contrast).

## Install

**From Windhawk.** Download [better-visual.wh.cpp](https://github.com/calinrus-dev/better-visual/releases/download/v1.2.0/better-visual.wh.cpp), choose **Create a New Mod**, replace the template and compile. Upgrading an older install edits the existing mod in place; the Windhawk mod ID (`local@kde-pinch-zoom`) is kept for upgrade compatibility.

**Prebuilt x64 package.** Extract [better-visual-1.2.0-windows-x64.zip](https://github.com/calinrus-dev/better-visual/releases/download/v1.2.0/better-visual-1.2.0-windows-x64.zip) ([SHA256SUMS.txt](https://github.com/calinrus-dev/better-visual/releases/download/v1.2.0/SHA256SUMS.txt)) and run from an elevated PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/install-local.ps1
```

Preserves existing settings, accepts component/border flags, and rolls back if Windhawk is still unloading the previous DLL. See [local install and update](docs/REFERENCE.md#local-install-and-update).

## Controls

| Input | Action |
|---|---|
| Three-finger pinch | Zoom in/out continuously; returning to 100 % exits zoom mode |
| Left + right click | Toggle mouse zoom mode at current scale |
| Main wheel / `Win + wheel` | Zoom while mode is on; at 100 % mode stays armed |
| Wheel click | Reset to 100 % and keep mode armed |
| Side wheel | Vertical scroll while mode is on |
| `Win + +` / `Win + -` | Native step on tap; accelerated hold on supported profiles |
| `Ctrl + Alt + Shift + F9` / `F10` | Pause/resume mod · Reset to 100 % |
| `Win + Esc` | Close Magnifier |

A horizontal three-finger swipe can switch windows directly. Tracking options live in **Settings → Accessibility → Magnifier**. In OBS, **Window Capture** shares an app at normal scale; for monitors see [results by capture method](docs/REFERENCE.md#view-and-capture).

## Development

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check.ps1
```

Runs automated tests against simulated input and compiles the mod. Physical tests and observed compatibility: [docs/VALIDATION.md](docs/VALIDATION.md).

[Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [GPL-3.0-or-later](LICENSE) · [Third-party notices](THIRD_PARTY.md)
