#include "MediaScanner.h"

#include <wx/arrstr.h>
#include <wx/dir.h>
#include <wx/filename.h>

namespace VideoSaver
{

bool MediaScanner::IsPhotoExtension(const wxString& ext)
{
    return ext.CmpNoCase("jpg") == 0  ||
           ext.CmpNoCase("jpeg") == 0 ||
           ext.CmpNoCase("png") == 0  ||
           ext.CmpNoCase("bmp") == 0;
}

bool MediaScanner::IsVideoExtension(const wxString& ext)
{
    return ext.CmpNoCase("mp4") == 0 ||
           ext.CmpNoCase("avi") == 0 ||
           ext.CmpNoCase("wmv") == 0;
}

size_t MediaScanner::Scan(const wxString& folder, bool includeVideos,
                          std::vector<MediaItem>& out)
{
    if (folder.empty() || !wxDirExists(folder))
        return 0;

    wxDir dir(folder);
    if (!dir.IsOpened())
        return 0;

    wxArrayString files;
    dir.GetAllFiles(folder, &files, wxEmptyString, wxDIR_FILES);

    const size_t before = out.size();

    for (size_t i = 0; i < files.GetCount(); ++i)
    {
        wxFileName fn(files[i]);
        const wxString ext = fn.GetExt();

        if (IsPhotoExtension(ext))
        {
            MediaItem item;
            item.path = files[i];
            item.type = MediaType::Photo;
            out.push_back(item);
        }
        else if (includeVideos && IsVideoExtension(ext))
        {
            MediaItem item;
            item.path = files[i];
            item.type = MediaType::Video;
            out.push_back(item);
        }
    }

    return out.size() - before;
}

} // namespace VideoSaver
