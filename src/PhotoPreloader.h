#ifndef VIDEOSAVER_PHOTOPRELOADER_H
#define VIDEOSAVER_PHOTOPRELOADER_H

#include <wx/bitmap.h>
#include <wx/event.h>
#include <wx/image.h>
#include <wx/string.h>

#include <memory>
#include <string>

#include "Config.h"

wxDECLARE_EVENT(wxEVT_PRELOAD_READY, wxThreadEvent);

class wxThread;

namespace VideoSaver
{

// Result of a background photo decode+scale.
struct PreloadResult
{
    std::string path;   // UTF-8 path the result belongs to
    wxImage     source; // decoded source (for a later re-scale on resize)
    wxBitmap    bitmap; // already scaled to the target size
};

// Decodes and scales the next photo on a worker thread and, when finished,
// posts wxEVT_PRELOAD_READY (payload: std::shared_ptr<PreloadResult>) to
// `target`. The thread is joined on destruction.
class PhotoPreloader
{
public:
    PhotoPreloader() = default;
    ~PhotoPreloader();

    PhotoPreloader(const PhotoPreloader&) = delete;
    PhotoPreloader& operator=(const PhotoPreloader&) = delete;

    void Request(const std::string& utf8Path, const wxSize& targetSize,
                 PhotoSizing sizing, wxEvtHandler* target);

private:
    wxThread* m_thread = nullptr;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_PHOTOPRELOADER_H
