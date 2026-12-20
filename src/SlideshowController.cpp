#include "SlideshowController.h"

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

    wxString MediaPath(const MediaItem& item)
    {
        return wxString::FromUTF8(item.path);
    }
}

SlideshowController::SlideshowController(PhotoPanel* photoPanel, wxWindow* mediaWindow,
                                         IVideoPlayer* video, wxTimer* timer)
    : m_photoPanel(photoPanel),
      m_mediaWindow(mediaWindow),
      m_video(video),
      m_timer(timer)
{
    ConfigManager::Trace(wxString("Controller ctor photoPanel=") +
                         (photoPanel ? "yes" : "no") + " mediaWindow=" +
                         (mediaWindow ? "yes" : "no") + " video=" +
                         (video ? "yes" : "no") + " timer=" +
                         (timer ? "yes" : "no"));

    if (m_video)
    {
        m_video->SetOnLoaded([this] { OnMediaLoaded(); });
        m_video->SetOnFinished([this] { OnMediaFinished(); });
    }
}

SlideshowController::~SlideshowController()
{
    // Clear the callbacks so a late media event can't call into a destroyed
    // controller. The video player outlives the controller.
    if (m_video)
    {
        m_video->SetOnLoaded(IVideoPlayer::Callback());
        m_video->SetOnFinished(IVideoPlayer::Callback());
    }
}

void SlideshowController::SetPlaylist(std::vector<MediaItem> items)
{
    m_playlist.SetItems(std::move(items));
    ConfigManager::Trace(wxString::Format("SetPlaylist items=%lu",
                                          static_cast<unsigned long>(m_playlist.Size())));
}

void SlideshowController::SetShuffle(bool enabled)
{
    m_playlist.SetShuffle(enabled);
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
    m_playlist.SetRandomStart(enabled);
}

void SlideshowController::SetMuteVideos(bool enabled)
{
    m_muteVideos = enabled;
}

void SlideshowController::SetLoopVideo(bool loop)
{
    m_loopVideo = loop;
}

void SlideshowController::SetPreloadRequester(std::function<void(const std::string&)> requester)
{
    m_preloadRequester = std::move(requester);
}

void SlideshowController::OnPreloadReady(const std::string& path, wxImage source, wxBitmap bitmap)
{
    if (path != m_preloadPath)
        return; // stale result for a different item

    m_preloadSource = std::move(source);
    m_preloadBitmap = bitmap;
    m_preloadReady = bitmap.IsOk();
}

void SlideshowController::RequestPreload()
{
    m_preloadPath.clear();
    m_preloadReady = false;
    m_preloadSource = wxImage();
    m_preloadBitmap = wxBitmap();

    if (m_transitionType == TransitionType::None || m_playlist.Size() <= 1)
        return;

    const MediaItem& next = m_playlist.PeekNext();
    if (next.type != MediaType::Photo)
        return;

    m_preloadPath = next.path;
    if (m_preloadRequester)
        m_preloadRequester(next.path);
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
    if (m_playlist.Empty())
    {
        ConfigManager::Trace("Controller::Start EMPTY playlist");
        return;
    }

    m_playlist.Reset();

    ConfigManager::Trace(wxString::Format(
        "Controller::Start items=%lu position=%lu",
        static_cast<unsigned long>(m_playlist.Size()),
        static_cast<unsigned long>(m_playlist.Position())));
    ShowCurrent();
}

void SlideshowController::Stop()
{
    StopTimer();
    m_state = State::Stopped;
    m_transitionToSource = wxImage();
    m_preloadReady = false;
    m_preloadPath.clear();
    m_preloadSource = wxImage();
    m_preloadBitmap = wxBitmap();
    ConfigManager::Trace("Controller::Stop");
    if (m_video)
        m_video->Stop();
    if (m_mediaWindow)
        m_mediaWindow->Hide();
}

void SlideshowController::Next()
{
    Advance();
}

void SlideshowController::ShowCurrent()
{
    StopTimer();

    if (m_playlist.Empty())
    {
        m_state = State::Stopped;
        return;
    }

    const MediaItem& item = m_playlist.Current();
    ConfigManager::Trace("ShowCurrent pos=" +
                         wxString::Format("%lu", static_cast<unsigned long>(m_playlist.Position())) +
                         " type=" +
                         (item.type == MediaType::Photo ? "photo" : "video") +
                         " path=" + MediaPath(item));

    if (item.type == MediaType::Photo)
        ShowPhoto();
    else
        ShowVideo();
}

void SlideshowController::ShowPhoto()
{
    // Leaving a video: stop the media control. When the video length cap
    // fires the control would otherwise keep playing (audio) while hidden.
    if (m_video && (m_state == State::VideoLoading || m_state == State::VideoPlaying))
        m_video->Stop();
    // Hide it before laying out the photo panel, so the panel gets the full
    // frame size (otherwise both share the vertical sizer for a moment).
    if (m_mediaWindow)
        m_mediaWindow->Hide();

    bool shown = true;
    if (m_photoPanel)
    {
        m_photoPanel->Show();
        // Lay the panel out first so the image is scaled to its real size, not
        // the stale size it had while hidden (which would look stretched).
        LayoutParent();
        shown = m_photoPanel->SetImage(MediaPath(m_playlist.Current()));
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
    if (m_mediaWindow)
        m_mediaWindow->Hide();

    LayoutParent();

    m_state = State::PhotoDelay;
    const int delayMs = m_photoDelaySeconds * 1000;
    ConfigManager::Trace(wxString::Format("EnterPhotoShowing state=%s delayMs=%d",
                                          StateName(static_cast<int>(m_state)), delayMs));

    // Decode the next photo in the background while this one is shown.
    RequestPreload();

    StartTimer(delayMs);
}

void SlideshowController::ShowVideo()
{
    if (m_photoPanel)
        m_photoPanel->Hide();

    if (m_video && m_mediaWindow)
    {
        // Stop a previously playing video before loading the next one.
        if (m_state == State::VideoLoading || m_state == State::VideoPlaying)
            m_video->Stop();

        m_mediaWindow->Show();
        LayoutParent();

        // Apply the mute setting before Load(): the WMP10 backend may start
        // the stream briefly while opening it, before the loaded notification.
        if (m_muteVideos)
            m_video->SetVolume(0.0);

        m_state = State::VideoLoading;

        const std::string path = m_playlist.Current().path;
        bool loaded = m_video->Load(path);

        ConfigManager::Trace(wxString("ShowVideo Load=") + (loaded ? "ok" : "FAILED") +
                             " path=" + wxString::FromUTF8(path));

        if (!loaded)
        {
            // Could not load this video; skip to the next item shortly.
            m_state = State::PendingSkip;
            StartTimer(kSkipDelayMs);
        }
        else if (m_state == State::VideoLoading)
        {
            // Some backends accept Load() but never deliver the loaded
            // notification (e.g. unsupported codecs); don't hang on them. (If
            // LOADED fired synchronously during Load() we're already
            // VideoPlaying.)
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
    if (m_playlist.Empty())
        return;

    StopTimer();

    const MediaItem& current = m_playlist.Current();
    const MediaItem& next = m_playlist.PeekNext();
    const bool fromPhoto = current.type == MediaType::Photo;
    const bool toPhoto = next.type == MediaType::Photo;

    TransitionType type = m_transitionType;
    if (type == TransitionType::Random)
    {
        // "Random" resolves to a concrete animated transition on each advance.
        type = (RandomUInt64() & 1) ? TransitionType::Slide : TransitionType::Fade;
    }

    ConfigManager::Trace(wxString::Format("Advance from=%lu next=%lu type=%d",
                                          static_cast<unsigned long>(m_playlist.Position()),
                                          static_cast<unsigned long>((m_playlist.Position() + 1) % m_playlist.Size()),
                                          static_cast<int>(type)));

    if (fromPhoto && toPhoto && type != TransitionType::None &&
        m_playlist.Size() > 1 && m_photoPanel)
    {
        m_playlist.Advance();
        BeginTransition(next, type);
    }
    else
    {
        m_playlist.Advance();
        ShowCurrent();
    }
}

void SlideshowController::BeginTransition(const MediaItem& target, TransitionType type)
{
    ConfigManager::Trace("BeginTransition start");

    const wxBitmap from = m_photoPanel->GetBitmap();

    wxImage targetSource;
    wxBitmap to;
    const bool usedPreload = m_preloadReady && m_preloadPath == target.path &&
                             m_preloadBitmap.IsOk();
    if (usedPreload)
    {
        to = m_preloadBitmap;
        targetSource = std::move(m_preloadSource);
    }
    else
    {
        targetSource = m_photoPanel->LoadImage(MediaPath(target));
        to = m_photoPanel->MakeScaledBitmap(targetSource);
    }

    // Consume the preload state regardless of the outcome.
    m_preloadReady = false;
    m_preloadPath.clear();
    m_preloadSource = wxImage();
    m_preloadBitmap = wxBitmap();

    if (!from.IsOk() || !to.IsOk())
    {
        ConfigManager::Trace("BeginTransition missing bitmap; instant switch");
        // Could not prepare either bitmap; fall back to an instant switch.
        ShowCurrent();
        return;
    }

    m_transitionToSource = std::move(targetSource);
    m_transitionElapsedMs = 0;
    m_transitionClock.Start();
    m_state = State::Transition;

    m_photoPanel->BeginTransition(type, from, to);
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
        if (m_photoPanel)
        {
            // Re-scale the retained target source at the current size: exact
            // and avoids a stale-size bitmap from the transition start.
            if (m_transitionToSource.IsOk())
                m_photoPanel->SetImage(std::move(m_transitionToSource));
            else
                m_photoPanel->EndTransition();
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
            m_photoPanel->StepTransition(t);
        StartTimer(kTransitionTickMs);
    }
}

void SlideshowController::LayoutParent()
{
    wxWindow* parent = nullptr;
    if (m_photoPanel && m_photoPanel->GetParent())
        parent = m_photoPanel->GetParent();
    else if (m_mediaWindow && m_mediaWindow->GetParent())
        parent = m_mediaWindow->GetParent();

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

void SlideshowController::OnMediaLoaded()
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

    if (!m_video)
    {
        m_state = State::PendingSkip;
        StartTimer(kSkipDelayMs);
        return;
    }

    try
    {
        const std::int64_t len = m_video->Length();
        ConfigManager::Trace(wxString::Format("Video loaded durationMs=%ld randomStart=%s",
                                              static_cast<long>(len),
                                              wxString(m_randomVideoStart ? "true" : "false")));

        if (m_randomVideoStart && len > 1)
        {
            const std::int64_t target = static_cast<std::int64_t>(
                RandomUInt64() % static_cast<std::uint64_t>(len));
            const std::int64_t pos = m_video->Seek(target);
            ConfigManager::Trace(wxString::Format("Video seek targetMs=%ld resultMs=%ld",
                                                  static_cast<long>(target),
                                                  static_cast<long>(pos)));
        }

        if (m_muteVideos)
            m_video->SetVolume(0.0);

        const bool playing = m_video->Play();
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

void SlideshowController::OnMediaFinished()
{
    ConfigManager::Trace(wxString("OnMediaFinished state=") +
                         StateName(static_cast<int>(m_state)));
    if (m_playlist.Empty())
        return;

    if (m_state != State::VideoPlaying)
    {
        // Some backends emit a stop/finished event while opening a file or
        // right after we moved on; only a real end of playback should advance.
        ConfigManager::Trace("OnMediaFinished ignored (not VideoPlaying)");
        return;
    }

    if (m_loopVideo && m_playlist.Current().type == MediaType::Video && m_video)
    {
        try
        {
            m_video->Seek(0);
            m_video->Play();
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
