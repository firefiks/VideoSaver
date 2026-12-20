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

    // Scan the given folders for supported media files. Appends results to
    // `out` and returns the number of items appended. If `includeVideos` is
    // false, only photos are collected. If `recursive` is false, only the
    // immediate contents of each folder are scanned. Unreadable folders and
    // junction/symlink loops are skipped.
    static size_t Scan(const std::vector<wxString>& folders, bool includeVideos,
                       std::vector<MediaItem>& out, bool recursive = true);
};

} // namespace VideoSaver

#endif // VIDEOSAVER_MEDIASCANNER_H
