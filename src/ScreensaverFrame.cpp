#include "ScreensaverFrame.h"

#include <wx/app.h>
#include <wx/cursor.h>
#include <wx/log.h>
#include <wx/mediactrl.h>
#include <wx/sizer.h>
#include <wx/weakref.h>

#include <algorithm>
#include <random>
#include <utility>
#include <vector>

#include "MediaScanner.h"
#include "PhotoPanel.h"
#include "SlideshowController.h"
#include "WxMediaPlayer.h"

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
        // A missing backend is expected (we try the next one); don't let
        // wxWidgets log it as a user-visible error dialog.
        wxLogNull suppressLogs;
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

ScreensaverFrame::ScreensaverFrame(const wxRect& screenRect, const Config& config,
                                   std::vector<MediaItem> items)
    : wxFrame(nullptr, wxID_ANY, wxEmptyString,
              screenRect.GetPosition(), screenRect.GetSize(),
              wxFRAME_NO_TASKBAR | wxSTAY_ON_TOP | wxBORDER_NONE),
      m_photoPanel(nullptr),
      m_mediaCtrl(nullptr),
      m_timer(this)
{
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
    const wxString backendLabel = mediaUsable ? mediaBackend : wxString("none");
    ConfigManager::Trace(wxString("ScreensaverFrame mediaUsable=") +
                         (mediaUsable ? "yes" : "no") + " backend=" +
                         backendLabel);
    if (mediaUsable)
    {
        m_videoPlayer = std::make_unique<WxMediaPlayer>(m_mediaCtrl);
        m_mediaCtrl->Hide();
    }

    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_photoPanel, 1, wxEXPAND);
    if (mediaUsable)
        sizer->Add(m_mediaCtrl, 1, wxEXPAND);
    SetSizer(sizer);

    // Each monitor gets its own controller, hence its own Playlist with its own
    // RNG, so the displays shuffle independently.
    m_controller = std::make_unique<SlideshowController>(
        m_photoPanel, mediaUsable ? m_mediaCtrl : nullptr, m_videoPlayer.get(), &m_timer);
    m_controller->SetShuffle(config.shuffle);
    m_controller->SetPhotoDelaySeconds(config.photoDelaySeconds);
    m_controller->SetVideoLengthSeconds(config.videoLengthSeconds);
    m_controller->SetTransitionType(config.transition);
    m_controller->SetTransitionDurationMs(config.transitionDurationMs);
    m_controller->SetPhotoSizing(config.photoSizing);
    m_controller->SetRandomVideoStart(config.randomVideoStart);
    m_controller->SetRandomStartItem(config.randomStartItem);
    m_controller->SetMuteVideos(config.muteVideos);
    m_controller->SetLoopVideo(false); // advance on finish
    m_controller->SetPlaylist(std::move(items));

    // The frame (a window) owns the timer; its wxEVT_TIMER is delivered here
    // and forwarded to the controller.
    Bind(wxEVT_TIMER, &ScreensaverFrame::OnTimer, this);
    Bind(wxEVT_SIZE, &ScreensaverFrame::OnSize, this);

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

    // Register only once construction succeeded, so a failed constructor can
    // never leave a dangling pointer for CloseAll() to walk into.
    FrameRegistry().push_back(this);

    // Start playback on the next event-loop pass, after pending size events
    // have been delivered and the panel has its real client size. StartPlayback
    // re-checks the size and waits if it is not available yet.
    if (wxTheApp)
    {
        wxWeakRef<ScreensaverFrame> ref(this);
        wxTheApp->CallAfter([ref]() mutable
        {
            if (ref)
                ref->StartPlayback();
        });
    }
    else
    {
        StartPlayback();
    }

    ConfigManager::Trace("ScreensaverFrame ctor done");
}

ScreensaverFrame::~ScreensaverFrame()
{
    auto& frames = FrameRegistry();
    frames.erase(std::remove(frames.begin(), frames.end(), this), frames.end());
}

void ScreensaverFrame::OnTimer(wxTimerEvent&)
{
    try
    {
        if (m_controller)
            m_controller->OnTimerTick();
    }
    catch (...)
    {
        ConfigManager::Trace("ScreensaverFrame OnTimer exception");
    }
}

void ScreensaverFrame::OnSize(wxSizeEvent& event)
{
    event.Skip();
    if (m_started)
        return;

    // Defer so we don't re-enter the size handler via StartPlayback()'s Layout().
    if (wxTheApp)
    {
        wxWeakRef<ScreensaverFrame> ref(this);
        wxTheApp->CallAfter([ref]() mutable
        {
            if (ref)
                ref->StartPlayback();
        });
    }
    else
    {
        StartPlayback();
    }
}

void ScreensaverFrame::StartPlayback()
{
    if (m_started || !m_controller)
        return;

    const wxSize frameSize = GetClientSize();
    const wxSize panelSize = m_photoPanel ? m_photoPanel->GetClientSize() : wxSize();
    const bool sized = frameSize.x > 0 && frameSize.y > 0 &&
                       panelSize.x > 0 && panelSize.y > 0;

    if (!sized)
    {
        // The window exists but is not laid out yet. Retry once the pending
        // size event arrives (or on the next loop pass), with a bounded cap so
        // a pathological environment can't loop forever.
        if (++m_startAttempts <= 20)
        {
            Layout();
            if (wxTheApp)
            {
                wxWeakRef<ScreensaverFrame> ref(this);
                wxTheApp->CallAfter([ref]() mutable
                {
                    if (ref)
                        ref->StartPlayback();
                });
            }
            return;
        }
        // Give up waiting and start anyway; PhotoPanel falls back to the parent
        // size, so the first image still shows instead of staying black.
    }

    m_started = true;
    ConfigManager::Trace(wxString::Format(
        "StartPlayback panel=%dx%d frame=%dx%d attempts=%d",
        panelSize.x, panelSize.y, frameSize.x, frameSize.y, m_startAttempts));
    m_controller->Start();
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

    // If Windows (or a session shutdown) closed just this one frame, make sure
    // the remaining monitors close too instead of leaving the app half-alive.
    // Deferred so it runs after this frame's close event has finished.
    if (wxTheApp)
        wxTheApp->CallAfter([] { ScreensaverFrame::CloseAll(); });
}

} // namespace VideoSaver
