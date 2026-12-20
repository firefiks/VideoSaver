// VideoSaver — a Windows photo + video screensaver built with wxWidgets.
// Author: firefiks — https://github.com/firefiks

#include <wx/wx.h>
#include <wx/cmdline.h>
#include <wx/display.h>
#include <wx/image.h>
#include <wx/sizer.h>
#include <wx/stdpaths.h>
#include <wx/utils.h>

#include <cstdint>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "Config.h"
#include "MediaScanner.h"
#include "PhotoPanel.h"
#include "ScreensaverFrame.h"
#include "SetupDialog.h"
#include "SlideshowController.h"

#ifdef __WXMSW__
    #include <windows.h>
    #include <wx/msw/winundef.h>
#endif

using namespace VideoSaver;

namespace
{

enum class Mode { Run, Configure, Preview };

// Windows screensaver invocation:
//   /s        run fullscreen
//   /c[:hwnd] configure
//   /p <hwnd> preview (or /p:<hwnd>)
//   /a <hwnd> legacy password change -> treated as configure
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
        else if (arg == "/c" || arg.StartsWith("/c:") ||
                 arg == "-c" || arg.StartsWith("-c:") ||
                 arg == "/a" || arg.StartsWith("/a:"))
        {
            // "/c" is configure; legacy "/a" (password) also opens config.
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

#ifdef __WXMSW__

// Best-effort preview window rendered into the HWND supplied by the Screen
// Saver Settings dialog. Shows the photo slideshow only (videos are skipped).
class PreviewFrame : public wxFrame
{
public:
    PreviewFrame(HWND parentHwnd, const Config& cfg)
        : wxFrame(nullptr, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                  wxBORDER_NONE | wxFRAME_NO_TASKBAR)
    {
        SetBackgroundColour(*wxBLACK);

        RECT rc = {0, 0, 0, 0};
        ::GetClientRect(parentHwnd, &rc);
        const int w = (rc.right > rc.left) ? (rc.right - rc.left) : 320;
        const int h = (rc.bottom > rc.top) ? (rc.bottom - rc.top) : 200;
        SetSize(w, h);

        m_photoPanel = new PhotoPanel(this);
        wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
        sizer->Add(m_photoPanel, 1, wxEXPAND);
        SetSizer(sizer);

        m_controller = std::make_unique<SlideshowController>(m_photoPanel, nullptr);
        m_controller->SetPhotoDelaySeconds(cfg.photoDelaySeconds);
        m_controller->SetTransitionType(cfg.transition);

        std::vector<MediaItem> items;
        MediaScanner::Scan(cfg.mediaFolders, false /* photos only */, items);
        if (cfg.shuffle && items.size() > 1)
        {
            std::random_device rd;
            std::mt19937 g(rd());
            std::shuffle(items.begin(), items.end(), g);
        }
        m_controller->SetPlaylist(std::move(items));

        // Reparent into the preview host window.
        HWND hwnd = static_cast<HWND>(GetHWND());
        ::SetParent(hwnd, parentHwnd);
        LONG_PTR style = ::GetWindowLongPtr(hwnd, GWL_STYLE);
        style = (style & ~WS_POPUP) | WS_CHILD | WS_VISIBLE;
        ::SetWindowLongPtr(hwnd, GWL_STYLE, style);
        ::MoveWindow(hwnd, 0, 0, w, h, TRUE);
        Layout();

        m_controller->Start();
    }

private:
    PhotoPanel* m_photoPanel;
    std::unique_ptr<SlideshowController> m_controller;
};

#endif // __WXMSW__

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

    // Never show the user a fault dialog: terminate the screensaver quietly.
    bool OnExceptionInMainLoop() override { return false; }
    void OnUnhandledException() override { }
    void OnFatalException() override { }
};

bool VideoSaverApp::OnInit()
{
    // Route hard faults (access violations etc.) to OnFatalException() instead
    // of the Windows "program has stopped working" dialog.
    wxHandleFatalExceptions();

    try
    {
        return InitImpl();
    }
    catch (...)
    {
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

    Config cfg;
    ConfigManager::Load(cfg);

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
        if (previewHwnd != 0 && ::IsWindow(parentHwnd))
        {
            try
            {
                new PreviewFrame(parentHwnd, cfg);
                return true; // run the preview event loop
            }
            catch (...)
            {
                return false;
            }
        }
        return false;
    }
#else
    if (mode == Mode::Preview)
        return false; // preview is unsupported off Windows
#endif

    // /s  -> one fullscreen frame per display.
    const unsigned count = wxDisplay::GetCount();
    if (count == 0)
        return false;

    bool anyShown = false;
    for (unsigned i = 0; i < count; ++i)
    {
        try
        {
            wxDisplay display(i);
            new ScreensaverFrame(display.GetGeometry(), cfg);
            anyShown = true;
        }
        catch (...)
        {
            // A display failed to initialize; continue with the others.
        }
    }

    return anyShown;
}

wxIMPLEMENT_APP(VideoSaverApp);
