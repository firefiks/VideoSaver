#ifndef VIDEOSAVER_SCREENSAVERFRAME_H
#define VIDEOSAVER_SCREENSAVERFRAME_H

#include <wx/event.h>
#include <wx/frame.h>
#include <wx/gdicmn.h>
#include <wx/stopwatch.h>

#include <memory>
#include <vector>

#include "Config.h"
#include "MediaScanner.h"

namespace VideoSaver
{

class SlideshowView;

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

    // Set the playlist and (once the window is sized) start playback. Used by
    // the async /s scan to fill an initially empty view.
    void SetPlaylist(std::vector<MediaItem> items);

private:
    void OnMouse(wxMouseEvent& event);
    void OnKey(wxKeyEvent& event);
    void OnClose(wxCloseEvent& event);
    void OnSize(wxSizeEvent& event);

    // Start the slideshow once the frame/panel have a real non-zero size.
    void StartPlayback();

    // Bind all "exit the screensaver" input events on a source to `frame`.
    static void BindExitEvents(wxEvtHandler* source, ScreensaverFrame* frame);

    std::unique_ptr<SlideshowView> m_view;

    // Mouse-exit filtering: showing a window under the cursor can generate a
    // synthetic motion event, so motion is ignored for a short grace period
    // and must move more than a few pixels from the baseline afterwards.
    wxStopWatch  m_clock;
    wxPoint      m_mouseBaseline;

    bool m_started = false;     // slideshow has begun (StartPlayback ran)
    int  m_startAttempts = 0;   // bounds the size-wait retry loop

    wxDECLARE_NO_COPY_CLASS(ScreensaverFrame);
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SCREENSAVERFRAME_H
