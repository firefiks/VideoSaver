# Changelog

## Unreleased

### Fixed
- **First photo (and photos shown right after a video) could scale against a
  stale/zero panel size and look stretched.** The panel is now laid out before
  an image is loaded, and `PhotoPanel` keeps the decoded source image so a size
  change re-scales it instead of leaving a wrongly-sized bitmap on screen.
- **Playback could start before the fullscreen window had its real size.** The
  slideshow now starts on the next event-loop pass once the frame and panel have
  a non-zero size (with a bounded fallback), instead of inside the constructor.
- **Transition progress could drift when a timer frame was delayed.** The
  crossfade/slide now reads a monotonic clock instead of accumulating fixed
  ticks.
- **`/configure` (and other friendly spellings) launched the screensaver
  instead of the settings dialog.** Any argument starting with `/c` or `-c`
  (`/c`, `/c:<hwnd>`, `/configure`, `/config`, ...), plus `/settings`,
  `configure`, and `config`, now opens the configuration dialog. The raw
  command line is also written to `trace.txt` on startup.
- **Reliability hardening**:
  - Config saves are now **atomic** (write `config.json.tmp`, then replace) with
    a direct-write fallback, so a crash mid-save cannot truncate the config.
  - Loaded/saved settings are validated and clamped (delay 1–3600 s, video cap
    0–3600 s, transition duration 100–5000 ms, valid enum values); the JSON
    integer parser saturates instead of overflowing on absurd values.
  - Folder scanning skips unreadable folders, (on Windows) directory
    reparse points/junctions, and caps recursion depth, so junction loops or
    permission errors cannot hang or abort the whole scan.
  - If Windows closes one monitor's frame externally, the remaining frames now
    close too instead of leaving the process half-alive.
  - Fade frames are composed from the exact centered Fill/Fit view instead of
    rescaling the whole source bitmap into the screen aspect ratio (previously
    a cover-cropped photo visibly squashed during the crossfade).
  - Transition progress trace lines are throttled (every 10th tick) to avoid
    excessive disk writes.
  - `setup.ps1` now detects an existing vcpkg checkout that lacks the pinned
    `builtin-baseline` commit and updates/bootstrap it instead of failing at
    CMake configure time.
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
  `GWL_STYLE`. (Preview was photos-only at that point; it now plays videos too.)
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
- **New setup dialog settings** (also stored in `config.json`, with defaults
  that preserve previous behavior):
  - **Photo sizing**: `Fill` (cover, crop overflow — default) or `Fit`
    (letterbox the whole photo).
  - **Transition duration** (0.1–5.0 s; stored as `transition_duration_ms`,
    default 700 ms) instead of a fixed 700 ms animation.
  - **Include subfolders** toggle (default on/recursive).
  - **Start playlist at a random item** toggle (default on).
  - **Mute video sound** toggle (default off; applies volume 0 to WMP10
    both before `Load()` and before `Play()`).
  - **Restore Defaults** button resets all controls and folders to defaults.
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
- **Pure-C++ `Playlist`** owns the item list, shuffle, random start and
  no-repeat-per-cycle ordering (a fresh cycle is reshuffled only after every
  item has played, and the first item of a new cycle never repeats the last of
  the old one). It has no wxWidgets dependency.
- **`IVideoPlayer` interface** (`Load`/`Play`/`Stop`/`Seek`/`Length`/
  `SetVolume` plus loaded/finished callbacks) decouples the slideshow from
  `wxMediaCtrl`; `WxMediaPlayer` is the current implementation, so a Media
  Foundation/libmpv backend can be added without touching the controller.
- **`test_core` unit tests** for `Config::Validate` + enum mapping, `Playlist`
  ordering, and `MediaScanner` (temp directory), run via `ctest`.
- **`Transition` interface** — Fade and Slide are separate classes created by a
  factory; the panel/controller drive a single `Transition` object, so adding a
  new effect means adding one class instead of editing a switch statement.
- **`SlideshowView`** — the shared photo+video surface (photo panel + media
  control + `IVideoPlayer` + timer + controller) is built once and embedded by
  both `/s` and `/p`, so the two code paths can no longer drift apart.
- **Background media scan** — `/s` now creates the fullscreen frames at once and
  scans the media folders on a worker thread (`BackgroundScanner`, joined on
  shutdown), filling the playlist when the scan completes. Large/slow libraries
  no longer block the screensaver from appearing.
- **Photo preload (depth 1)** — the next photo is decoded and scaled on a worker
  thread (`PhotoPreloader`) while the current one is shown, so the transition
  doesn't stutter on large files.

### Changed
- **`MediaItem` is now wx-free.** `MediaItem.path` is a UTF-8 `std::string`
  (with `MediaType`/`MediaItem` in `MediaItem.h`), converted to/from `wxString`
  only at the UI boundary.
- **Config validation is centralized.** All clamping and enum↔JSON mapping live
  in `ConfigManager::Validate` and `TransitionFromInt`/`PhotoSizingFromInt`
  (single mapping point), used by load, save and the setup dialog.
- `CreateMediaCtrl` moved to `MediaCtrlFactory.{h,cpp}` (backend selection and
  the static media-backend force-linking now live there).
- **Build identity is now recorded.** Every run writes the version, git commit,
  build time, executable path, size and last-modified time to `trace.txt` and
  `diagnostics.txt`, and the Windows binary carries a `VERSIONINFO` resource
  (version 1.1.1), so it is always obvious which `.scr` Windows actually ran.
- Defaults: scan the user's **Pictures + Videos** folders **recursively**,
  5 s photo delay, **Random** transitions (0.7 s), video audio on, **Fill**
  photo sizing, **random** video start position, and a **random starting
  item** on every launch. All new settings default to the previous behavior.
- Config key renamed `media_folder` → `media_folders` (array). Existing configs
  reset to the defaults above.
- Media folders are scanned once per launch and the resulting playlist is
  copied to each monitor (shuffled independently per monitor when enabled).

### Known issues
- **`/p` preview thumbnail** is best-effort via a native child window and may
  render empty if the host window rejects the media control; the fullscreen
  `/s` slideshow is unaffected.
- `wxMediaCtrl` stretches video to fill (no cover-crop); the photo sizing
  setting applies to photos only.
