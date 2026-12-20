# Changelog

## Unreleased

### Fixed
- **Videos never appeared in the Screen Saver Settings preview.** `/p` scanned
  photos only and never created a media control. The preview now hosts the same
  `PhotoPanel` + `wxMediaCtrl` slideshow as `/s` (videos, transitions, video
  length cap, random start), still best-effort. Startup trace also records the
  scanned photo/video counts and the preview's media backend.
- **Videos were skipped instantly instead of playing.** `wxMediaCtrl`'s
  default backend selection could pick the legacy DirectShow/ActiveMovie
  control, which on current Windows often fails to deliver
  `wxEVT_MEDIA_LOADED` or emits spurious stop/finish events. Video mode now
  explicitly creates `wxMediaCtrl` with the WMP10 ActiveX backend
  (`wxMEDIABACKEND_WMP10`) and falls back to DirectShow only if WMP10 cannot be
  created; the chosen backend is logged in `trace.txt`. The controller also
  ignores late/duplicate load and finish events outside the matching playback
  state, checks the `Play()` result (skipping a video that refuses to play),
  and stops the media control when leaving a video (the length cap previously
  left videos playing audio in the background).
- **Screensaver vanished ~2 ms after the first photo (looked like a crash).**
  Showing/raising a fullscreen window under the cursor generates a synthetic
  `wxEVT_MOTION`; the input handler exited on *any* motion event. Motion is now
  ignored for a 1.5 s startup grace period, and afterwards must move more than
  5 px from the baseline before exiting. Clicks/key presses still exit
  immediately. The trace records exit reason, age and mouse delta.
- **Preview rewritten without frame reparenting.** `/p` now wraps the
  Settings-provided HWND with `wxNativeContainerWindow`, creates a real child
  HWND inside it, and wraps that with `wxNativeWindow` hosting the
  `PhotoPanel`, instead of `SetParent`-ing a top-level `wxFrame` with rewritten
  `GWL_STYLE`. (Still best-effort, photos only.)
- **Crash on the first transition (first photo loads, then app dies).** The
  previous crossfade built a per-frame alpha-channel `wxBitmap` and drew it
  with `wxGraphicsContext::DrawBitmap`; that path is unstable in the Windows
  GDI+ backend. Crossfades now blend two downscaled opaque `wxImage`s in
  software and draw the result as a plain opaque bitmap (the same kind of draw
  that renders the first photo). `SetTransition`/`OnPaint` are also guarded
  and log any exception to `trace.txt`.
- **Slideshow froze forever on the first image (black or fixed picture).**
  `SlideshowController` owned a `wxTimer` and bound `wxEVT_TIMER` on the timer
  object itself. wxWidgets delivers timer events to the timer's *owner*, so the
  handler never ran and the slideshow never advanced. The timer is now owned by
  the fullscreen window (and by the preview frame), which binds `wxEVT_TIMER`
  and forwards ticks to the controller.
- **Fade transition did nothing on Windows.** `wxGraphicsContext::BeginLayer()`
  is an empty `// TODO` stub in wxWidgets' GDI+ backend. Crossfades are now
  software-blended from downscaled (≤1280 px) opaque source images so each
  animation frame stays cheap and avoids alpha bitmaps entirely.
- **Empty playlist / unreadable media hung on a black screen.** `/s` shows a
  message when no supported media is found instead of hanging; unreadable
  photos are skipped quickly; videos that accept `Load()` but never deliver
  `wxEVT_MEDIA_LOADED` are skipped after a 10 s watchdog.
- **Setup dialog now warns** (Yes/No) when the selected folders contain no
  supported media.
- **First photo rendered black.** The first image was loaded before the
  fullscreen window had been laid out, so it was scaled to a 0×0 area.
  `ScreensaverFrame` now forces `Layout()` before the first image load.
- **"Unknown option 'S'" at launch.** wxWidgets' default command-line parser
  rejected the screensaver's `/s` argument. `VideoSaverApp` now overrides
  `OnInitCmdLine`/`OnCmdLineParsed` and `ParseMode` is case-insensitive.
- **CI "Configure" step failed.** GitHub Actions' pre-installed vcpkg was older
  than the pinned `builtin-baseline`. The workflow now updates vcpkg before
  configuring.
- **`wxGraphicsContext::SetAlpha` is unavailable.** Alpha is now applied via a
  `wxBitmap` with an alpha channel instead of `SetAlpha`/`BeginLayer`.
- **Wrong header for `wxDirPickerCtrl`.** It lives in `wx/filepicker.h`, not
  `wx/dirctrl.h`.

### Added
- **Startup trace** — every run writes `%APPDATA%\VideoSaver\trace.txt`
  (truncated on launch) with settings, playlist size, each state change
  (`ShowPhoto`, timer start, `Advance`, transition ticks, video load), paint
  exceptions, and fatal exceptions. The last line before a crash pinpoints the
  failing step.
- **`/diag` mode** — `VideoSaver.scr /diag` writes
  `%APPDATA%\VideoSaver\diagnostics.txt` with the effective settings, each
  configured folder (exists? photo/video counts), playlist totals, and the
  first 50 media paths, then shows a message with the path.
- **Video load watchdog** (10 s) so an unsupported/unplayable video cannot
  freeze the slideshow.

### Changed
- Defaults: scan the user's **Pictures + Videos** folders **recursively**,
  5 s photo delay, **Random** transitions, **random** video start position,
  and a **random starting item** on every launch.
- Config key renamed `media_folder` → `media_folders` (array). Existing configs
  reset to the defaults above.
- Media folders are scanned once per launch and the resulting playlist is
  copied to each monitor (shuffled independently per monitor when enabled).

### Known issues
- **`/p` preview thumbnail** (the small preview inside Windows Screen Saver
  Settings) is best-effort via HWND reparenting and may render black/empty.
  The fullscreen `/s` slideshow is unaffected.
- `wxMediaCtrl` stretches video to fill (no cover-crop).
