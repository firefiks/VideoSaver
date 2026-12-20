#include "ScreensaverFrame.h"

#include <wx/app.h>
#include <wx/cursor.h>
#include <wx/mediactrl.h>
#include <wx/sizer.h>

#include <algorithm>
#include <random>
#include <utility>
#include <vector>

#include "MediaScanner.h"
#include "PhotoPanel.h"
#include "SlideshowController.h"

// Static MSW build: wxMediaCtrl backends live in their own object files and are
// otherwise discarded by the linker. Force-link them (same as the official
// mediaplayer sample).
#if defined(__WXMSW__) && !defined(WXUSINGDLL)
    #include <wx/link.h>
    wxFORCE_LINK_MODULE(wxmediabackend_am)
    wxFORCE_LINK_MODULE(wxmediabackend_qt)
    wxFORCE_LINK_MODULE(wxmediabackend_wmp10)
#endif

namespace VideoSaver
{

namespace
{
    std::vector<ScreensaverFrame*>& FrameRegistry()
    {
        static std::vector<ScreensaverFrame*> frames;
        return frames;
    }

#ifdef __WXMSW__
    // On Windows, wxMediaCtrl's default backend selection can pick the legacy
    // DirectShow/ActiveMovie control, which on current Windows often doesn't
    // deliver wxEVT_MEDIA_LOADED (or fires spurious stop events). Prefer the
    // WMP10 ActiveX backend and only fall back to DirectShow if WMP10 can't be
    // created at all (e.g. Windows without Media Player Legacy).
    wxMediaCtrl* CreateMediaCtrl(wxWindow* parent, wxString& backendName)
    {
        const wxString backends[] = { wxMEDIABACKEND_WMP10,
                                      wxMEDIABACKEND_DIRECTSHOW };
        for (const wxString& backend : backends)
        {
            wxMediaCtrl* ctrl = new wxMediaCtrl();
            if (ctrl->Create(parent, wxID_ANY, wxEmptyString,
                             wxDefaultPosition, wxDefaultSize,
                             wxMEDIACTRLPLAYERCONTROLS_NONE, backend))
            {
                backendName = backend;
                return ctrl;
            }
            ConfigManager::Trace("MediaCtrl creation failed for backend " + backend);
            delete ctrl;
        }
        return nullptr;
    }
#else
    wxMediaCtrl* CreateMediaCtrl(wxWindow* parent, wxString& backendName)
    {
        wxMediaCtrl* ctrl = new wxMediaCtrl(parent, wxID_ANY, wxEmptyString,
                                            wxDefaultPosition, wxDefaultSize,
                                            wxMEDIACTRLPLAYERCONTROLS_NONE);
        if (ctrl->GetHandle() == 0)
        {
            delete ctrl;
            return nullptr;
        }
        backendName = "default";
        return ctrl;
    }
#endif
}

ScreensaverFrame::ScreensaverFrame(const wxRect& screenRect, const Config& config,
                                   std::vector<MediaItem> items)
    : wxFrame(nullptr, wxID_ANY, wxEmptyString,
              screenRect.GetPosition(), screenRect.GetSize(),
              wxFRAME_NO_TASKBAR | wxSTAY_ON_TOP | wxBORDER_NONE),
      m_photoPanel(nullptr),
      m_mediaCtrl(nullptr),
      m_timer(this)
{
    FrameRegistry().push_back(this);

    ConfigManager::Trace(wxString::Format(
        "ScreensaverFrame ctor rect=(%d,%d %dx%d) items=%lu",
        screenRect.x, screenRect.y, screenRect.width, screenRect.height,
        static_cast<unsigned long>(items.size())));

    SetBackgroundColour(*wxBLACK);
    SetCursor(wxCursor(wxCURSOR_BLANK));

    m_photoPanel = new PhotoPanel(this);

    wxString mediaBackend;
    m_mediaCtrl = CreateMediaCtrl(this, mediaBackend);

    // If no media backend could be created, degrade to a photos-only slideshow
    // instead of failing or crashing later.
    const bool mediaUsable = (m_mediaCtrl != nullptr);
    ConfigManager::Trace(wxString("ScreensaverFrame mediaUsable=") +
                         (mediaUsable ? "yes" : "no") + " backend=" +
                         (mediaUsable ? mediaBackend : "none"));
    if (mediaUsable)
        m_mediaCtrl->Hide();

    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_photoPanel, 1, wxEXPAND);
    if (mediaUsable)
        sizer->Add(m_mediaCtrl, 1, wxEXPAND);
    SetSizer(sizer);

    // Each monitor gets its own copy of the playlist, independently shuffled
    // so the displays do not have to stay in lockstep.
    if (config.shuffle && items.size() > 1)
    {
        std::random_device rd;
        std::mt19937 g(rd());
        std::shuffle(items.begin(), items.end(), g);
    }

    m_controller = std::make_unique<SlideshowController>(
        m_photoPanel, mediaUsable ? m_mediaCtrl : nullptr, &m_timer);
    m_controller->SetPhotoDelaySeconds(config.photoDelaySeconds);
    m_controller->SetVideoLengthSeconds(config.videoLengthSeconds);
    m_controller->SetTransitionType(config.transition);
    m_controller->SetRandomVideoStart(config.randomVideoStart);
    m_controller->SetLoopVideo(false); // advance on finish
    m_controller->SetPlaylist(std::move(items));

    // The frame (a window) owns the timer; its wxEVT_TIMER is delivered here
    // and forwarded to the controller.
    Bind(wxEVT_TIMER, &ScreensaverFrame::OnTimer, this);

    BindExitEvents(this, this);
    BindExitEvents(m_photoPanel, this);
    if (mediaUsable)
        BindExitEvents(m_mediaCtrl, this);

    m_clock.Start();
    m_mouseBaseline = wxGetMousePosition();

    Show();
    Raise();
    SetFocus();

    // Ensure the sizer lays out the children (giving the photo panel its real
    // size) before the first image loads — otherwise the first photo is scaled
    // to a 0x0 area and appears black.
    Layout();
    ConfigManager::Trace(wxString::Format("ScreensaverFrame layout client=%dx%d",
                                          GetClientSize().x, GetClientSize().y));

    m_controller->Start();
    ConfigManager::Trace("ScreensaverFrame ctor done");
}

ScreensaverFrame::~ScreensaverFrame()
{
    auto& frames = FrameRegistry();
    frames.erase(std::remove(frames.begin(), frames.end(), this), frames.end());
}

void ScreensaverFrame::OnTimer(wxTimerEvent&)
{
    if (m_controller)
        m_controller->OnTimerTick();
}

void ScreensaverFrame::BindExitEvents(wxEvtHandler* source, ScreensaverFrame* frame)
{
    source->Bind(wxEVT_LEFT_DOWN,      &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_LEFT_UP,        &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_MIDDLE_DOWN,    &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_MIDDLE_UP,      &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_RIGHT_DOWN,     &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_RIGHT_UP,       &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_LEFT_DCLICK,    &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_MIDDLE_DCLICK,  &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_RIGHT_DCLICK,   &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_MOTION,         &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_MOUSEWHEEL,     &ScreensaverFrame::OnMouse, frame);
    source->Bind(wxEVT_KEY_DOWN,       &ScreensaverFrame::OnKey,   frame);
}

void ScreensaverFrame::CloseAll()
{
    static bool closing = false;
    if (closing)
        return;
    closing = true;

    const std::vector<ScreensaverFrame*> frames = FrameRegistry(); // copy
    for (ScreensaverFrame* f : frames)
    {
        if (f)
            f->Close(true);
    }

    closing = false;

    if (wxTheApp)
        wxTheApp->ExitMainLoop();
}

void ScreensaverFrame::OnMouse(wxMouseEvent& event)
{
    // Showing/raising the window under the cursor produces synthetic motion
    // events; ignore those during the startup grace period, and afterwards
    // require a real movement (more than a few pixels) to exit.
    const long kGraceMs = 1500;
    const int  kMoveThresholdPx = 5;

    if (event.GetEventType() == wxEVT_MOTION)
    {
        const wxPoint now = wxGetMousePosition();
        const long age = m_clock.Time();

        if (age < kGraceMs)
        {
            m_mouseBaseline = now;
            return;
        }

        const int dx = now.x - m_mouseBaseline.x;
        const int dy = now.y - m_mouseBaseline.y;
        if (dx * dx + dy * dy < kMoveThresholdPx * kMoveThresholdPx)
            return;

        ConfigManager::Trace(wxString::Format("Exit on mouse move age=%ld dx=%d dy=%d",
                                              age, dx, dy));
        CloseAll();
        return;
    }

    ConfigManager::Trace(wxString::Format("Exit on mouse event type=%d age=%ld",
                                          static_cast<int>(event.GetEventType()),
                                          m_clock.Time()));
    CloseAll();
}

void ScreensaverFrame::OnKey(wxKeyEvent&)
{
    ConfigManager::Trace("Exit on key");
    CloseAll();
}

void ScreensaverFrame::OnClose(wxCloseEvent& event)
{
    ConfigManager::Trace("ScreensaverFrame OnClose");
    if (m_controller)
        m_controller->Stop();
    event.Skip(); // default: destroy the window
}

} // namespace VideoSaver
