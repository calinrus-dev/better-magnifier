# Better Magnifier

Control Windows’ full-screen Magnifier with a three-finger pinch, the mouse wheel or the keyboard. Better Magnifier is a Windhawk mod for x64 Windows. Windows renders the desktop and tracks the pointer and text cursor.

I built Better Magnifier because I have retinitis pigmentosa and rely on Windows Magnifier every day to read code—Windows’ default 100% jumps get in the way, so this adds continuous zoom and a fast quick menu ([background story](https://calinrus.com/en/item/un-paso-por-detras)).

[**Download 4.0.0**](https://github.com/calinrus-dev/better-magnifier/releases/tag/v4.0.0) · [Quick guide](docs/QUICK-GUIDE.md) / [Guía en español](docs/GUIA-ES.md) · [Settings & diagnostics](docs/REFERENCE.md) · [Tested configurations](docs/VALIDATION.md)

[![Build and tests](https://github.com/calinrus-dev/better-magnifier/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/calinrus-dev/better-magnifier/actions/workflows/ci.yml) [![Latest release](https://img.shields.io/github/v/release/calinrus-dev/better-magnifier)](https://github.com/calinrus-dev/better-magnifier/releases/latest) [![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

![Better Magnifier quick menu on Windows 11 showing zoom controls, mouse and touchpad toggles, click-to-read and compatibility checks](docs/minimenu-es.png)

## Install and start

Install Windhawk on x64 Windows. The project builds with Windhawk 1.7.3. Three-finger zoom also needs a Precision Touchpad that reports individual contacts. Feature availability depends on the Explorer and Magnifier versions on your machine. [Compatibility details](docs/REFERENCE.md#compatibility-across-windows-updates)

1. Download and extract the [Windows x64 package](https://github.com/calinrus-dev/better-magnifier/releases/download/v4.0.0/better-magnifier-4.0.0-windows-x64.zip). [Release checksums](https://github.com/calinrus-dev/better-magnifier/releases/download/v4.0.0/SHA256SUMS.txt)
2. Open PowerShell as administrator in the extracted folder and install the mod.

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File scripts/install-local.ps1
   ```

3. Press **Win + plus** to open Magnifier, then **Ctrl + Alt + F** to select full-screen view. Spread three fingers to zoom in and bring them together to zoom out. Pinching back to 100% exits mouse zoom mode.
4. Open **Win + Alt + M** and choose **Compatibility** to see which components are available. If Windows has assigned that shortcut to another app, try **Win + Ctrl + Alt + M**. From the package folder, `.\build\pinch-zoom-host.exe --menu` also opens the menu.

The installer preserves existing settings. To verify the installed version, source and DLL, run the command below in the extracted folder. With Magnifier open, add `-RequireRunning` to check the loaded Explorer DLL and the active components. [Installation options](docs/REFERENCE.md#local-install-and-update)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/verify-install.ps1
```

**Install from source in Windhawk.** On a first install, choose **Create a New Mod**, replace the template with the release source, compile and enable the mod. On an upgrade, edit your existing local mod to keep its ID and settings. [Download the Windhawk source](https://github.com/calinrus-dev/better-magnifier/releases/download/v4.0.0/better-magnifier.wh.cpp)

## Controls

The quick menu offers zoom commands, mouse and touchpad preferences, click-to-read, border colors and Windows Magnifier settings. Your choices apply to your Windows account.

| Input | Action |
|---|---|
| Three-finger pinch | Change the zoom as you spread or close three fingers |
| Left + right click | Toggle mouse zoom mode at current scale |
| Main wheel / `Win + wheel` | The wheel zooms in mouse zoom mode. The Win modifier also works outside that mode with the default profile. |
| Wheel click | Reset to 100 % and turn mode off |
| Side wheel | Vertical scroll while mode is on |
| `Win + plus` / `Win + minus` | Zoom by a native step. Holding accelerates on compatible classic Magnifier builds. |
| `Ctrl + Alt + Shift + F9` / `F10` | Pause/resume mod · Reset to 100 % |
| `Win + Esc` | Close Magnifier |

A horizontal three-finger swipe can switch windows directly. Two-finger app gestures and four-finger Windows gestures keep their usual actions. For text editing, open Windows Magnifier settings with **Win + Ctrl + M**. [Writing and focus tracking](docs/REFERENCE.md#writing-and-focus-tracking) · [Capture results](docs/REFERENCE.md#view-and-capture)

## Development

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check.ps1
```

Runs automated tests against simulated input and compiles the mod. Physical tests and observed compatibility: [docs/VALIDATION.md](docs/VALIDATION.md).

[Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [GPL-3.0-or-later](LICENSE) · [Third-party notices](THIRD_PARTY.md)
