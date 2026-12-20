#ifndef VIDEOSAVER_SLIDESHOWCONTROLLER_H
#define VIDEOSAVER_SLIDESHOWCONTROLLER_H

#include <wx/bitmap.h>
#include <wx/event.h>
#include <wx/image.h>
#include <wx/stopwatch.h>

#include <functional>
#include <string>
#include <vector>

#include "Config.h"
#include "MediaItem.h"
#include "Playlist.h"
#include "VideoPlayer.h"

class wxTimer;
class wxWindow;

namespace VideoSaver
{

class PhotoPanel;

// Conducts a playlist of photos and videos on a single display. It owns the
// item state machine and animation timing, delegates ordering to Playlist, and
// drives video through IVideoPlayer (never touching wxMediaCtrl directly).
//
// The timer is owned by the window (frame), not by this handler: wxTimer
// delivers its event to its owner, and a handler bound on the wxTimer object
// itself never runs (this caused the slideshow to freeze on the first photo).
class SlideshowController : public wxEvtHandler
{
public:
    // mediaWindow (for show/hide/layout), video, and timer may be null in
    // degenerate cases (e.g. a photo-only preview); the controller degrades.
    SlideshowController(PhotoPanel* photoPanel, wxWindow* mediaWindow,
                        IVideoPlayer* video, wxTimer* timer);
    ~SlideshowController() override;

    void SetPlaylist(std::vector<MediaItem> items);
    void SetShuffle(bool enabled);
    void SetPhotoDelaySeconds(int seconds);
    void SetVideoLengthSeconds(int seconds);   // 0 = play full video
    void SetTransitionType(TransitionType type);
    void SetTransitionDurationMs(int milliseconds);
    void SetPhotoSizing(PhotoSizing sizing);
    void SetRandomVideoStart(bool enabled);
    void SetRandomStartItem(bool enabled);
    void SetMuteVideos(bool enabled);
    void SetLoopVideo(bool loop);

    // Photo preload: the owner wires a requester (runs decode+scale on a
    // worker) and delivers the result back via OnPreloadReady.
    void SetPreloadRequester(std::function<void(const std::string& path)> requester);
    void OnPreloadReady(const std::string& path, wxImage source, wxBitmap bitmap);

    // Begin playback (from a random item when enabled).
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
    void BeginTransition(const MediaItem& target, TransitionType type);
    void OnTransitionTick();
    void RequestPreload();
    void LayoutParent();
    void OnMediaLoaded();
    void OnMediaFinished();

    void StartTimer(int milliseconds, bool oneShot = true);
    void StopTimer();

    PhotoPanel*   m_photoPanel;
    wxWindow*     m_mediaWindow; // video surface (show/hide/layout only)
    IVideoPlayer* m_video;       // media backend
    wxTimer*      m_timer;

    Playlist m_playlist;

    int  m_photoDelaySeconds = 5;
    int  m_videoLengthSeconds = 0;
    int  m_transitionDurationMs = 700;
    bool m_randomVideoStart = false;
    bool m_muteVideos = false;
    bool m_loopVideo = false;
    TransitionType m_transitionType = TransitionType::None;
    PhotoSizing m_photoSizing = PhotoSizing::Fill;

    State m_state = State::Stopped;

    // Transition state.
    wxImage  m_transitionToSource; // decoded target, reused for the final draw
    int      m_transitionElapsedMs = 0;
    wxStopWatch m_transitionClock; // monotonic, so a late tick doesn't drift

    // Photo preload state (next photo decoded/scaled on a worker thread).
    std::function<void(const std::string&)> m_preloadRequester;
    std::string m_preloadPath;
    wxImage     m_preloadSource;
    wxBitmap    m_preloadBitmap;
    bool        m_preloadReady = false;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SLIDESHOWCONTROLLER_H
