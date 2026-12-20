#ifndef VIDEOSAVER_VIDEOPLAYER_H
#define VIDEOSAVER_VIDEOPLAYER_H

#include <cstdint>
#include <functional>
#include <string>

namespace VideoSaver
{

// Backend-agnostic video playback interface. The slideshow logic talks to this
// instead of wxMediaCtrl, so a different backend (Media Foundation, libmpv, ...)
// can be swapped in without touching the playlist/controller code.
class IVideoPlayer
{
public:
    using Callback = std::function<void()>;

    virtual ~IVideoPlayer() = default;

    // Load a media file (UTF-8 path). Returns false if it cannot be opened.
    virtual bool Load(const std::string& path) = 0;

    // Start playback. Returns false if the backend refuses to play.
    virtual bool Play() = 0;

    // Stop playback.
    virtual void Stop() = 0;

    // Seek to a position in milliseconds; returns the resulting position.
    virtual std::int64_t Seek(std::int64_t positionMs) = 0;

    // Total duration in milliseconds (0 if unknown/unavailable).
    virtual std::int64_t Length() const = 0;

    // Set volume in [0, 1].
    virtual void SetVolume(double volume) = 0;

    // True if the backend is usable.
    virtual bool IsOk() const = 0;

    // Async notifications (invoked on the UI thread by the implementation).
    virtual void SetOnLoaded(Callback callback) = 0;
    virtual void SetOnFinished(Callback callback) = 0;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_VIDEOPLAYER_H
