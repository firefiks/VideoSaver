#ifndef VIDEOSAVER_BACKGROUNDSCANNER_H
#define VIDEOSAVER_BACKGROUNDSCANNER_H

#include <wx/event.h>
#include <wx/string.h>

#include <vector>

#include "MediaItem.h"

wxDECLARE_EVENT(wxEVT_SCAN_COMPLETE, wxThreadEvent);

class wxThread;

namespace VideoSaver
{

// Runs MediaScanner::Scan on a worker thread and, when finished, posts
// wxEVT_SCAN_COMPLETE (payload: std::vector<MediaItem>) to `target` (typically
// the application object). The thread is joined on destruction, so the scanner
// can be owned by the app and destroyed safely at shutdown.
class BackgroundScanner
{
public:
    BackgroundScanner() = default;
    ~BackgroundScanner();

    BackgroundScanner(const BackgroundScanner&) = delete;
    BackgroundScanner& operator=(const BackgroundScanner&) = delete;

    // Start a scan; no-op if one is already running. The target must outlive
    // the scan.
    void Start(const std::vector<wxString>& folders, bool includeVideos,
               bool recursive, wxEvtHandler* target);

private:
    wxThread* m_thread = nullptr;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_BACKGROUNDSCANNER_H
