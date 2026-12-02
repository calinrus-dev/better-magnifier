# Better Magnifier for Windows

[Español](GUIA-ES.md)

Use the keyboard, mouse wheel or a three-finger pinch on a Precision Touchpad to zoom the desktop with Windows Magnifier.

## Install or update

Install Windhawk on x64 Windows. Download and extract the [Windows package for version 4.0](https://github.com/calinrus-dev/better-magnifier/releases/tag/v4.0.0). Open PowerShell as administrator in the extracted folder and run the command below. Updating preserves your Windhawk settings.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/install-local.ps1
```

## Controls

![Spanish quick menu showing zoom, mouse, touchpad, reading, border and compatibility controls.](minimenu-es.png)

| Action | Control |
| --- | --- |
| Open the quick menu | Press **Win + Alt + M**. If that shortcut is taken, use **Win + Ctrl + Alt + M**. |
| Zoom in or out | Press **Win + plus** or **Win + minus**, including on the numeric keypad. For wheel zoom, hold **Win** as you scroll. |
| Zoom with the touchpad | Spread or pinch three fingers in full-screen view. |
| Adjust the border, reading or input controls | Open the quick menu. Under **Compatibility**, you can check the zoom engine, gesture filter and pointer protection. |
| Switch views | Press **Ctrl + Alt + F** for full screen, **Ctrl + Alt + L** for lens or **Ctrl + Alt + D** for docked. |
| Follow the text cursor as you type | Press **Win + Ctrl + M** to open Magnifier settings. In full-screen view, select **Text cursor** and choose **Within the edges of the screen**. |
| Close Magnifier | Press **Win + Esc**. |

## If the view moves while you type

In version 4.0, Better Magnifier protects a stationary mouse pointer while you type when mouse controls and native pointer protection are active. Windows controls how Magnifier follows the text cursor. To compare behavior in the same text field at the same zoom level, open **Compatibility → Use Windows controls only**. Select that option again to restore the mod’s gestures.

To measure a jump, keep Magnifier zoomed in. From the extracted x64 package, run `build\native-performance.exe --observe-writing`, return to the text field and type for 20 seconds. The output shows movement counts. Include those counts, your zoom level, Windows version and application name when reporting the issue. [Diagnostics](REFERENCE.md#diagnostics) · [Report an issue](https://github.com/calinrus-dev/better-magnifier/issues/new?template=bug-report.md)
