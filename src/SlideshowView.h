#ifndef VIDEOSAVER_SLIDESHOWVIEW_H
#define VIDEOSAVER_SLIDESHOWVIEW_H

#include <wx/event.h>
#include <wx/panel.h>
#include <wx/timer.h>

#include <memory>
#include <vector>

#include "Config.h"
#include "MediaItem.h"

class wxMediaCtrl;

namespace VideoSaver
{

class IVideoPlayer;
class PhotoPanel;
class PhotoPreloader;
class SlideshowController;

// The shared photo+video slideshow surface: owns the PhotoPanel, the video
// wxMediaCtrl, its IVideoPlayer wrapper, the timer and the SlideshowController,
// and wires them together with the given config. Embedded by both the fullscreen
// frame (/s) and the preview (/p) so the two can't drift apart.
class SlideshowView : public wxPanel
{
public:
    SlideshowView(wxWindow* parent, const Config& cfg, std::vector<MediaItem> items);
    ~SlideshowView() override;

    void Start();
    void Stop();

    // Set the playlist (used by the async /s scan to fill the list after the
    // view has been created with an empty one).
    void SetPlaylist(std::vector<MediaItem> items);
    bool HasItems() const { return m_hasItems; }

    bool VideoUsable() const { return m_mediaCtrl != nullptr; }
    const wxString& BackendName() const { return m_backend; }

    PhotoPanel* GetPhotoPanel() const { return m_photoPanel; }
    wxWindow*   GetMediaWindow() const;

private:
    void OnTimer(wxTimerEvent& event);
    void OnPreloadReady(wxThreadEvent& event);

    PhotoPanel*  m_photoPanel = nullptr;
    wxMediaCtrl* m_mediaCtrl = nullptr;
    std::unique_ptr<IVideoPlayer> m_videoPlayer;    // declared before m_controller
    std::unique_ptr<PhotoPreloader> m_preloader;    // declared before m_controller
    wxTimer      m_timer;                           // owner = this window
    std::unique_ptr<SlideshowController> m_controller;
    wxString     m_backend;
    bool         m_hasItems = false;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SLIDESHOWVIEW_H
