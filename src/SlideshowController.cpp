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
    const int kTransitionDurationMs = 700; // total transition time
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
}

SlideshowController::SlideshowController(PhotoPanel* photoPanel, wxMediaCtrl* mediaCtrl,
                                         wxTimer* timer)
    : m_photoPanel(photoPanel),
      m_mediaCtrl(mediaCtrl),
      m_timer(timer)
{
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

void SlideshowController::SetRandomVideoStart(bool enabled)
{
    m_randomVideoStart = enabled;
}

void SlideshowController::SetLoopVideo(bool loop)
{
    m_loopVideo = loop;
}

void SlideshowController::StartTimer(int milliseconds, bool oneShot)
{
    if (m_timer)
        m_timer->Start(milliseconds, oneShot);
}

void SlideshowController::StopTimer()
{
    if (m_timer)
        m_timer->Stop();
}

void SlideshowController::Start()
{
    if (m_items.empty())
        return;

    // Start at a random item so it doesn't always open with the same file.
    m_index = (m_items.size() > 1)
        ? static_cast<size_t>(RandomUInt64() % m_items.size())
        : 0;

    ShowCurrent();
}

void SlideshowController::Stop()
{
    StopTimer();
    m_state = State::Stopped;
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

    if (m_items[m_index].type == MediaType::Photo)
        ShowPhoto();
    else
        ShowVideo();
}

void SlideshowController::ShowPhoto()
{
    bool shown = true;
    if (m_photoPanel)
    {
        m_photoPanel->Show();
        shown = m_photoPanel->SetImage(m_items[m_index].path);
    }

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
    StartTimer(m_photoDelaySeconds * 1000);
}

void SlideshowController::ShowVideo()
{
    if (m_photoPanel)
        m_photoPanel->Hide();

    if (m_mediaCtrl)
    {
        m_mediaCtrl->Show();
        LayoutParent();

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

        if (!loaded)
        {
            // Could not load this video; skip to the next item shortly.
            m_state = State::PendingSkip;
            StartTimer(kSkipDelayMs);
        }
        else
        {
            // Some backends accept Load() but never deliver wxEVT_MEDIA_LOADED
            // (e.g. unsupported codecs); don't hang on them.
            StartTimer(kVideoLoadTimeoutMs);
        }
    }
    else
    {
        // No media control available (photo-only preview): skip videos.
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
    m_activeTransition = type;
    m_transitionTargetIndex = targetIndex;
    m_transitionElapsedMs = 0;

    m_transitionFrom = m_photoPanel->GetBitmap();
    m_transitionTo = m_photoPanel->MakeCoverBitmap(m_items[targetIndex].path);

    if (!m_transitionFrom.IsOk() || !m_transitionTo.IsOk())
    {
        // Could not prepare either bitmap; fall back to an instant switch.
        m_index = targetIndex;
        ShowCurrent();
        return;
    }

    m_state = State::Transition;
    m_photoPanel->SetTransition(m_transitionFrom, m_transitionTo, type, 0.0);
    StartTimer(kTransitionTickMs);
}

void SlideshowController::OnTransitionTick()
{
    m_transitionElapsedMs += kTransitionTickMs;
    const double t = static_cast<double>(m_transitionElapsedMs) / kTransitionDurationMs;

    if (t >= 1.0)
    {
        m_index = m_transitionTargetIndex;
        if (m_photoPanel)
            m_photoPanel->SetBitmap(m_transitionTo);
        EnterPhotoShowing();
    }
    else
    {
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
    case State::VideoLoading: Advance();        break; // video load watchdog fired
    case State::VideoPlaying: Advance();        break; // length cap reached
    case State::PendingSkip: Advance();         break; // skip failed media
    case State::Stopped:                        break;
    }
}

void SlideshowController::OnMediaLoaded(wxMediaEvent&)
{
    StopTimer(); // cancel the video load watchdog

    if (m_mediaCtrl)
    {
        try
        {
            if (m_randomVideoStart)
            {
                const wxFileOffset len = m_mediaCtrl->Length();
                if (len > 1)
                {
                    m_mediaCtrl->Seek(static_cast<wxFileOffset>(
                        RandomUInt64() % static_cast<std::uint64_t>(len)));
                }
            }
            m_mediaCtrl->Play();
        }
        catch (...)
        {
            // Backend misbehaved; skip to the next item instead of hanging.
            m_state = State::PendingSkip;
            StartTimer(kSkipDelayMs);
            return;
        }
    }

    m_state = State::VideoPlaying;
    if (m_videoLengthSeconds > 0)
        StartTimer(m_videoLengthSeconds * 1000);
}

void SlideshowController::OnMediaFinished(wxMediaEvent&)
{
    if (m_items.empty())
        return;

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
