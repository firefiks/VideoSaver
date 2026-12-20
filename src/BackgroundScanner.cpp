#include "BackgroundScanner.h"

#include <wx/thread.h>

#include <utility>

#include "MediaScanner.h"

wxDEFINE_EVENT(wxEVT_SCAN_COMPLETE, wxThreadEvent);

namespace VideoSaver
{

namespace
{
    struct ScanParams
    {
        std::vector<wxString> folders;
        bool includeVideos = false;
        bool recursive = true;
        wxEvtHandler* target = nullptr;
    };
}

namespace
{
    class ScanThread : public wxThread
    {
    public:
        explicit ScanThread(ScanParams params)
            : wxThread(wxTHREAD_JOINABLE), m_params(std::move(params))
        {
        }

    protected:
        ExitCode Entry() override
        {
            std::vector<MediaItem> items;
            try
            {
                MediaScanner::Scan(m_params.folders, m_params.includeVideos,
                                   items, m_params.recursive);
            }
            catch (...)
            {
                items.clear();
            }

            if (m_params.target)
            {
                auto* event = new wxThreadEvent(wxEVT_SCAN_COMPLETE);
                event->SetPayload(items);
                m_params.target->QueueEvent(event);
            }
            return static_cast<ExitCode>(0);
        }

    private:
        ScanParams m_params;
    };
}

BackgroundScanner::~BackgroundScanner()
{
    if (m_thread)
    {
        m_thread->Wait();
        delete m_thread;
        m_thread = nullptr;
    }
}

void BackgroundScanner::Start(const std::vector<wxString>& folders, bool includeVideos,
                              bool recursive, wxEvtHandler* target)
{
    if (m_thread)
        return; // already running

    ScanParams params;
    params.folders = folders;
    params.includeVideos = includeVideos;
    params.recursive = recursive;
    params.target = target;

    m_thread = new ScanThread(std::move(params));
    if (m_thread->Create() != wxTHREAD_NO_ERROR)
    {
        delete m_thread;
        m_thread = nullptr;
        return;
    }
    m_thread->Run();
}

} // namespace VideoSaver
