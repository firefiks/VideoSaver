#include "ScreensaverFrame.h"

#include <wx/app.h>
#include <wx/cursor.h>
#include <wx/sizer.h>
#include <wx/weakref.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "PhotoPanel.h"
#include "SlideshowView.h"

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

ScreensaverFrame::ScreensaverFrame(const wxRect& screenRect, const Config& config,
                                   std::vector<MediaItem> items)
    : wxFrame(nullptr, wxID_ANY, wxEmptyString,
              screenRect.GetPosition(), screenRect.GetSize(),
              wxFRAME_NO_TASKBAR | wxSTAY_ON_TOP | wxBORDER_NONE),
      m_view(nullptr)
{
    ConfigManager::Trace(wxString::Format(
        "ScreensaverFrame ctor rect=(%d,%d %dx%d) items=%lu",
        screenRect.x, screenRect.y, screenRect.width, screenRect.height,
        static_cast<unsigned long>(items.size())));

    SetBackgroundColour(*wxBLACK);
    SetCursor(wxCursor(wxCURSOR_BLANK));

    // Each monitor gets its own SlideshowView, hence its own Playlist with its
    // own RNG, so the displays shuffle independently.
    m_view = std::make_unique<SlideshowView>(this, config, std::move(items));

    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_view.get(), 1, wxEXPAND);
    SetSizer(sizer);

    Bind(wxEVT_SIZE, &ScreensaverFrame::OnSize, this);

    BindExitEvents(this, this);
    BindExitEvents(m_view.get(), this);
    BindExitEvents(m_view->GetPhotoPanel(), this);
    if (m_view->VideoUsable())
        BindExitEvents(m_view->GetMediaWindow(), this);

    m_clock.Start();
    m_mouseBaseline = wxGetMousePosition();

    Show();
    Raise();
    SetFocus();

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

void ScreensaverFrame::SetPlaylist(std::vector<MediaItem> items)
{
    if (!m_view)
        return;
    m_view->SetPlaylist(std::move(items));
    StartPlayback();
}

void ScreensaverFrame::StartPlayback()
{
    if (m_started || !m_view)
        return;

    // Wait for the playlist (the async scan fills it after construction).
    if (!m_view->HasItems())
        return;

    const wxSize frameSize = GetClientSize();
    const wxSize panelSize = m_view->GetPhotoPanel()->GetClientSize();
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
    m_view->Start();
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
    if (m_view)
        m_view->Stop();
    event.Skip(); // default: destroy the window

    // If Windows (or a session shutdown) closed just this one frame, make sure
    // the remaining monitors close too instead of leaving the app half-alive.
    // Deferred so it runs after this frame's close event has finished.
    if (wxTheApp)
        wxTheApp->CallAfter([] { ScreensaverFrame::CloseAll(); });
}

} // namespace VideoSaver
