# VideoSaver

A brand-new, independent Windows screensaver built from scratch with
[wxWidgets](https://www.wxwidgets.org/). It shows a mixed slideshow of photos
and videos from a folder of your choice, fullscreen on every monitor, with
configurable timing, transitions, and video playback.

This project is original code — it does not use, copy, or depend on any
existing screensaver codebase, and the configuration dialog is hand-written
(no wxFormBuilder or generated `config_base*` files).

## Features

- **Photos**: `jpg`, `jpeg`, `png`, `bmp` (via `wxInitAllImageHandlers()`).
- **Videos**: `mp4`, `avi`, `wmv`, played with `wxMediaCtrl` and no player
  chrome (`wxMEDIACTRLPLAYERCONTROLS_NONE`).
- **Multi-monitor**: one fullscreen window per display.
- **Configurable** (shared across all monitors/instances via a single config
  file):
  - Media folders, with an **Include subfolders** toggle (recursive by default)
  - Seconds per photo (1–3600)
  - **Photo sizing**: Fill screen (crop) or Fit whole photo (letterbox)
  - Shuffle playlist order
  - Start playlist at a random item (on/off)
  - Enable/disable videos
  - Video length cap (seconds, `0` = play the full video)
  - Video start position (beginning or random)
  - **Mute video sound**
  - Transition style: `None`, `Fade`, `Slide`, or `Random`
  - Transition duration (0.1–5.0 s)
  - **Restore Defaults** button in the setup dialog
- **Reliability**: config saves are atomic (write temp file, then replace) and
  out-of-range values are clamped on load/save; folder scans skip unreadable
  folders and junction/symlink loops; corrupt or unreadable photos/videos are
  skipped instead of hanging.
- **Proper screensaver behavior**: `/s` runs, `/c` configures, `/p <hwnd>`
  previews (best-effort), and it exits on mouse movement, click, or key press
  (a short startup grace period ignores synthetic motion events so it doesn't
  exit the instant it appears).
- **First run**: if no config file exists or no configured folder is valid, the
  setup dialog opens automatically instead of failing.
- **Static build**: standalone `.scr` with no runtime DLL dependencies.

## Requirements

- Windows 10/11 (x64)
- Visual Studio 2022 Build Tools with the **Desktop development with C++**
  workload
- CMake 3.24+
- Git
- [vcpkg](https://github.com/microsoft/vcpkg) (bootstrapped automatically)
- winget (ships with Windows; used by `setup.ps1` to install missing tools)

## Quick start

Open PowerShell and run:

```powershell
powershell -ExecutionPolicy Bypass -File .\setup.ps1
```

`setup.ps1` is **idempotent**: it checks for Git, the VS Build Tools C++
workload, CMake, and vcpkg, installs anything missing (via `winget`), then
bootstraps vcpkg at `C:\vcpkg`, configures, builds, and prints the path to
`VideoSaver.scr`. If everything is already installed, it skips straight to
configure/build. An existing vcpkg checkout that is too old to contain the
pinned `builtin-baseline` is updated automatically.

## Manual build

```powershell
# 1. vcpkg (one time)
git clone https://github.com/microsoft/vcpkg C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat

# 2. Configure (manifest mode)
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static

# 3. Build
cmake --build build --config Release
```

The output is `build\Release\VideoSaver.scr`.

## Install the screensaver

1. Locate `build\Release\VideoSaver.scr`.
2. **Either** copy it to `C:\Windows\System32\` (administrator required),
   **or** right-click it and choose **Install**.
3. It then appears in **Settings → Personalization → Lock screen → Screen
   saver**.

## Configuration

The setup dialog is opened by Windows (the **Settings…** button), by running
the screensaver with `/c`, or automatically on first run.

Settings are persisted to `%APPDATA%\VideoSaver\config.json`, which is shared
across every monitor/instance:

```json
{
  "media_folders": [
    "C:\\Users\\you\\Pictures",
    "C:\\Users\\you\\Videos"
  ],
  "photo_delay_seconds": 5,
  "shuffle": false,
  "enable_videos": true,
  "video_length_seconds": 0,
  "transition": 3,
  "transition_duration_ms": 700,
  "random_video_start": true,
  "mute_videos": false,
  "photo_sizing": 0,
  "include_subfolders": true,
  "random_start_item": true
}
```

- `media_folders`: list of folders scanned for photos and videos.
- `include_subfolders`: `true` scans subfolders recursively, `false` only the
  immediate contents of each folder.
- `transition`: `0` None, `1` Fade, `2` Slide, `3` Random.
- `transition_duration_ms`: fade/slide animation length in milliseconds
  (100–5000; the dialog shows seconds).
- `photo_sizing`: `0` Fill (cover — crop overflowing edges), `1` Fit (show the
  whole photo with black bars).
- `video_length_seconds`: maximum seconds to play a video before advancing
  (`0` = play to the end).
- `random_video_start`: if `true`, videos begin at a random position.
- `mute_videos`: if `true`, videos play with volume set to 0.
- `random_start_item`: if `true`, each launch starts on a random playlist item;
  if `false`, playback starts with the first item.
- `shuffle`: randomizes playlist order (each monitor shuffles independently).

Missing keys fall back to their defaults, and out-of-range values are clamped
when the config is loaded or saved.

Defaults: the user's **Pictures + Videos** folders (recursive), a **5 s** photo
delay, **Fill** photo sizing, **Random** transitions (0.7 s), video audio on,
**random** video start position, and a **random starting item** on every launch.

## Command line (screensaver contract)

| Argument    | Meaning                                        |
|-------------|------------------------------------------------|
| `/s`        | Run fullscreen on all monitors                 |
| `/c`        | Open the configuration dialog (`/configure` also works) |
| `/p <hwnd>` | Preview into the given window (best-effort)    |
| `/a <hwnd>` | Legacy password change → treated as configure  |
| `/diag`     | Write `%APPDATA%\VideoSaver\diagnostics.txt`   |

### Diagnostics

If the screensaver shows nothing, run:

```powershell
.\VideoSaver.scr /diag
```

It writes `%APPDATA%\VideoSaver\diagnostics.txt` listing the effective settings,
every configured folder (whether it exists and how many photos/videos were found
in it), playlist totals, and the first 50 media files. Paste that file when
reporting a problem.

Every launch also writes a step-by-step trace to
`%APPDATA%\VideoSaver\trace.txt` (overwritten on each start). If the screensaver
crashes or freezes, the last lines of that file show how far it got. You can
also inspect it from a second PowerShell window while `/s` is running:

```powershell
Get-Content "$env:APPDATA\VideoSaver\trace.txt" -Tail 30
```

## Multi-monitor

Each display gets its own borderless `wxFrame` with an **independent playlist**
(so different monitors can show different media). Configuration values are
shared globally via the config file; playback timing is not synchronized
across monitors.

## Continuous integration

A GitHub Actions workflow (`.github/workflows/build.yml`) builds the project
on `windows-latest` and uploads `VideoSaver.scr` as an artifact. After pushing
to your repository (e.g. `github.com/firefiks/VideoSaver`), the build runs
automatically on push/PR and can be run manually from the **Actions** tab.

Note: the first CI run builds wxWidgets and all dependencies from source for
`x64-windows-static`, which can take a while (30–60 minutes).

## Project layout

```
VideoSaver/
├── setup.ps1                  idempotent machine + repo setup
├── vcpkg.json                 manifest (wxwidgets + "media" feature)
├── CMakeLists.txt             static CRT, .scr suffix, WIN32, wx:: targets
├── .gitignore
├── LICENSE
├── .github/workflows/build.yml
└── src/
    ├── main.cpp               /s /c /p /diag handling + first-run redirect
    ├── Config.{h,cpp}         %APPDATA%\VideoSaver\config.json
    ├── SetupDialog.{h,cpp}    hand-written config dialog
    ├── MediaScanner.{h,cpp}   folder scan + extension filter
    ├── SlideshowController.{h,cpp} playlist, timers, transitions
    ├── PhotoPanel.{h,cpp}     cover-fit rendering + fade/slide transitions
    └── ScreensaverFrame.{h,cpp} fullscreen frame + exit on input
```

## Notes and limitations

- **`wxMediaCtrl` fills the monitor by stretching**; true cover-crop is not
  cleanly supported by the control. Video is stretched to fit the display.
  The **Photo sizing** setting (Fill/Fit) applies to photos only.
- **Folder scanning** skips unreadable folders and (on Windows) directory
  junctions/reparse points so a link loop cannot recurse forever. Normal
  subfolders and files are scanned as configured.
- **`/p` preview** embeds a real child window via `wxNativeContainerWindow` +
  `wxNativeWindow` inside the HWND supplied by Screen Saver Settings. It hosts
  the same photo + video slideshow as fullscreen mode; preview remains
  best-effort (if its media control cannot be created it falls back to photos).
- **Video playback** uses `wxMediaCtrl` with the Windows Media Player (WMP10
  ActiveX) backend, falling back to the DirectShow backend if WMP10 is not
  available. Codec support therefore follows what those backends (and installed
  codecs) can decode.
- Config files are plain JSON; invalid/missing values fall back to defaults.

## Credits

Created by [firefiks](https://github.com/firefiks).

## License

The VideoSaver source is MIT-licensed (see `LICENSE`). It links against
wxWidgets, which is LGPL-2.0-or-later with the WxWindows exception that
explicitly permits static linking under a different license for your own code.
