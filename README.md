# Better Visual

Continuous desktop zoom for Windows 11 x64: a KWin-inspired Windhawk accessibility mod driven by three-finger pinch, mouse wheel or keyboard, rendered by Windows Magnifier.

[**Download 1.2.0**](https://github.com/calinrus-dev/better-magnifier/releases/tag/v1.2.0) · [Settings and diagnostics](docs/REFERENCE.md) · [Validation](docs/VALIDATION.md)

[![Build and tests](https://github.com/calinrus-dev/better-magnifier/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/calinrus-dev/better-magnifier/actions/workflows/ci.yml)

- Continuous zoom from touchpad pinch, mouse wheel and Win + plus/minus; pointer tracking by Magnifier.
- Mouse zoom mode toggled by a left + right click chord (own setting); red, blue or yellow 5 px border, hideable, excluded from screen capture.
- Global zoom level, kept across window switches. Two- and four-finger gestures untouched.
- Optional dark mode for supported classic dialogs and property sheets; follows the Windows app mode and respects high contrast. Windows still draws menus and the Control Panel home page.
- Components selectable in Windhawk **Settings**: zoom core (Magnifier + keyboard), touchpad, mouse, dark mode. Dark mode works without the core.

> **Native zoom** · Bundled profiles for Windows 11 25H2, builds 26200.9711 and 26200.9974, with Windhawk 1.7.3 and full-screen Magnifier. Pinch requires a Precision Touchpad with HID contacts. [Compatibility after Windows updates](docs/REFERENCE.md#compatibility-after-windows-updates)

## Install

**From Windhawk.** Download [better-visual.wh.cpp](https://github.com/calinrus-dev/better-magnifier/releases/download/v1.2.0/better-visual.wh.cpp). Choose **Create a New Mod**, replace the template with the whole file and compile. To upgrade from Better Magnifier, edit the existing local mod; the ID `local@kde-pinch-zoom` is unchanged.

**Prebuilt x64 package.** Extract the whole [Windows ZIP](https://github.com/calinrus-dev/better-magnifier/releases/download/v1.2.0/better-visual-1.2.0-windows-x64.zip) and run from its folder in an elevated PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/install-local.ps1
```

The release includes [SHA256SUMS.txt](https://github.com/calinrus-dev/better-magnifier/releases/download/v1.2.0/SHA256SUMS.txt). The installer keeps existing settings, accepts component and border options, and rolls back if Windhawk is still unloading the previous DLL. See [install, update and options](docs/REFERENCE.md#local-install-and-update).

## Controls

- **Three-finger pinch.** Spread to zoom in, pinch to zoom out. Reaching 100 % turns zoom mode off.
- **Left + right click together.** Toggles mouse zoom mode at the current level.
- **Main wheel.** Zooms while the mode is on; at 100 % the mode stays armed. **Win + wheel** also zooms.
- **Wheel click.** Resets to 100 % and keeps the mode armed. **Side wheel.** Scrolls vertically while the mode is on.
- **Win + plus / minus**, including numpad. A tap applies the native step; holding accelerates on supported profiles.
- **Ctrl + Alt + Shift + F9** pauses/resumes. **Ctrl + Alt + Shift + F10** resets to 100 %. **Win + Esc** closes Magnifier.

The 5 px border marks active mouse zoom mode and passes clicks through. A horizontal three-finger swipe can switch windows directly. Pointer, focus and text cursor tracking are set in **Settings → Accessibility → Magnifier**. In OBS, **Window Capture** shares an app at normal scale; for monitors see [results by capture method](docs/REFERENCE.md#view-and-capture).

## Development

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check.ps1
```

The build runs the automated tests against simulated input. Physical tests and observed compatibility are recorded in [validation](docs/VALIDATION.md).

[Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [License GPL-3.0-or-later](LICENSE) · [Attributions](THIRD_PARTY.md)
