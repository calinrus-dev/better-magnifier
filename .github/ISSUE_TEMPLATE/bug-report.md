---
name: Bug report
about: Report a problem with Better Magnifier on your Windows setup
---

### What happened?

Describe the expected behavior and what you saw. If possible, include the shortest steps that reproduce it in a blank document or test window.

### Setup

- Better Magnifier version and Windhawk version
- Windows version and OS build (run `winver`)
- App and Magnifier view (full screen, lens or docked)
- Input used (touchpad, mouse wheel or keyboard), zoom percentage and number of monitors

### Optional details

For writing or focus problems, describe what moved or flickered, whether the mouse was stationary and whether a pinch had just ended. Which Windows Magnifier tracking options were selected?

For gesture or wheel problems, give the device model and the motion that triggered the issue.

With Magnifier open, choose **Compatibility** in the quick menu and copy its three status lines. If you have the x64 package, you can instead share the readiness flags and the `compatibility` section from `.\build\pinch-zoom-host.exe --status-json`. Include only details you are comfortable posting publicly. Document text, account details and full system logs are unnecessary.
