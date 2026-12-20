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

namespace
{
    void ScanRecursive(const wxString& dir, bool includeVideos,
                       std::vector<MediaItem>& out)
    {
        wxDir d(dir);
        if (!d.IsOpened())
            return;

        wxString name;

        bool cont = d.GetFirst(&name, wxEmptyString, wxDIR_FILES);
        while (cont)
        {
            const wxString path = dir + wxFILE_SEP_PATH + name;
            const wxString ext = wxFileName(path).GetExt();

            if (MediaScanner::IsPhotoExtension(ext))
            {
                MediaItem item;
                item.path = path;
                item.type = MediaType::Photo;
                out.push_back(item);
            }
            else if (includeVideos && MediaScanner::IsVideoExtension(ext))
            {
                MediaItem item;
                item.path = path;
                item.type = MediaType::Video;
                out.push_back(item);
            }

            cont = d.GetNext(&name);
        }

        // Recurse into subdirectories.
        wxDir sub(dir);
        cont = sub.GetFirst(&name, wxEmptyString, wxDIR_DIRS);
        while (cont)
        {
            ScanRecursive(dir + wxFILE_SEP_PATH + name, includeVideos, out);
            cont = sub.GetNext(&name);
        }
    }
}

size_t MediaScanner::Scan(const std::vector<wxString>& folders, bool includeVideos,
                          std::vector<MediaItem>& out)
{
    const size_t before = out.size();

    for (const wxString& folder : folders)
    {
        if (folder.empty() || !wxDirExists(folder))
            continue;
        ScanRecursive(folder, includeVideos, out);
    }

    return out.size() - before;
}

} // namespace VideoSaver
