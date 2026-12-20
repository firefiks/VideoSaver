#ifndef VIDEOSAVER_MEDIASCANNER_H
#define VIDEOSAVER_MEDIASCANNER_H

#include <wx/string.h>

#include <vector>

namespace VideoSaver
{

enum class MediaType
{
    Photo,
    Video
};

struct MediaItem
{
    wxString  path;
    MediaType type;
};

class MediaScanner
{
public:
    static bool IsPhotoExtension(const wxString& ext);
    static bool IsVideoExtension(const wxString& ext);

    // Recursively scan the given folders for supported media files. Appends
    // results to `out` and returns the number of items appended. If
    // `includeVideos` is false, only photos are collected.
    static size_t Scan(const std::vector<wxString>& folders, bool includeVideos,
                       std::vector<MediaItem>& out);
};

} // namespace VideoSaver

#endif // VIDEOSAVER_MEDIASCANNER_H
