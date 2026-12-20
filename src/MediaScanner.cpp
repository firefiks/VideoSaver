#include "MediaScanner.h"

#include <wx/arrstr.h>
#include <wx/dir.h>
#include <wx/filefn.h>
#include <wx/filename.h>

#ifdef __WXMSW__
    #include <windows.h>
    #include <wx/msw/winundef.h>
#endif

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
    // A junction/symlink loop must not be able to make the scan recurse
    // forever. Normal photo libraries are nowhere near this deep.
    const int kMaxScanDepth = 64;

#ifdef __WXMSW__
    bool IsReparsePoint(const wxString& path)
    {
        const DWORD attributes = ::GetFileAttributesW(path.wc_str());
        return attributes != INVALID_FILE_ATTRIBUTES &&
               (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    }
#endif

    void AddFilesInFolder(const wxString& dir, bool includeVideos,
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
                item.path = path.utf8_string();
                item.type = MediaType::Photo;
                out.push_back(item);
            }
            else if (includeVideos && MediaScanner::IsVideoExtension(ext))
            {
                MediaItem item;
                item.path = path.utf8_string();
                item.type = MediaType::Video;
                out.push_back(item);
            }

            cont = d.GetNext(&name);
        }
    }

    void ScanRecursive(const wxString& dir, bool includeVideos, bool recursive,
                       int depth, std::vector<MediaItem>& out)
    {
        if (depth > kMaxScanDepth)
            return;

        try
        {
            AddFilesInFolder(dir, includeVideos, out);
        }
        catch (...)
        {
            // One unreadable folder must not abort the whole scan.
        }

        if (!recursive)
            return;

        wxDir sub(dir);
        if (!sub.IsOpened())
            return;

        wxString name;
        bool cont = sub.GetFirst(&name, wxEmptyString, wxDIR_DIRS);
        while (cont)
        {
            const wxString path = dir + wxFILE_SEP_PATH + name;

            bool skip = false;
#ifdef __WXMSW__
            // Junctions and symlinked directories can point back up the tree
            // (or into system folders); skip them rather than following them.
            skip = IsReparsePoint(path);
#endif

            if (!skip)
            {
                try
                {
                    ScanRecursive(path, includeVideos, recursive, depth + 1, out);
                }
                catch (...)
                {
                    // Continue with the remaining sibling folders.
                }
            }

            cont = sub.GetNext(&name);
        }
    }
}

size_t MediaScanner::Scan(const std::vector<wxString>& folders, bool includeVideos,
                          std::vector<MediaItem>& out, bool recursive)
{
    const size_t before = out.size();

    for (const wxString& folder : folders)
    {
        if (folder.empty() || !wxDirExists(folder))
            continue;

        try
        {
            ScanRecursive(folder, includeVideos, recursive, 0, out);
        }
        catch (...)
        {
            // Keep scanning the other configured folders.
        }
    }

    return out.size() - before;
}

} // namespace VideoSaver
