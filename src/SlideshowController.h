#ifndef VIDEOSAVER_SLIDESHOWCONTROLLER_H
#define VIDEOSAVER_SLIDESHOWCONTROLLER_H

#include <wx/bitmap.h>
#include <wx/event.h>
#include <wx/timer.h>

#include <vector>

#include "Config.h"
#include "MediaScanner.h"

class wxMediaCtrl;
class wxMediaEvent;
class wxWindow;

namespace VideoSaver
{

class PhotoPanel;

// Drives a playlist of photos and videos on a single display: photos advance
// on a timer (with an optional transition), videos play via wxMediaCtrl and
// advance on completion (or after a configurable length cap).
class SlideshowController : public wxEvtHandler
{
public:
    // Either pointer may be null (e.g. a photo-only preview passes a null
    // mediaCtrl), and the controller degrades gracefully.
    SlideshowController(PhotoPanel* photoPanel, wxMediaCtrl* mediaCtrl);

    void SetPlaylist(std::vector<MediaItem> items);
    void SetPhotoDelaySeconds(int seconds);
    void SetVideoLengthSeconds(int seconds);   // 0 = play full video
    void SetTransitionType(TransitionType type);
    void SetRandomVideoStart(bool enabled);
    void SetLoopVideo(bool loop);

    // Begin playback from the first item.
    void Start();

    // Stop playback and timers.
    void Stop();

    // Advance to the next item (wraps around).
    void Next();

private:
    enum class State { Stopped, PhotoDelay, Transition, VideoPlaying, PendingSkip };

    void ShowCurrent();
    void ShowPhoto();
    void ShowVideo();
    void EnterPhotoShowing();
    void Advance();
    void BeginTransition(size_t targetIndex, TransitionType type);
    void OnTransitionTick();
    void LayoutParent();

    void OnTimer(wxTimerEvent& event);
    void OnMediaLoaded(wxMediaEvent& event);
    void OnMediaFinished(wxMediaEvent& event);

    PhotoPanel*  m_photoPanel;
    wxMediaCtrl* m_mediaCtrl;

    std::vector<MediaItem> m_items;
    size_t m_index = 0;

    int  m_photoDelaySeconds = 5;
    int  m_videoLengthSeconds = 0;
    bool m_randomVideoStart = false;
    bool m_loopVideo = false;
    TransitionType m_transitionType = TransitionType::None;

    State m_state = State::Stopped;

    // Transition state.
    wxBitmap m_transitionFrom;
    wxBitmap m_transitionTo;
    size_t   m_transitionTargetIndex = 0;
    int      m_transitionElapsedMs = 0;
    TransitionType m_activeTransition = TransitionType::None;

    wxTimer m_timer;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SLIDESHOWCONTROLLER_H
