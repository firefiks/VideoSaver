#include "SlideshowView.h"

#include <wx/mediactrl.h>
#include <wx/sizer.h>

#include <utility>

#include "Config.h"
#include "MediaCtrlFactory.h"
#include "PhotoPanel.h"
#include "SlideshowController.h"
#include "WxMediaPlayer.h"

namespace VideoSaver
{

SlideshowView::SlideshowView(wxWindow* parent, const Config& cfg,
                             std::vector<MediaItem> items)
    : wxPanel(parent, wxID_ANY),
      m_timer(this)
{
    SetBackgroundColour(*wxBLACK);

    m_photoPanel = new PhotoPanel(this);
    m_mediaCtrl = CreateMediaCtrl(this, m_backend);
    if (m_mediaCtrl)
    {
        m_videoPlayer = std::make_unique<WxMediaPlayer>(m_mediaCtrl);
        m_mediaCtrl->Hide();
    }

    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_photoPanel, 1, wxEXPAND);
    if (m_mediaCtrl)
        sizer->Add(m_mediaCtrl, 1, wxEXPAND);
    SetSizer(sizer);

    m_controller = std::make_unique<SlideshowController>(
        m_photoPanel, m_mediaCtrl, m_videoPlayer.get(), &m_timer);
    m_controller->SetShuffle(cfg.shuffle);
    m_controller->SetPhotoDelaySeconds(cfg.photoDelaySeconds);
    m_controller->SetVideoLengthSeconds(cfg.videoLengthSeconds);
    m_controller->SetTransitionType(cfg.transition);
    m_controller->SetTransitionDurationMs(cfg.transitionDurationMs);
    m_controller->SetPhotoSizing(cfg.photoSizing);
    m_controller->SetRandomVideoStart(cfg.randomVideoStart);
    m_controller->SetRandomStartItem(cfg.randomStartItem);
    m_controller->SetMuteVideos(cfg.muteVideos);
    m_controller->SetLoopVideo(false); // advance on finish
    m_controller->SetPlaylist(std::move(items));

    Bind(wxEVT_TIMER, &SlideshowView::OnTimer, this);
}

SlideshowView::~SlideshowView()
{
    Stop();
}

wxWindow* SlideshowView::GetMediaWindow() const
{
    return m_mediaCtrl;
}

void SlideshowView::Start()
{
    if (m_controller)
        m_controller->Start();
}

void SlideshowView::Stop()
{
    if (m_controller)
        m_controller->Stop();
}

void SlideshowView::OnTimer(wxTimerEvent&)
{
    try
    {
        if (m_controller)
            m_controller->OnTimerTick();
    }
    catch (...)
    {
        ConfigManager::Trace("SlideshowView OnTimer exception");
    }
}

} // namespace VideoSaver
