#include "PhotoPreloader.h"

#include <wx/log.h>
#include <wx/thread.h>

#include <utility>

#include "PhotoPanel.h"

wxDEFINE_EVENT(wxEVT_PRELOAD_READY, wxThreadEvent);

namespace VideoSaver
{

namespace
{
    struct PreloadParams
    {
        std::string path;
        wxSize      size;
        PhotoSizing sizing = PhotoSizing::Fill;
        wxEvtHandler* target = nullptr;
    };
}

namespace
{
    class PreloadThread : public wxThread
    {
    public:
        explicit PreloadThread(PreloadParams params)
            : wxThread(wxTHREAD_JOINABLE), m_params(std::move(params))
        {
        }

    protected:
        ExitCode Entry() override
        {
            auto result = std::make_shared<PreloadResult>();
            result->path = m_params.path;
            {
                wxLogNull suppressLogs;
                wxImage img(wxString::FromUTF8(m_params.path));
                result->source = img;
                if (img.IsOk())
                {
                    result->bitmap = PhotoPanel::ScaleForPanel(
                        img, m_params.size, m_params.sizing);
                }
            }

            if (m_params.target)
            {
                auto* event = new wxThreadEvent(wxEVT_PRELOAD_READY);
                event->SetPayload(result);
                m_params.target->QueueEvent(event);
            }
            return static_cast<ExitCode>(0);
        }

    private:
        PreloadParams m_params;
    };
}

PhotoPreloader::~PhotoPreloader()
{
    if (m_thread)
    {
        m_thread->Wait();
        delete m_thread;
        m_thread = nullptr;
    }
}

void PhotoPreloader::Request(const std::string& utf8Path, const wxSize& targetSize,
                             PhotoSizing sizing, wxEvtHandler* target)
{
    if (m_thread)
    {
        if (m_thread->IsRunning())
            return; // a decode is still in flight; drop this request
        m_thread->Wait();
        delete m_thread;
        m_thread = nullptr;
    }

    PreloadParams params;
    params.path = utf8Path;
    params.size = targetSize;
    params.sizing = sizing;
    params.target = target;

    m_thread = new PreloadThread(std::move(params));
    if (m_thread->Create() != wxTHREAD_NO_ERROR)
    {
        delete m_thread;
        m_thread = nullptr;
        return;
    }
    m_thread->Run();
}

} // namespace VideoSaver
