#ifndef VIDEOSAVER_SCREENSAVERFRAME_H
#define VIDEOSAVER_SCREENSAVERFRAME_H

#include <wx/event.h>
#include <wx/frame.h>
#include <wx/gdicmn.h>

#include <memory>

#include "Config.h"

class wxMediaCtrl;

namespace VideoSaver
{

class PhotoPanel;
class SlideshowController;

// One borderless, always-on-top, fullscreen window for a single display.
// Exits the whole screensaver on any mouse movement, click, or key press.
class ScreensaverFrame : public wxFrame
{
public:
    ScreensaverFrame(const wxRect& screenRect, const Config& config);
    ~ScreensaverFrame() override;

    // Close every open frame and exit the application.
    static void CloseAll();

private:
    void OnMouse(wxMouseEvent& event);
    void OnKey(wxKeyEvent& event);
    void OnClose(wxCloseEvent& event);

    // Bind all "exit the screensaver" input events on a source to `frame`.
    static void BindExitEvents(wxEvtHandler* source, ScreensaverFrame* frame);

    PhotoPanel*  m_photoPanel;
    wxMediaCtrl* m_mediaCtrl;
    std::unique_ptr<SlideshowController> m_controller;

    wxDECLARE_NO_COPY_CLASS(ScreensaverFrame);
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SCREENSAVERFRAME_H
