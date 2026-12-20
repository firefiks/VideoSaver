// VideoSaver — a Windows photo + video screensaver built with wxWidgets.
// Author: firefiks — https://github.com/firefiks

#include <wx/wx.h>
#include <wx/buffer.h>
#include <wx/cmdline.h>
#include <wx/datetime.h>
#include <wx/display.h>
#include <wx/file.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/image.h>
#include <wx/log.h>
#include <wx/mediactrl.h>
#include <wx/sizer.h>
#include <wx/stdpaths.h>
#include <wx/timer.h>
#include <wx/utils.h>

#include <cstdint>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "BuildInfo.h"
#include "Config.h"
#include "MediaScanner.h"
#include "PhotoPanel.h"
#include "ScreensaverFrame.h"
#include "SetupDialog.h"
#include "SlideshowController.h"
#include "WxMediaPlayer.h"

#ifdef __WXMSW__
    #include <windows.h>
    #include <wx/msw/winundef.h>
    #include <wx/nativewin.h>
#endif

using namespace VideoSaver;

namespace
{

enum class Mode { Run, Configure, Preview, Diagnose };

// Windows screensaver invocation:
//   /s        run fullscreen
//   /c[:hwnd] configure
//   /p <hwnd> preview (or /p:<hwnd>)
//   /a <hwnd> legacy password change -> treated as configure
//   /diag     write %APPDATA%\VideoSaver\diagnostics.txt and exit
Mode ParseMode(int argc, wxChar** argv, wxULongLong_t* previewHwnd)
{
    Mode mode = Mode::Run;
    *previewHwnd = 0;

    for (int i = 1; i < argc; ++i)
    {
        const wxString arg = wxString(argv[i]).Lower();

        if (arg == "/s" || arg == "-s")
        {
            mode = Mode::Run;
        }
        else if (arg == "/diag" || arg == "-diag")
        {
            mode = Mode::Diagnose;
        }
        else if (arg.StartsWith("/c") || arg.StartsWith("-c") ||
                 arg == "/settings" || arg == "-settings" ||
                 arg == "configure" || arg == "config" ||
                 arg.StartsWith("/a") || arg.StartsWith("-a"))
        {
            // "/c", "/c:<hwnd>" (Windows), and friendly spellings such as
            // "/configure", "/config", "/settings" all open the configuration
            // dialog. Legacy "/a" (password) is also treated as configure.
            mode = Mode::Configure;
        }
        else if (arg == "/p" || arg == "-p")
        {
            mode = Mode::Preview;
            if (i + 1 < argc)
                wxString(argv[i + 1]).ToULongLong(previewHwnd);
        }
        else if (arg.StartsWith("/p:") || arg.StartsWith("-p:"))
        {
            mode = Mode::Preview;
            arg.Mid(3).ToULongLong(previewHwnd);
        }
    }

    return mode;
}

const wxChar* TransitionName(TransitionType type)
{
    switch (type)
    {
    case TransitionType::None: return wxT("None");
    case TransitionType::Fade: return wxT("Fade");
    case TransitionType::Slide: return wxT("Slide");
    case TransitionType::Random: return wxT("Random");
    }
    return wxT("Unknown");
}

const wxChar* PhotoSizingName(PhotoSizing sizing)
{
    switch (sizing)
    {
    case PhotoSizing::Fill: return wxT("Fill (crop)");
    case PhotoSizing::Fit: return wxT("Fit (whole photo)");
    }
    return wxT("Unknown");
}

bool WriteTextFile(const wxString& path, const wxString& text)
{
    wxFile file(path, wxFile::write);
    if (!file.IsOpened())
        return false;

    const wxScopedCharBuffer utf8 = text.utf8_str();
    return file.Write(utf8.data(), utf8.length()) == utf8.length();
}

// Human-readable report used by `/diag` to find out why the slideshow has
// nothing (or the wrong things) to show.
wxString BuildDiagnostics(const Config& cfg)
{
    wxString out;
    out += "VideoSaver diagnostics\n";
    out += "Generated: " + wxDateTime::Now().FormatISOCombined(' ') + "\n";
    out += "Build: " + BuildInfo::Identity() + "\n";
    out += "wxWidgets: ";
    out += wxVERSION_STRING;
    out += "\n";
    out += "Config file: " + ConfigManager::ConfigFile() + "\n";
    out += "Config file exists: ";
    out += wxFileExists(ConfigManager::ConfigFile()) ? "yes" : "no";
    out += "\n\n";

    out += "Settings:\n";
    out += wxString::Format("  photo_delay_seconds: %d\n", cfg.photoDelaySeconds);
    out += "  enable_videos: ";
    out += cfg.enableVideos ? "true" : "false";
    out += "\n";
    out += wxString::Format("  video_length_seconds: %d\n", cfg.videoLengthSeconds);
    out += wxString::Format("  transition: %d (%s)\n",
                            static_cast<int>(cfg.transition),
                            TransitionName(cfg.transition));
    out += "  shuffle: ";
    out += cfg.shuffle ? "true" : "false";
    out += "\n";
    out += "  random_video_start: ";
    out += cfg.randomVideoStart ? "true" : "false";
    out += "\n";
    out += "  mute_videos: ";
    out += cfg.muteVideos ? "true" : "false";
    out += "\n";
    out += wxString::Format("  transition_duration_ms: %d\n", cfg.transitionDurationMs);
    out += wxString::Format("  photo_sizing: %d (%s)\n",
                            static_cast<int>(cfg.photoSizing),
                            PhotoSizingName(cfg.photoSizing));
    out += "  include_subfolders: ";
    out += cfg.includeSubfolders ? "true" : "false";
    out += "\n";
    out += "  random_start_item: ";
    out += cfg.randomStartItem ? "true" : "false";
    out += "\n\n";

    out += "Media folders:\n";
    if (cfg.mediaFolders.empty())
        out += "  (none configured)\n";

    std::vector<MediaItem> all;
    unsigned long totalPhotos = 0;
    unsigned long totalVideos = 0;

    for (const wxString& folder : cfg.mediaFolders)
    {
        out += "  " + folder + "\n";
        if (folder.empty())
        {
            out += "    exists: no (empty path)\n";
            continue;
        }

        const bool exists = wxDirExists(folder);
        out += "    exists: ";
        out += exists ? "yes" : "no";
        out += "\n";
        if (!exists)
            continue;

        std::vector<MediaItem> items;
        try
        {
            MediaScanner::Scan(std::vector<wxString>{ folder }, true, items,
                               cfg.includeSubfolders);
        }
        catch (...)
        {
            items.clear();
        }

        unsigned long photos = 0;
        unsigned long videos = 0;
        for (const MediaItem& item : items)
        {
            if (item.type == MediaType::Photo)
                ++photos;
            else
                ++videos;
            all.push_back(item);
        }
        totalPhotos += photos;
        totalVideos += videos;

        out += wxString::Format("    photos: %lu\n", photos);
        out += wxString::Format("    videos: %lu\n", videos);
    }

    out += "\nPlaylist summary:\n";
    out += wxString::Format("  total photos: %lu\n", totalPhotos);
    out += wxString::Format("  total videos: %lu\n", totalVideos);
    out += wxString::Format("  items to play (videos enabled): %lu\n",
                            totalPhotos + (cfg.enableVideos ? totalVideos : 0UL));
    out += wxString::Format("  items to play (videos disabled): %lu\n", totalPhotos);

    out += "\nFirst media files found:\n";
    const size_t maxList = 50;
    for (size_t i = 0; i < all.size() && i < maxList; ++i)
    {
        out += "  [";
        out += (all[i].type == MediaType::Photo) ? "photo" : "video";
        out += "] " + wxString::FromUTF8(all[i].path) + "\n";
    }
    if (all.size() > maxList)
    {
        out += wxString::Format("  ... and %lu more\n",
                                static_cast<unsigned long>(all.size() - maxList));
    }

    return out;
}

#ifdef __WXMSW__

// Best-effort preview embedded into the HWND supplied by the Screen Saver
// Settings dialog. Instead of reparenting a top-level frame with SetParent,
// the Settings HWND is wrapped as a wxNativeContainerWindow, a real child
// HWND is created inside it, and that child is wrapped in a wxNativeWindow
// which hosts the same PhotoPanel/wxMediaCtrl slideshow as the fullscreen mode.
class PreviewWindow : public wxNativeWindow
{
public:
    PreviewWindow()
        : wxNativeWindow(),
          m_photoPanel(nullptr),
          m_mediaCtrl(nullptr),
          m_timer(this)
    {
    }

    ~PreviewWindow() override
    {
        if (m_controller)
            m_controller->Stop();
    }

    bool Init(wxWindow* parent, wxNativeWindowHandle handle, const Config& cfg)
    {
        if (!Create(parent, wxID_ANY, handle))
            return false;

        SetBackgroundColour(*wxBLACK);

        m_photoPanel = new PhotoPanel(this);

        wxString backend;
        m_mediaCtrl = CreateMediaCtrl(this, backend);
        const bool videoUsable = (m_mediaCtrl != nullptr);
        if (videoUsable)
        {
            m_videoPlayer = std::make_unique<WxMediaPlayer>(m_mediaCtrl);
            m_mediaCtrl->Hide();
        }

        wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
        sizer->Add(m_photoPanel, 1, wxEXPAND);
        if (videoUsable)
            sizer->Add(m_mediaCtrl, 1, wxEXPAND);
        SetSizer(sizer);

        m_controller = std::make_unique<SlideshowController>(
            m_photoPanel, videoUsable ? m_mediaCtrl : nullptr, m_videoPlayer.get(), &m_timer);
        m_controller->SetShuffle(cfg.shuffle);
        m_controller->SetPhotoDelaySeconds(cfg.photoDelaySeconds);
        m_controller->SetVideoLengthSeconds(cfg.videoLengthSeconds);
        m_controller->SetTransitionType(cfg.transition);
        m_controller->SetTransitionDurationMs(cfg.transitionDurationMs);
        m_controller->SetPhotoSizing(cfg.photoSizing);
        m_controller->SetRandomVideoStart(cfg.randomVideoStart);
        m_controller->SetRandomStartItem(cfg.randomStartItem);
        m_controller->SetMuteVideos(cfg.muteVideos);
        m_controller->SetLoopVideo(false);

        Bind(wxEVT_TIMER, &PreviewWindow::OnTimer, this);

        std::vector<MediaItem> items;
        MediaScanner::Scan(cfg.mediaFolders, videoUsable && cfg.enableVideos, items,
                           cfg.includeSubfolders);

        unsigned long photos = 0;
        unsigned long videos = 0;
        for (const MediaItem& item : items)
        {
            if (item.type == MediaType::Photo)
                ++photos;
            else
                ++videos;
        }

        const unsigned long itemCount = static_cast<unsigned long>(items.size());
        m_controller->SetPlaylist(std::move(items));

        const wxString backendLabel = videoUsable ? backend : wxString("none");
        Layout();
        ConfigManager::Trace(wxString::Format(
            "PreviewWindow init client=%dx%d videoUsable=%s backend=%s photos=%lu videos=%lu items=%lu",
            GetClientSize().x, GetClientSize().y,
            videoUsable ? "yes" : "no", backendLabel,
            photos, videos, itemCount));

        m_controller->Start();
        return true;
    }

private:
    void OnTimer(wxTimerEvent&)
    {
        try
        {
            if (m_controller)
                m_controller->OnTimerTick();
        }
        catch (...)
        {
            ConfigManager::Trace("PreviewWindow OnTimer exception");
        }
    }

    PhotoPanel*  m_photoPanel;
    wxMediaCtrl* m_mediaCtrl;
    std::unique_ptr<IVideoPlayer> m_videoPlayer; // declared before m_controller
    wxTimer      m_timer;
    std::unique_ptr<SlideshowController> m_controller;
};

#endif // __WXMSW__

// Screensavers must never show wxWidgets error/log dialogs. Route every
// wxLog message into the void (our own diagnostics go to trace.txt directly).
class SilentLogTarget : public wxLog
{
protected:
    void DoLogTextAtLevel(wxLogLevel, const wxString&) override {}
};

} // namespace

class VideoSaverApp : public wxApp
{
public:
    bool OnInit() override;

private:
    bool InitImpl();

    // Accept the Windows screensaver command line instead of letting wxWidgets'
    // default parser reject /s /c /p /a.
    void OnInitCmdLine(wxCmdLineParser& parser) override;
    bool OnCmdLineParsed(wxCmdLineParser& parser) override;

    // Never show the user a fault dialog: log to trace.txt and terminate the
    // screensaver quietly.
    bool OnExceptionInMainLoop() override
    {
        ConfigManager::Trace("OnExceptionInMainLoop");
        return false;
    }
    void OnUnhandledException() override
    {
        ConfigManager::Trace("OnUnhandledException");
    }
    void OnFatalException() override
    {
        ConfigManager::Trace("FATAL exception (OnFatalException)");
    }
};

bool VideoSaverApp::OnInit()
{
    // Suppress any wxWidgets log/error dialog (corrupt media, unavailable
    // codec, etc.); faults still go to trace.txt below.
    wxLog* previousLog = wxLog::SetActiveTarget(new SilentLogTarget());
    delete previousLog;

    // Route hard faults (access violations etc.) to OnFatalException() instead
    // of the Windows "program has stopped working" dialog.
    wxHandleFatalExceptions();

    try
    {
        return InitImpl();
    }
    catch (...)
    {
        ConfigManager::Trace("OnInit exception");
        return false;
    }
}

void VideoSaverApp::OnInitCmdLine(wxCmdLineParser& parser)
{
    // Windows launches .scr files with /s (or /S), /c[:hwnd], /p <hwnd>,
    // /a <hwnd>. We parse argv directly in ParseMode(), so disable wxWidgets'
    // default option parsing (which only knows /h and --verbose) and accept
    // every argument as a plain parameter instead.
    parser.SetSwitchChars(wxEmptyString);
    parser.AddParam("args", wxCMD_LINE_VAL_STRING,
                    wxCMD_LINE_PARAM_OPTIONAL | wxCMD_LINE_PARAM_MULTIPLE);
}

bool VideoSaverApp::OnCmdLineParsed(wxCmdLineParser& WXUNUSED(parser))
{
    return true; // handled manually in ParseMode()/InitImpl()
}

bool VideoSaverApp::InitImpl()
{
    if (!wxApp::OnInit())
        return false;

    SetAppName("VideoSaver");

    // Register decoders for jpg/jpeg/png/bmp (and the rest wx supports).
    wxInitAllImageHandlers();

    wxULongLong_t previewHwnd = 0;
    const Mode mode = ParseMode(argc, argv, &previewHwnd);

    ConfigManager::TraceReset("VideoSaver start " + BuildInfo::Identity());
    wxString cmdLine;
    for (int i = 0; i < argc; ++i)
    {
        cmdLine += " [";
        cmdLine += wxString(argv[i]);
        cmdLine += "]";
    }
    ConfigManager::Trace("Args:" + cmdLine);
    ConfigManager::Trace(wxString::Format("Init mode=%d", static_cast<int>(mode)));

    Config cfg;
    ConfigManager::Load(cfg);
    ConfigManager::Trace(wxString::Format(
        "Config usable=%s folders=%lu delay=%d videos=%s videoLen=%d transition=%d "
        "transitionMs=%d shuffle=%s randomStart=%s mute=%s sizing=%d recursive=%s "
        "randomStartItem=%s",
        wxString(ConfigManager::IsUsable(cfg) ? "yes" : "no"),
        static_cast<unsigned long>(cfg.mediaFolders.size()),
        cfg.photoDelaySeconds,
        wxString(cfg.enableVideos ? "true" : "false"),
        cfg.videoLengthSeconds,
        static_cast<int>(cfg.transition),
        cfg.transitionDurationMs,
        wxString(cfg.shuffle ? "true" : "false"),
        wxString(cfg.randomVideoStart ? "true" : "false"),
        wxString(cfg.muteVideos ? "true" : "false"),
        static_cast<int>(cfg.photoSizing),
        wxString(cfg.includeSubfolders ? "true" : "false"),
        wxString(cfg.randomStartItem ? "true" : "false")));

    // /diag -> write a diagnostics report and exit.
    if (mode == Mode::Diagnose)
    {
        const wxString path = ConfigManager::ConfigDir() + wxFILE_SEP_PATH + "diagnostics.txt";
        const wxString dir = ConfigManager::ConfigDir();
        bool ok = wxDirExists(dir) ||
                  wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
        if (ok)
            ok = WriteTextFile(path, BuildDiagnostics(cfg));

        wxString msg = ok ? wxString("Diagnostics written to:\n\n")
                          : wxString("Could not write diagnostics to:\n\n");
        msg += path;
        wxMessageBox(msg, "VideoSaver", wxOK | (ok ? wxICON_INFORMATION : wxICON_ERROR));
        return false;
    }

    // /c  -> open configuration dialog, then exit.
    if (mode == Mode::Configure)
    {
        SetupDialog dlg(nullptr, cfg);
        dlg.ShowModal(); // Save() happens inside the dialog
        return false;
    }

    // /s first run (or missing/invalid folder) -> present setup first.
    if (mode == Mode::Run && !ConfigManager::IsUsable(cfg))
    {
        SetupDialog dlg(nullptr, cfg);
        if (dlg.ShowModal() != wxID_OK)
            return false; // user cancelled

        ConfigManager::Load(cfg);
        if (!ConfigManager::IsUsable(cfg))
            return false;
    }

#ifdef __WXMSW__
    // /p <hwnd> -> preview (best effort).
    if (mode == Mode::Preview)
    {
        HWND parentHwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(previewHwnd));
        if (previewHwnd == 0 || !::IsWindow(parentHwnd))
            return false;

        try
        {
            RECT rc = {0, 0, 0, 0};
            ::GetClientRect(parentHwnd, &rc);
            const int w = (rc.right > rc.left) ? (rc.right - rc.left) : 320;
            const int h = (rc.bottom > rc.top) ? (rc.bottom - rc.top) : 200;

            // Wrap the Settings-provided HWND instead of reparenting a top-level
            // frame into it.
            auto* container = new wxNativeContainerWindow();
            if (!container->Create(parentHwnd))
            {
                ConfigManager::Trace("Preview: wxNativeContainerWindow::Create failed");
                delete container;
                return false;
            }

            // Create a real child HWND inside the host and wrap it as a
            // wxNativeWindow (wxNativeWindow requires a child whose parent is
            // the wx parent's HWND).
            HWND child = ::CreateWindowExW(
                0, L"STATIC", L"",
                WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                0, 0, w, h, parentHwnd, nullptr, nullptr, nullptr);
            if (!child)
            {
                ConfigManager::Trace("Preview: CreateWindowEx failed");
                delete container;
                return false;
            }

            auto* preview = new PreviewWindow();
            if (!preview->Init(container, child, cfg))
            {
                ConfigManager::Trace("Preview: PreviewWindow::Init failed");
                delete preview;
                ::DestroyWindow(child);
                delete container;
                return false;
            }

            ConfigManager::Trace(wxString::Format("Preview created w=%d h=%d", w, h));
            return true; // run the preview event loop
        }
        catch (...)
        {
            ConfigManager::Trace("Preview creation exception");
            return false;
        }
    }
#else
    if (mode == Mode::Preview)
        return false; // preview is unsupported off Windows
#endif

    // /s  -> one fullscreen frame per display.
    const unsigned count = wxDisplay::GetCount();
    if (count == 0)
        return false;

    // Scan once up front so we can tell the user when there is nothing to show
    // instead of sitting on an endless black screen.
    std::vector<MediaItem> items;
    try
    {
        MediaScanner::Scan(cfg.mediaFolders, cfg.enableVideos, items,
                           cfg.includeSubfolders);
    }
    catch (...)
    {
        items.clear();
    }

    unsigned long photoCount = 0;
    unsigned long videoCount = 0;
    for (const MediaItem& item : items)
    {
        if (item.type == MediaType::Photo)
            ++photoCount;
        else
            ++videoCount;
    }

    ConfigManager::Trace(wxString::Format(
        "Media scan total=%lu photos=%lu videos=%lu enableVideos=%s",
        static_cast<unsigned long>(items.size()),
        static_cast<unsigned long>(photoCount),
        static_cast<unsigned long>(videoCount),
        wxString(cfg.enableVideos ? "true" : "false")));

    if (items.empty())
    {
        ConfigManager::Trace("No supported media found; showing message");
        wxString msg = "No supported photos or videos were found in:\n\n";
        for (const wxString& folder : cfg.mediaFolders)
            msg += "  " + folder + "\n";
        msg += "\nSupported photos: jpg, jpeg, png, bmp\n"
               "Supported videos: mp4, avi, wmv\n\n"
               "Run VideoSaver.scr /c to add media folders, or /diag for a report.";
        wxMessageBox(msg, "VideoSaver", wxOK | wxICON_INFORMATION);
        return false;
    }

    bool anyShown = false;
    for (unsigned i = 0; i < count; ++i)
    {
        try
        {
            wxDisplay display(i);
            new ScreensaverFrame(display.GetGeometry(), cfg, items);
            anyShown = true;
        }
        catch (...)
        {
            // A display failed to initialize; continue with the others.
            ConfigManager::Trace(wxString::Format("Display %u frame creation exception", i));
        }
    }

    ConfigManager::Trace(wxString("Init done anyShown=") + (anyShown ? "yes" : "no"));
    return anyShown;
}

wxIMPLEMENT_APP(VideoSaverApp);
