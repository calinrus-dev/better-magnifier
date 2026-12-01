# Development

- Independent of any other desktop project.
- The distributable mod is a single file: `mods/kde-pinch-zoom.wh.cpp`.
- Leave Windows gestures intact: never write touchpad settings.
- Run `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check.ps1` before publishing.
- Synthetic tests do not prove compatibility with a physical touchpad. Document hardware checks separately.
- Build scripts must not enable the mod or start another Windhawk instance.
- The user authorized integrating `magnifier-headless`: the installer may disable that old mod, keeping it installed, to avoid two concurrent hide hooks. Do not modify other mods.

- The user authorized direct horizontal window switching: that swipe may be intercepted without writing Windows gesture settings. Up/down and four-finger swipes keep their native actions. Zoom stays global, with no per-window profiles.
