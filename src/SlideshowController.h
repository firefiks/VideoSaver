#ifndef VIDEOSAVER_SLIDESHOWCONTROLLER_H
#define VIDEOSAVER_SLIDESHOWCONTROLLER_H

#include <wx/bitmap.h>
#include <wx/event.h>
#include <wx/image.h>
#include <wx/stopwatch.h>

#include <vector>

#include "Config.h"
#include "MediaScanner.h"

class wxMediaCtrl;
class wxMediaEvent;
class wxTimer;
class wxWindow;

namespace VideoSaver
{

class PhotoPanel;

// Drives a playlist of photos and videos on a single display: photos advance
// on a timer (with an optional transition), videos play via wxMediaCtrl and
// advance on completion (or after a configurable length cap).
//
// The timer is owned by the window (frame), not by this handler: wxTimer
// delivers its event to its owner, and a handler bound on the wxTimer object
// itself never runs (this caused the slideshow to freeze on the first photo).
class SlideshowController : public wxEvtHandler
{
public:
    // mediaCtrl and timer may be null in degenerate cases (e.g. a photo-only
    // preview), and the controller degrades gracefully.
    SlideshowController(PhotoPanel* photoPanel, wxMediaCtrl* mediaCtrl,
                        wxTimer* timer);

    void SetPlaylist(std::vector<MediaItem> items);
    void SetPhotoDelaySeconds(int seconds);
    void SetVideoLengthSeconds(int seconds);   // 0 = play full video
    void SetTransitionType(TransitionType type);
    void SetTransitionDurationMs(int milliseconds);
    void SetPhotoSizing(PhotoSizing sizing);
    void SetRandomVideoStart(bool enabled);
    void SetRandomStartItem(bool enabled);
    void SetMuteVideos(bool enabled);
    void SetLoopVideo(bool loop);

    // Begin playback from a random item.
    void Start();

    // Stop playback and timers.
    void Stop();

    // Advance to the next item (wraps around).
    void Next();

    // Called by the owning window each time its wxTimer fires.
    void OnTimerTick();

private:
    enum class State
    {
        Stopped,
        PhotoDelay,
        Transition,
        VideoLoading,  // waiting for MEDIA_LOADED (with a watchdog timeout)
        VideoPlaying,
        PendingSkip
    };

    void ShowCurrent();
    void ShowPhoto();
    void ShowVideo();
    void EnterPhotoShowing();
    void Advance();
    void BeginTransition(size_t targetIndex, TransitionType type);
    void OnTransitionTick();
    void LayoutParent();

    void StartTimer(int milliseconds, bool oneShot = true);
    void StopTimer();

    void OnMediaLoaded(wxMediaEvent& event);
    void OnMediaFinished(wxMediaEvent& event);

    PhotoPanel*  m_photoPanel;
    wxMediaCtrl* m_mediaCtrl;
    wxTimer*     m_timer;

    std::vector<MediaItem> m_items;
    size_t m_index = 0;

    int  m_photoDelaySeconds = 5;
    int  m_videoLengthSeconds = 0;
    int  m_transitionDurationMs = 700;
    bool m_randomVideoStart = false;
    bool m_randomStartItem = true;
    bool m_muteVideos = false;
    bool m_loopVideo = false;
    TransitionType m_transitionType = TransitionType::None;
    PhotoSizing m_photoSizing = PhotoSizing::Fill;

    State m_state = State::Stopped;

    // Transition state.
    wxBitmap m_transitionFrom;
    wxBitmap m_transitionTo;
    wxImage  m_transitionToSource; // decoded target, reused for the final draw
    size_t   m_transitionTargetIndex = 0;
    int      m_transitionElapsedMs = 0;
    TransitionType m_activeTransition = TransitionType::None;
    wxStopWatch m_transitionClock; // monotonic, so a late tick doesn't drift
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SLIDESHOWCONTROLLER_H
