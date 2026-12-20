#ifndef VIDEOSAVER_WXMEDIAPLAYER_H
#define VIDEOSAVER_WXMEDIAPLAYER_H

#include <wx/event.h>
#include <wx/mediactrl.h>

#include "VideoPlayer.h"

namespace VideoSaver
{

// wxMediaCtrl-backed implementation of IVideoPlayer. The wxMediaCtrl window is
// owned elsewhere (added to a sizer and shown/hidden by the host); this object
// only drives media operations and forwards the loaded/finished events.
class WxMediaPlayer : public wxEvtHandler, public IVideoPlayer
{
public:
    explicit WxMediaPlayer(wxMediaCtrl* ctrl);
    ~WxMediaPlayer() override;

    bool Load(const std::string& path) override;
    bool Play() override;
    void Stop() override;
    std::int64_t Seek(std::int64_t positionMs) override;
    std::int64_t Length() const override;
    void SetVolume(double volume) override;
    bool IsOk() const override;
    void SetOnLoaded(Callback callback) override;
    void SetOnFinished(Callback callback) override;

private:
    void OnLoaded(wxMediaEvent& event);
    void OnFinished(wxMediaEvent& event);

    wxMediaCtrl* m_ctrl;
    Callback     m_onLoaded;
    Callback     m_onFinished;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_WXMEDIAPLAYER_H
