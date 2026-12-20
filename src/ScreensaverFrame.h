#ifndef VIDEOSAVER_SCREENSAVERFRAME_H
#define VIDEOSAVER_SCREENSAVERFRAME_H

#include <wx/event.h>
#include <wx/frame.h>
#include <wx/gdicmn.h>
#include <wx/stopwatch.h>
#include <wx/timer.h>

#include <memory>
#include <vector>

#include "Config.h"
#include "MediaScanner.h"
#include "VideoPlayer.h"

class wxMediaCtrl;

namespace VideoSaver
{

class PhotoPanel;
class SlideshowController;

// Create a wxMediaCtrl for the best available video backend on this platform.
// Returns nullptr if no backend could be created. On success `backendName`
// receives the backend name used (logged in trace.txt).
wxMediaCtrl* CreateMediaCtrl(wxWindow* parent, wxString& backendName);

// One borderless, always-on-top, fullscreen window for a single display.
// Exits the whole screensaver on any mouse movement, click, or key press.
class ScreensaverFrame : public wxFrame
{
public:
    ScreensaverFrame(const wxRect& screenRect, const Config& config,
                     std::vector<MediaItem> items);
    ~ScreensaverFrame() override;

    // Close every open frame and exit the application.
    static void CloseAll();

private:
    void OnMouse(wxMouseEvent& event);
    void OnKey(wxKeyEvent& event);
    void OnClose(wxCloseEvent& event);
    void OnTimer(wxTimerEvent& event);
    void OnSize(wxSizeEvent& event);

    // Start the slideshow once the frame/panel have a real non-zero size.
    void StartPlayback();

    // Bind all "exit the screensaver" input events on a source to `frame`.
    static void BindExitEvents(wxEvtHandler* source, ScreensaverFrame* frame);

    PhotoPanel*  m_photoPanel;
    wxMediaCtrl* m_mediaCtrl;
    std::unique_ptr<IVideoPlayer> m_videoPlayer; // declared before m_controller
    wxTimer      m_timer;       // must outlive m_controller and be a window-owned timer
    std::unique_ptr<SlideshowController> m_controller;

    bool m_started = false;     // slideshow has begun (StartPlayback ran)
    int  m_startAttempts = 0;   // bounds the size-wait retry loop

    // Mouse-exit filtering: showing a window under the cursor can generate a
    // synthetic motion event, so motion is ignored for a short grace period
    // and must move more than a few pixels from the baseline afterwards.
    wxStopWatch  m_clock;
    wxPoint      m_mouseBaseline;

    wxDECLARE_NO_COPY_CLASS(ScreensaverFrame);
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SCREENSAVERFRAME_H
