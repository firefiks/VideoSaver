#include "BuildInfo.h"

#include <wx/datetime.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>

#ifndef VIDEOSAVER_VERSION
    #define VIDEOSAVER_VERSION "unknown"
#endif
#ifndef VIDEOSAVER_GIT_COMMIT
    #define VIDEOSAVER_GIT_COMMIT "unknown"
#endif
#ifndef VIDEOSAVER_BUILD_DATE
    #define VIDEOSAVER_BUILD_DATE "unknown"
#endif

namespace VideoSaver
{

wxString BuildInfo::Version()
{
    return wxString::FromAscii(VIDEOSAVER_VERSION);
}

wxString BuildInfo::Commit()
{
    return wxString::FromAscii(VIDEOSAVER_GIT_COMMIT);
}

wxString BuildInfo::BuildDate()
{
    return wxString::FromAscii(VIDEOSAVER_BUILD_DATE);
}

wxString BuildInfo::ExecutablePath()
{
    return wxStandardPaths::Get().GetExecutablePath();
}

wxString BuildInfo::Identity()
{
    const wxString exe = ExecutablePath();

    wxString out = "version=" + Version() +
                   " commit=" + Commit() +
                   " built=" + BuildDate() +
                   " exe=" + exe;

    try
    {
        const wxFileName file(exe);
        if (file.FileExists())
        {
            const wxULongLong size = file.GetSize();
            out += " size=" + size.ToString();

            const wxDateTime modified = file.GetModificationTime();
            if (modified.IsValid())
                out += " mtime=" + modified.FormatISOCombined(' ');
        }
    }
    catch (...)
    {
        // Identity must never prevent the screensaver from starting.
    }

    return out;
}

} // namespace VideoSaver
