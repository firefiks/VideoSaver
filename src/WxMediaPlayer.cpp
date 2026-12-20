#include "WxMediaPlayer.h"

#include <wx/filefn.h>
#include <wx/string.h>

#include <utility>

namespace VideoSaver
{

WxMediaPlayer::WxMediaPlayer(wxMediaCtrl* ctrl)
    : m_ctrl(ctrl)
{
    if (m_ctrl)
    {
        m_ctrl->Bind(wxEVT_MEDIA_LOADED, &WxMediaPlayer::OnLoaded, this);
        m_ctrl->Bind(wxEVT_MEDIA_FINISHED, &WxMediaPlayer::OnFinished, this);
    }
}

WxMediaPlayer::~WxMediaPlayer()
{
    if (m_ctrl)
    {
        m_ctrl->Unbind(wxEVT_MEDIA_LOADED, &WxMediaPlayer::OnLoaded, this);
        m_ctrl->Unbind(wxEVT_MEDIA_FINISHED, &WxMediaPlayer::OnFinished, this);
    }
}

bool WxMediaPlayer::Load(const std::string& path)
{
    if (!m_ctrl)
        return false;
    try
    {
        return m_ctrl->Load(wxString::FromUTF8(path));
    }
    catch (...)
    {
        return false;
    }
}

bool WxMediaPlayer::Play()
{
    if (!m_ctrl)
        return false;
    try
    {
        return m_ctrl->Play();
    }
    catch (...)
    {
        return false;
    }
}

void WxMediaPlayer::Stop()
{
    if (!m_ctrl)
        return;
    try
    {
        m_ctrl->Stop();
    }
    catch (...)
    {
    }
}

std::int64_t WxMediaPlayer::Seek(std::int64_t positionMs)
{
    if (!m_ctrl)
        return 0;
    try
    {
        return static_cast<std::int64_t>(
            m_ctrl->Seek(static_cast<wxFileOffset>(positionMs)));
    }
    catch (...)
    {
        return 0;
    }
}

std::int64_t WxMediaPlayer::Length() const
{
    if (!m_ctrl)
        return 0;
    try
    {
        return static_cast<std::int64_t>(m_ctrl->Length());
    }
    catch (...)
    {
        return 0;
    }
}

void WxMediaPlayer::SetVolume(double volume)
{
    if (!m_ctrl)
        return;
    try
    {
        m_ctrl->SetVolume(volume);
    }
    catch (...)
    {
    }
}

bool WxMediaPlayer::IsOk() const
{
    return m_ctrl != nullptr;
}

void WxMediaPlayer::SetOnLoaded(Callback callback)
{
    m_onLoaded = std::move(callback);
}

void WxMediaPlayer::SetOnFinished(Callback callback)
{
    m_onFinished = std::move(callback);
}

void WxMediaPlayer::OnLoaded(wxMediaEvent&)
{
    if (m_onLoaded)
    {
        try { m_onLoaded(); } catch (...) { }
    }
}

void WxMediaPlayer::OnFinished(wxMediaEvent&)
{
    if (m_onFinished)
    {
        try { m_onFinished(); } catch (...) { }
    }
}

} // namespace VideoSaver
