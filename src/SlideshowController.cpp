#include "SlideshowController.h"

#include <wx/filefn.h>
#include <wx/mediactrl.h>
#include <wx/timer.h>
#include <wx/window.h>

#include <cstdint>
#include <random>
#include <utility>

#include "PhotoPanel.h"

namespace VideoSaver
{

namespace
{
    const int kTransitionTickMs = 25;      // animation frame interval
    const int kVideoLoadTimeoutMs = 10000; // give up on a video that never loads
    const int kSkipDelayMs = 100;          // brief pause before skipping a bad item

    std::uint64_t RandomUInt64()
    {
        static std::mt19937_64 gen = [] {
            std::random_device rd;
            return std::mt19937_64(rd());
        }();
        return gen();
    }

    wxString StateName(int state)
    {
        switch (state)
        {
        case 0: return "Stopped";
        case 1: return "PhotoDelay";
        case 2: return "Transition";
        case 3: return "VideoLoading";
        case 4: return "VideoPlaying";
        case 5: return "PendingSkip";
        default: return "?";
        }
    }
}

SlideshowController::SlideshowController(PhotoPanel* photoPanel, wxMediaCtrl* mediaCtrl,
                                         wxTimer* timer)
    : m_photoPanel(photoPanel),
      m_mediaCtrl(mediaCtrl),
      m_timer(timer)
{
    ConfigManager::Trace(wxString("Controller ctor photoPanel=") +
                         (photoPanel ? "yes" : "no") + " mediaCtrl=" +
                         (mediaCtrl ? "yes" : "no") + " timer=" +
                         (timer ? "yes" : "no"));

    if (m_mediaCtrl)
    {
        m_mediaCtrl->Bind(wxEVT_MEDIA_LOADED, &SlideshowController::OnMediaLoaded, this);
        m_mediaCtrl->Bind(wxEVT_MEDIA_FINISHED, &SlideshowController::OnMediaFinished, this);
    }
}

void SlideshowController::SetPlaylist(std::vector<MediaItem> items)
{
    m_items = std::move(items);
    m_index = 0;
    ConfigManager::Trace(wxString::Format("SetPlaylist items=%lu",
                                          static_cast<unsigned long>(m_items.size())));
}

void SlideshowController::SetPhotoDelaySeconds(int seconds)
{
    m_photoDelaySeconds = seconds < 1 ? 1 : seconds;
}

void SlideshowController::SetVideoLengthSeconds(int seconds)
{
    m_videoLengthSeconds = seconds < 0 ? 0 : seconds;
}

void SlideshowController::SetTransitionType(TransitionType type)
{
    m_transitionType = type;
}

void SlideshowController::SetTransitionDurationMs(int milliseconds)
{
    if (milliseconds < 100)
        milliseconds = 100;
    else if (milliseconds > 5000)
        milliseconds = 5000;
    m_transitionDurationMs = milliseconds;
}

void SlideshowController::SetPhotoSizing(PhotoSizing sizing)
{
    m_photoSizing = sizing;
    if (m_photoPanel)
        m_photoPanel->SetSizing(sizing);
}

void SlideshowController::SetRandomVideoStart(bool enabled)
{
    m_randomVideoStart = enabled;
}

void SlideshowController::SetRandomStartItem(bool enabled)
{
    m_randomStartItem = enabled;
}

void SlideshowController::SetMuteVideos(bool enabled)
{
    m_muteVideos = enabled;
}

void SlideshowController::SetLoopVideo(bool loop)
{
    m_loopVideo = loop;
}

void SlideshowController::StartTimer(int milliseconds, bool oneShot)
{
    if (!m_timer)
    {
        ConfigManager::Trace("StartTimer: no timer available");
        return;
    }

    const bool ok = m_timer->Start(milliseconds, oneShot);
    if (!ok)
    {
        ConfigManager::Trace(wxString::Format("StartTimer(%d) FAILED", milliseconds));
    }
}

void SlideshowController::StopTimer()
{
    if (m_timer)
        m_timer->Stop();
}

void SlideshowController::Start()
{
    if (m_items.empty())
    {
        ConfigManager::Trace("Controller::Start EMPTY playlist");
        return;
    }

    // Optionally start at a random item so the screensaver doesn't always open
    // with the same file. With "random start item" disabled, begin at index 0.
    m_index = (m_randomStartItem && m_items.size() > 1)
        ? static_cast<size_t>(RandomUInt64() % m_items.size())
        : 0;

    ConfigManager::Trace(wxString::Format(
        "Controller::Start items=%lu randomIndex=%lu randomStart=%s",
        static_cast<unsigned long>(m_items.size()),
        static_cast<unsigned long>(m_index),
        wxString(m_randomStartItem ? "true" : "false")));
    ShowCurrent();
}

void SlideshowController::Stop()
{
    StopTimer();
    m_state = State::Stopped;
    m_transitionToSource = wxImage();
    ConfigManager::Trace("Controller::Stop");
    if (m_mediaCtrl)
    {
        try { m_mediaCtrl->Stop(); } catch (...) { }
        m_mediaCtrl->Hide();
    }
}

void SlideshowController::Next()
{
    Advance();
}

void SlideshowController::ShowCurrent()
{
    StopTimer();

    if (m_items.empty())
    {
        m_state = State::Stopped;
        return;
    }

    ConfigManager::Trace("ShowCurrent idx=" +
                         wxString::Format("%lu", static_cast<unsigned long>(m_index)) +
                         " type=" +
                         (m_items[m_index].type == MediaType::Photo ? "photo" : "video") +
                         " path=" + m_items[m_index].path);

    if (m_items[m_index].type == MediaType::Photo)
        ShowPhoto();
    else
        ShowVideo();
}

void SlideshowController::ShowPhoto()
{
    // Leaving a video: stop the media control. When the video length cap
    // fires the control would otherwise keep playing (audio) while hidden.
    if (m_mediaCtrl &&
        (m_state == State::VideoLoading || m_state == State::VideoPlaying))
    {
        try { m_mediaCtrl->Stop(); } catch (...) { }
    }
    // Hide it before laying out the photo panel, so the panel gets the full
    // frame size (otherwise both share the vertical sizer for a moment).
    if (m_mediaCtrl)
        m_mediaCtrl->Hide();

    bool shown = true;
    if (m_photoPanel)
    {
        m_photoPanel->Show();
        // Lay the panel out first so the image is scaled to its real size, not
        // the stale size it had while hidden (which would look stretched).
        LayoutParent();
        shown = m_photoPanel->SetImage(m_items[m_index].path);
    }

    ConfigManager::Trace(wxString("ShowPhoto SetImage=") + (shown ? "ok" : "FAILED"));

    if (!shown)
    {
        // Unreadable/corrupt image: skip it quickly instead of sitting on a
        // black frame for the full photo delay.
        m_state = State::PendingSkip;
        StartTimer(kSkipDelayMs);
        return;
    }

    EnterPhotoShowing();
}

void SlideshowController::EnterPhotoShowing()
{
    if (m_mediaCtrl)
        m_mediaCtrl->Hide();

    LayoutParent();

    m_state = State::PhotoDelay;
    const int delayMs = m_photoDelaySeconds * 1000;
    ConfigManager::Trace(wxString::Format("EnterPhotoShowing state=%s delayMs=%d",
                                          StateName(static_cast<int>(m_state)), delayMs));
    StartTimer(delayMs);
}

void SlideshowController::ShowVideo()
{
    if (m_photoPanel)
        m_photoPanel->Hide();

    if (m_mediaCtrl)
    {
        // Stop a previously playing video before loading the next one.
        if (m_state == State::VideoLoading || m_state == State::VideoPlaying)
        {
            try { m_mediaCtrl->Stop(); } catch (...) { }
        }

        m_mediaCtrl->Show();
        LayoutParent();

        // Apply the mute setting before Load(): the WMP10 backend may start
        // the stream briefly while opening it, before wxEVT_MEDIA_LOADED.
        if (m_muteVideos)
        {
            try { m_mediaCtrl->SetVolume(0.0); } catch (...) { }
        }

        m_state = State::VideoLoading;

        bool loaded = false;
        try
        {
            loaded = m_mediaCtrl->Load(m_items[m_index].path);
        }
        catch (...)
        {
            loaded = false;
        }

        ConfigManager::Trace(wxString("ShowVideo Load=") + (loaded ? "ok" : "FAILED") +
                             " path=" + m_items[m_index].path);

        if (!loaded)
        {
            // Could not load this video; skip to the next item shortly.
            m_state = State::PendingSkip;
            StartTimer(kSkipDelayMs);
        }
        else if (m_state == State::VideoLoading)
        {
            // Some backends accept Load() but never deliver wxEVT_MEDIA_LOADED
            // (e.g. unsupported codecs); don't hang on them. (If LOADED fired
            // synchronously during Load() we're already VideoPlaying.)
            StartTimer(kVideoLoadTimeoutMs);
        }
    }
    else
    {
        // No media control available (photo-only preview): skip videos.
        ConfigManager::Trace("ShowVideo skipped: no media control");
        m_state = State::PendingSkip;
        StartTimer(kSkipDelayMs);
    }
}

void SlideshowController::Advance()
{
    if (m_items.empty())
        return;

    StopTimer();

    const size_t nextIndex = (m_index + 1) % m_items.size();
    const bool fromPhoto = m_items[m_index].type == MediaType::Photo;
    const bool toPhoto = m_items[nextIndex].type == MediaType::Photo;

    TransitionType type = m_transitionType;
    if (type == TransitionType::Random)
    {
        // "Random" resolves to a concrete animated transition on each advance.
        type = (RandomUInt64() & 1) ? TransitionType::Slide : TransitionType::Fade;
    }

    ConfigManager::Trace(wxString::Format("Advance from=%lu next=%lu type=%d",
                                          static_cast<unsigned long>(m_index),
                                          static_cast<unsigned long>(nextIndex),
                                          static_cast<int>(type)));

    if (fromPhoto && toPhoto && type != TransitionType::None &&
        nextIndex != m_index && m_photoPanel)
    {
        BeginTransition(nextIndex, type);
    }
    else
    {
        m_index = nextIndex;
        ShowCurrent();
    }
}

void SlideshowController::BeginTransition(size_t targetIndex, TransitionType type)
{
    ConfigManager::Trace("BeginTransition start");

    m_activeTransition = type;
    m_transitionTargetIndex = targetIndex;
    m_transitionElapsedMs = 0;
    m_transitionClock.Start();

    m_transitionFrom = m_photoPanel->GetBitmap();
    m_transitionToSource = m_photoPanel->LoadImage(m_items[targetIndex].path);
    m_transitionTo = m_photoPanel->MakeScaledBitmap(m_transitionToSource);

    if (!m_transitionFrom.IsOk() || !m_transitionTo.IsOk())
    {
        ConfigManager::Trace("BeginTransition missing bitmap; instant switch");
        m_transitionToSource = wxImage();
        // Could not prepare either bitmap; fall back to an instant switch.
        m_index = targetIndex;
        ShowCurrent();
        return;
    }

    m_state = State::Transition;
    ConfigManager::Trace("BeginTransition calling SetTransition t=0");
    m_photoPanel->SetTransition(m_transitionFrom, m_transitionTo, type, 0.0);
    ConfigManager::Trace("BeginTransition timer start");
    StartTimer(kTransitionTickMs);
}

void SlideshowController::OnTransitionTick()
{
    // Drive progress from the monotonic clock rather than accumulating fixed
    // ticks, so a delayed timer frame can't make the animation drift or skip.
    const long elapsed = m_transitionClock.Time();
    m_transitionElapsedMs = static_cast<int>(elapsed);
    const double t = static_cast<double>(elapsed) /
                     static_cast<double>(m_transitionDurationMs);

    if (t >= 1.0)
    {
        ConfigManager::Trace("Transition done");
        m_index = m_transitionTargetIndex;
        if (m_photoPanel)
        {
            // Re-scale the retained target source at the current size: exact
            // and avoids a stale-size bitmap from the transition start.
            if (m_transitionToSource.IsOk())
                m_photoPanel->SetImage(std::move(m_transitionToSource));
            else
                m_photoPanel->SetBitmap(m_transitionTo);
        }
        m_transitionToSource = wxImage();
        EnterPhotoShowing();
    }
    else
    {
        // Log only a few progress lines, not every 25 ms animation frame.
        if ((elapsed / kTransitionTickMs) % 10 == 0)
        {
            ConfigManager::Trace(wxString::Format("Transition tick permille=%d",
                                                  static_cast<int>(t * 1000.0)));
        }
        if (m_photoPanel)
            m_photoPanel->SetTransition(m_transitionFrom, m_transitionTo, m_activeTransition, t);
        StartTimer(kTransitionTickMs);
    }
}

void SlideshowController::LayoutParent()
{
    wxWindow* parent = nullptr;
    if (m_photoPanel && m_photoPanel->GetParent())
        parent = m_photoPanel->GetParent();
    else if (m_mediaCtrl && m_mediaCtrl->GetParent())
        parent = m_mediaCtrl->GetParent();

    if (parent)
        parent->Layout();
}

void SlideshowController::OnTimerTick()
{
    switch (m_state)
    {
    case State::PhotoDelay:  Advance();         break; // photo shown long enough
    case State::Transition:  OnTransitionTick(); break; // animation frame
    case State::VideoLoading:
        ConfigManager::Trace("Video load watchdog fired; skipping");
        Advance();
        break; // video load watchdog fired
    case State::VideoPlaying: Advance();        break; // length cap reached
    case State::PendingSkip: Advance();         break; // skip failed media
    case State::Stopped:                        break;
    }
}

void SlideshowController::OnMediaLoaded(wxMediaEvent&)
{
    ConfigManager::Trace(wxString("OnMediaLoaded state=") +
                         StateName(static_cast<int>(m_state)));

    if (m_state != State::VideoLoading)
    {
        // Late/duplicate event from a previous video: don't disturb the
        // current item (e.g. stop the photo timer or start playback).
        ConfigManager::Trace("OnMediaLoaded ignored (not VideoLoading)");
        return;
    }

    StopTimer(); // cancel the video load watchdog

    if (!m_mediaCtrl)
    {
        m_state = State::PendingSkip;
        StartTimer(kSkipDelayMs);
        return;
    }

    try
    {
        const wxFileOffset len = m_mediaCtrl->Length();
        ConfigManager::Trace(wxString::Format("Video loaded durationMs=%ld randomStart=%s",
                                              static_cast<long>(len),
                                              wxString(m_randomVideoStart ? "true" : "false")));

        if (m_randomVideoStart && len > 1)
        {
            const wxFileOffset target = static_cast<wxFileOffset>(
                RandomUInt64() % static_cast<std::uint64_t>(len));
            const wxFileOffset pos = m_mediaCtrl->Seek(target);
            ConfigManager::Trace(wxString::Format("Video seek targetMs=%ld resultMs=%ld",
                                                  static_cast<long>(target),
                                                  static_cast<long>(pos)));
        }

        if (m_muteVideos)
        {
            bool muted = false;
            try { muted = m_mediaCtrl->SetVolume(0.0); } catch (...) { }
            ConfigManager::Trace(wxString("Video mute=") + (muted ? "ok" : "FAILED"));
        }

        const bool playing = m_mediaCtrl->Play();
        ConfigManager::Trace(wxString("Video Play=") + (playing ? "ok" : "FAILED"));
        if (!playing)
        {
            m_state = State::PendingSkip;
            StartTimer(kSkipDelayMs);
            return;
        }
    }
    catch (...)
    {
        ConfigManager::Trace("OnMediaLoaded exception; skipping");
        // Backend misbehaved; skip to the next item instead of hanging.
        m_state = State::PendingSkip;
        StartTimer(kSkipDelayMs);
        return;
    }

    m_state = State::VideoPlaying;
    if (m_videoLengthSeconds > 0)
        StartTimer(m_videoLengthSeconds * 1000);
}

void SlideshowController::OnMediaFinished(wxMediaEvent&)
{
    ConfigManager::Trace(wxString("OnMediaFinished state=") +
                         StateName(static_cast<int>(m_state)));
    if (m_items.empty())
        return;

    if (m_state != State::VideoPlaying)
    {
        // Some backends emit a stop/finished event while opening a file or
        // right after we moved on; only a real end of playback should advance.
        ConfigManager::Trace("OnMediaFinished ignored (not VideoPlaying)");
        return;
    }

    if (m_loopVideo && m_items[m_index].type == MediaType::Video && m_mediaCtrl)
    {
        try
        {
            m_mediaCtrl->Seek(0);
            m_mediaCtrl->Play();
        }
        catch (...)
        {
            Advance();
            return;
        }

        if (m_videoLengthSeconds > 0)
        {
            m_state = State::VideoPlaying;
            StartTimer(m_videoLengthSeconds * 1000);
        }
    }
    else
    {
        Advance();
    }
}

} // namespace VideoSaver
