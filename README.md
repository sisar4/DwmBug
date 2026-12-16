# DwmBug

A minimal Win32 repro for a DWM rendering defect. When a window uses the "sheet of glass" frame extension (`DwmExtendFrameIntoClientArea` with margins `-1`), DWM paints the caption band of the **maximized** window too tall. The band covers the top of the client area.

The window uses the standard frame, and it does not handle `WM_NCCALCSIZE` or do any custom non-client work. It uses the same setup as the WPF Fluent theme: Mica under the whole window.

## What the repro does

`DwmBug/Source.cpp` creates a plain `WS_OVERLAPPEDWINDOW` and then:

1. calls `DwmExtendFrameIntoClientArea` with `MARGINS { -1, -1, -1, -1 }` (sheet of glass);
2. sets `DWMWA_SYSTEMBACKDROP_TYPE = DWMSBT_MAINWINDOW` (Mica);
3. sets `DWMWA_CAPTION_COLOR` to orange, so the band DWM paints is easy to see;
4. paints the client area transparent and draws an **opaque 1-pixel green line at client y = 0**, the first row of the client area.

## Steps to reproduce

1. Build and run the project.
2. In the normal (restored) state, the green line is visible right below the orange caption band. This is correct.
3. Maximize the window.

**Expected:** the orange caption band ends where the client area starts, and the green line stays visible right below it, as in the normal state.

**Actual:** the orange band extends past the top of the client area and covers the green line. The band ends several pixels lower: 8 px at 100% scaling, 11 px at 150%.

## Measurements

Measured on Windows 11 build 26300, per-monitor-v2 DPI awareness, monitors at 100% and 150% scaling. "Frame" below means `SM_CXFRAME + SM_CXPADDEDBORDER` at the window's DPI (`GetSystemMetricsForDpi`).

| | 100% | 150% |
|---|---|---|
| Frame: how far the maximized window extends past the monitor edge on each side | 8 px (4 + 4) | 11 px (5 + 6) |
| Top of the standard client area (from `DefWindowProc`), from the visible top edge of the screen | 23 px | 34 px |
| Bottom of the caption band DWM paints, from the visible top edge of the screen | 31 px | 45 px |
| **Overlap on the client area** | **8 px** | **11 px** |

The painted band is as tall as the full caption height, `SM_CYCAPTION + SM_CYSIZEFRAME + SM_CXPADDEDBORDER`, but DWM measures it from the **visible edge of the monitor** instead of from the window edge, which is off-screen. The band therefore runs past the client top by exactly one frame thickness.

The caption elements (title, icon, caption buttons) still use the normal layout relative to the window. `DWMWA_CAPTION_BUTTON_BOUNDS` reports `0..30` relative to the window, so the buttons end 22 px below the visible edge while the band ends at 31 px. The buttons look about 4 px above the center of the band.

Other cases:

- **Normal (restored) state:** everything is consistent. The band is 31 / 45 px and the client area starts right below it.
- **Explicit margins:** if only a top strip is extended (`cyTopHeight` = caption height) instead of the sheet of glass, DWM keeps the band in its standard place and nothing overlaps.

So for a `WS_MAXIMIZE` window with `-1` margins, the caption background seems to be anchored to the monitor edge with full height, while the caption elements stay anchored to the (off-screen) window edge. Both should be anchored to the same point.

## Impact

The strip that is covered is client area:

- Content in the first frame-thickness pixels of the client area (labels, toolbars) is painted over with the caption color.
- The strip shows wherever the content is transparent, which is the normal case with Mica and the other system backdrops.
- With an opaque background the strip is hidden, but the area is still client area for input. Clicks there go to the content, not to the caption.

This affects WPF. The public Fluent theme (`WindowBackdropManager`: margins `-1`, transparent composition target, no `WM_NCCALCSIZE` handling) shows the same strip on the first 8 px of the client area of a maximized window.

## Workarounds for applications

None of these is satisfying, because each one corrects a DWM rendering problem by changing the window's geometry. If DWM is fixed, or behaves differently on another build, the correction itself becomes an 8 px gap between the band and the content, and an application cannot detect that at runtime.

- Keep the first frame-thickness pixels of the client area free while the window is maximized.
- In `WM_NCCALCSIZE` (`wParam == TRUE`), call `DefWindowProc` and then add `SM_CXFRAME + SM_CXPADDEDBORDER` (at the window's DPI) to `rgrc[0].top`. Do this only when the window is maximized and the margins are `-1`. Force `SWP_FRAMECHANGED` if the extension changes while the window is maximized.
- Do not use the sheet of glass. Extend only a top strip (`cyTopHeight`) instead.

## Context

This was found while working on [dotnet/wpf#11974](https://github.com/dotnet/wpf/pull/11974), "Add WindowChrome DWM caption/backdrop support" (API proposal: [dotnet/wpf#11973](https://github.com/dotnet/wpf/issues/11973)).

An earlier version of that PR had the `WM_NCCALCSIZE` workaround described above in `WindowChromeWorker`. It was removed for these reasons:

- It hides a DWM rendering problem by changing the geometry.
- It was verified on one Windows build only.
- The new system-frame mode is meant to leave the standard frame alone, and the workaround was the only place where it did not.

This repro shows that the problem is in DWM and not in WPF: a bare Win32 window reproduces it.


## Affected versions

- Observed on Windows 11 build 26300.
- System backdrops (`DWMWA_SYSTEMBACKDROP_TYPE`) exist since Windows 11 22H2, so the affected range is probably at least 22H2 to 26300. Other builds have not been verified yet.

## Building

- Visual Studio with the v145 C++ toolset. Open `DwmBug.slnx`.
- C++20, console subsystem. Configurations: Debug/Release, x64/x86.
- Links `dwmapi.lib` and `uxtheme.lib` (via `#pragma comment`).
