# Changelog

## Unreleased

### Fixed
- **Slideshow froze forever on the first image (black or fixed picture).**
  `SlideshowController` owned a `wxTimer` and bound `wxEVT_TIMER` on the timer
  object itself. wxWidgets delivers timer events to the timer's *owner*, so the
  handler never ran and the slideshow never advanced. The timer is now owned by
  the fullscreen window (and by the preview frame), which binds `wxEVT_TIMER`
  and forwards ticks to the controller.
- **Fade transition did nothing on Windows.** `wxGraphicsContext::BeginLayer()`
  is an empty `// TODO` stub in wxWidgets' GDI+ backend. Crossfades now draw an
  alpha-channel copy of the destination bitmap over the source (built from a
  ≤1280 px overlay so each animation frame stays cheap).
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
