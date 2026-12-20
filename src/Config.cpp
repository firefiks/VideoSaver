#include "Config.h"

#include <wx/buffer.h>
#include <wx/dir.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>

#include <vector>

namespace VideoSaver
{

namespace
{

// ---- Minimal JSON helpers (enough for our flat, single-level object) ----

wxString JsonEscape(const wxString& s)
{
    wxString out;
    out.reserve(s.length() + 8);
    for (size_t i = 0; i < s.length(); ++i)
    {
        wxUniChar c = s[i];
        switch (c.GetValue())
        {
        case '"':  out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n";  break;
        case '\r': out += "\\r";  break;
        case '\t': out += "\\t";  break;
        default:
            if (c.GetValue() < 0x20)
                out += wxString::Format("\\u%04x", (unsigned)c.GetValue());
            else
                out += c;
        }
    }
    return out;
}

unsigned HexValue(wxUniChar c)
{
    if (c >= '0' && c <= '9') return c.GetValue() - '0';
    if (c >= 'a' && c <= 'f') return c.GetValue() - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c.GetValue() - 'A' + 10;
    return 0;
}

wxString JsonUnescape(const wxString& s)
{
    wxString out;
    out.reserve(s.length());
    for (size_t i = 0; i < s.length(); ++i)
    {
        wxUniChar c = s[i];
        if (c == '\\' && i + 1 < s.length())
        {
            wxUniChar n = s[++i];
            switch (n.GetValue())
            {
            case '"':  out += '"';  break;
            case '\\': out += '\\'; break;
            case '/':  out += '/';  break;
            case 'n':  out += '\n'; break;
            case 'r':  out += '\r'; break;
            case 't':  out += '\t'; break;
            case 'u':
                if (i + 4 < s.length())
                {
                    unsigned v = 0;
                    for (int k = 1; k <= 4; ++k)
                        v = (v << 4) | HexValue(s[i + k]);
                    out += wxUniChar(v);
                    i += 4;
                }
                break;
            default:
                out += n;
            }
        }
        else
        {
            out += c;
        }
    }
    return out;
}

bool IsWhitespace(wxUniChar c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Position just past the ':' that follows "key" in a JSON object, or npos.
size_t FindValueStart(const wxString& json, const wxString& key)
{
    wxString needle = wxString("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == wxString::npos)
        return wxString::npos;

    size_t colon = json.find(':', pos + needle.length());
    if (colon == wxString::npos)
        return wxString::npos;

    return colon + 1;
}

size_t SkipWhitespace(const wxString& json, size_t start)
{
    while (start < json.length() && IsWhitespace(json[start]))
        ++start;
    return start;
}

bool ExtractString(const wxString& json, const wxString& key, wxString& value)
{
    size_t start = FindValueStart(json, key);
    if (start == wxString::npos)
        return false;
    start = SkipWhitespace(json, start);
    if (start >= json.length() || json[start] != '"')
        return false;

    ++start; // skip opening quote
    size_t end = start;
    bool escaped = false;
    while (end < json.length())
    {
        wxUniChar c = json[end];
        if (escaped)
            escaped = false;
        else if (c == '\\')
            escaped = true;
        else if (c == '"')
            break;
        ++end;
    }
    if (end >= json.length())
        return false;

    value = JsonUnescape(json.SubString(start, end - 1));
    return true;
}

bool ExtractInt(const wxString& json, const wxString& key, int& value)
{
    size_t start = FindValueStart(json, key);
    if (start == wxString::npos)
        return false;
    start = SkipWhitespace(json, start);
    if (start >= json.length())
        return false;

    size_t i = start;
    bool neg = false;
    if (json[i] == '-') { neg = true; ++i; }

    long v = 0;
    bool any = false;
    while (i < json.length() && json[i] >= '0' && json[i] <= '9')
    {
        v = v * 10 + (json[i].GetValue() - '0');
        ++i;
        any = true;
    }
    if (!any)
        return false;

    value = (int)(neg ? -v : v);
    return true;
}

bool ExtractBool(const wxString& json, const wxString& key, bool& value)
{
    size_t start = FindValueStart(json, key);
    if (start == wxString::npos)
        return false;
    start = SkipWhitespace(json, start);

    if (start + 4 <= json.length() && json.SubString(start, start + 3) == "true")
    {
        value = true;
        return true;
    }
    if (start + 5 <= json.length() && json.SubString(start, start + 4) == "false")
    {
        value = false;
        return true;
    }
    return false;
}

bool ReadFileToString(const wxString& path, wxString& out)
{
    wxFile file(path, wxFile::read);
    if (!file.IsOpened())
        return false;

    wxFileOffset len = file.Length();
    if (len < 0 || len > (wxFileOffset)(1 << 30))
        return false;

    std::vector<char> buf(static_cast<size_t>(len));
    if (len > 0 && file.Read(buf.data(), static_cast<size_t>(len)) != (ssize_t)len)
        return false;

    out = wxString::FromUTF8(buf.data(), static_cast<size_t>(len));
    return true;
}

bool WriteStringToFile(const wxString& path, const wxString& content)
{
    wxFile file(path, wxFile::write);
    if (!file.IsOpened())
        return false;

    wxScopedCharBuffer utf8 = content.utf8_str();
    size_t len = utf8.length();
    return file.Write(utf8.data(), len) == (ssize_t)len;
}

} // namespace

wxString ConfigManager::ConfigDir()
{
    wxString base = wxStandardPaths::Get().GetUserConfigDir();
    if (!base.empty() && base.Last() != wxFILE_SEP_PATH)
        base += wxFILE_SEP_PATH;
    return base + "VideoSaver";
}

wxString ConfigManager::ConfigFile()
{
    return ConfigDir() + wxFILE_SEP_PATH + "config.json";
}

bool ConfigManager::Load(Config& cfg)
{
    cfg = Config(); // reset to defaults

    const wxString path = ConfigFile();
    if (!wxFileExists(path))
        return false;

    wxString json;
    if (!ReadFileToString(path, json))
        return false;

    wxString folder;
    if (ExtractString(json, "media_folder", folder))
        cfg.mediaFolder = folder;

    int delay = cfg.photoDelaySeconds;
    if (ExtractInt(json, "photo_delay_seconds", delay))
        cfg.photoDelaySeconds = delay;

    bool b = false;
    if (ExtractBool(json, "shuffle", b))
        cfg.shuffle = b;
    if (ExtractBool(json, "enable_videos", b))
        cfg.enableVideos = b;

    int transition = 0;
    if (ExtractInt(json, "transition", transition))
    {
        if (transition < 0 || transition > 3)
            transition = 0;
        cfg.transition = static_cast<TransitionType>(transition);
    }

    int videoLen = 0;
    if (ExtractInt(json, "video_length_seconds", videoLen))
        cfg.videoLengthSeconds = videoLen < 0 ? 0 : videoLen;

    if (ExtractBool(json, "random_video_start", b))
        cfg.randomVideoStart = b;

    return true;
}

bool ConfigManager::Save(const Config& cfg)
{
    const wxString dir = ConfigDir();
    if (!wxDirExists(dir) && !wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL))
        return false;

    wxString json;
    json += "{\n";
    json += "  \"media_folder\": \"";
    json += JsonEscape(cfg.mediaFolder);
    json += "\",\n";
    json += "  \"photo_delay_seconds\": ";
    json += wxString::Format("%d", cfg.photoDelaySeconds);
    json += ",\n";
    json += "  \"shuffle\": ";
    json += cfg.shuffle ? "true" : "false";
    json += ",\n";
    json += "  \"enable_videos\": ";
    json += cfg.enableVideos ? "true" : "false";
    json += ",\n";
    json += "  \"video_length_seconds\": ";
    json += wxString::Format("%d", cfg.videoLengthSeconds);
    json += ",\n";
    json += "  \"transition\": ";
    json += wxString::Format("%d", static_cast<int>(cfg.transition));
    json += ",\n";
    json += "  \"random_video_start\": ";
    json += cfg.randomVideoStart ? "true" : "false";
    json += "\n}\n";

    return WriteStringToFile(ConfigFile(), json);
}

bool ConfigManager::IsUsable(const Config& cfg)
{
    return !cfg.mediaFolder.empty() && wxDirExists(cfg.mediaFolder);
}

} // namespace VideoSaver
