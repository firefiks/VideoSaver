#ifndef VIDEOSAVER_BUILDINFO_H
#define VIDEOSAVER_BUILDINFO_H

#include <wx/string.h>

namespace VideoSaver
{

// Build/executable identity. Written to trace.txt and diagnostics.txt so it is
// always obvious which .scr Windows actually launched.
class BuildInfo
{
public:
    static wxString Version();
    static wxString Commit();
    static wxString BuildDate();
    static wxString ExecutablePath();

    // Single-line summary: version, commit, build time, exe path, size, mtime.
    static wxString Identity();
};

} // namespace VideoSaver

#endif // VIDEOSAVER_BUILDINFO_H
