# Changelog

## Unreleased

### Fixed
- **First photo rendered black.** The first image was loaded before the
  fullscreen window had been laid out, so it was scaled to a 0×0 area.
  `ScreensaverFrame` now forces `Layout()` before the first image load.
- **"Unknown option 'S'" at launch.** wxWidgets' default command-line parser
  rejected the screensaver's `/s` argument. `VideoSaverApp` now overrides
  `OnInitCmdLine`/`OnCmdLineParsed` and `ParseMode` is case-insensitive.
- **CI "Configure" step failed.** GitHub Actions' pre-installed vcpkg was older
  than the pinned `builtin-baseline`. The workflow now updates vcpkg before
  configuring.
- **`wxGraphicsContext::SetAlpha` is unavailable.** Replaced with the portable
  `BeginLayer`/`EndLayer` API for crossfade/slide transitions.
- **Wrong header for `wxDirPickerCtrl`.** It lives in `wx/filepicker.h`, not
  `wx/dirctrl.h`.

### Changed
- Defaults: scan the user's **Pictures + Videos** folders **recursively**,
  5 s photo delay, **Random** transitions, **random** video start position,
  and a **random starting item** on every launch.
- Config key renamed `media_folder` → `media_folders` (array). Existing configs
  reset to the defaults above.

### Known issues
- **`/p` preview thumbnail** (the small preview inside Windows Screen Saver
  Settings) is best-effort via HWND reparenting and may render black/empty.
  The fullscreen `/s` slideshow is unaffected.
- `wxMediaCtrl` stretches video to fill (no cover-crop).
