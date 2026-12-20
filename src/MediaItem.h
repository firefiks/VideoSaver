#ifndef VIDEOSAVER_MEDIAITEM_H
#define VIDEOSAVER_MEDIAITEM_H

#include <string>

namespace VideoSaver
{

enum class MediaType
{
    Photo,
    Video
};

// A single scanned media file. `path` is a UTF-8 encoded filesystem path so
// this struct (and anything built on it) stays free of wxWidgets.
struct MediaItem
{
    std::string path;
    MediaType type = MediaType::Photo;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_MEDIAITEM_H
