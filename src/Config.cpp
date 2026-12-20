#include "Config.h"

#include <wx/buffer.h>
#include <wx/datetime.h>
#include <wx/dir.h>
#include <wx/file.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/stdpaths.h>
#include <wx/time.h>
#include <wx/utils.h>

#include <vector>

namespace VideoSaver
{

TransitionType TransitionFromInt(int value)
{
    switch (value)
    {
    case 0: return TransitionType::None;
    case 1: return TransitionType::Fade;
    case 2: return TransitionType::Slide;
    case 3: return TransitionType::Random;
    default: return TransitionType::Random;
    }
}

int TransitionToInt(TransitionType type)
{
    return static_cast<int>(type);
}

PhotoSizing PhotoSizingFromInt(int value)
{
    return (value == static_cast<int>(PhotoSizing::Fit))
        ? PhotoSizing::Fit
        : PhotoSizing::Fill;
}

int PhotoSizingToInt(PhotoSizing sizing)
{
    return static_cast<int>(sizing);
}

namespace
{

int ClampInt(int value, int minimum, int maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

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

bool ExtractStringArray(const wxString& json, const wxString& key,
                        std::vector<wxString>& out)
{
    out.clear();
    size_t start = FindValueStart(json, key);
    if (start == wxString::npos)
        return false;
    start = SkipWhitespace(json, start);
    if (start >= json.length() || json[start] != '[')
        return false;

    size_t end = json.find(']', start);
    if (end == wxString::npos)
        return false;

    const wxString inner = json.SubString(start + 1, end - 1);
    size_t i = 0;
    while (i < inner.length())
    {
        while (i < inner.length() && (IsWhitespace(inner[i]) || inner[i] == ','))
            ++i;
        if (i >= inner.length())
            break;
        if (inner[i] != '"')
            return false; // malformed entry

        ++i; // skip opening quote
        const size_t s = i;
        bool escaped = false;
        while (i < inner.length())
        {
            wxUniChar c = inner[i];
            if (escaped)
                escaped = false;
            else if (c == '\\')
                escaped = true;
            else if (c == '"')
                break;
            ++i;
        }
        if (i >= inner.length())
            return false;

        out.push_back(JsonUnescape(inner.SubString(s, i - 1)));
        ++i; // skip closing quote
    }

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
        // Saturate instead of overflowing on absurdly large values; the
        // per-setting clamps below turn this into a safe upper bound.
        if (v < 100000000L)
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
    return file.Write(utf8.data(), len) == len;
}

wxString TraceStamp()
{
    const wxDateTime now = wxDateTime::Now();
    const int ms = static_cast<int>(wxGetLocalTimeMillis().GetValue() % 1000);
    return wxString::Format("[%s.%03d] ", now.Format("%H:%M:%S"), ms);
}

const char* LogLevelTag(LogLevel level)
{
    switch (level)
    {
    case LogLevel::Debug: return "DEBUG";
    case LogLevel::Info:  return "INFO ";
    case LogLevel::Warn:  return "WARN ";
    case LogLevel::Error: return "ERROR";
    }
    return "INFO ";
}

void WriteTraceLine(const wxString& line, bool reset, LogLevel level)
{
    try
    {
        const wxString dir = ConfigManager::ConfigDir();
        if (!wxDirExists(dir) && !wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL))
            return;

        const wxString path = dir + wxFILE_SEP_PATH + "trace.txt";
        wxFile file(path, reset ? wxFile::write : wxFile::write_append);
        if (!file.IsOpened())
            return;

        wxString full = reset ? line
                              : TraceStamp() + " " + wxString::FromAscii(LogLevelTag(level)) +
                                " " + line;
        full += "\n";
        const wxScopedCharBuffer utf8 = full.utf8_str();
        const size_t len = utf8.length();
        file.Write(utf8.data(), len);
    }
    catch (...)
    {
        // Tracing must never disturb the screensaver.
    }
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

std::vector<wxString> ConfigManager::DefaultFolders()
{
    std::vector<wxString> folders;

    wxString pics = wxStandardPaths::Get().GetUserDir(wxStandardPaths::Dir_Pictures);
    wxString vids = wxStandardPaths::Get().GetUserDir(wxStandardPaths::Dir_Videos);

    if (pics.empty())
        pics = wxGetHomeDir() + wxFILE_SEP_PATH + "Pictures";
    if (vids.empty())
        vids = wxGetHomeDir() + wxFILE_SEP_PATH + "Videos";

    folders.push_back(pics);
    folders.push_back(vids);
    return folders;
}

void ConfigManager::Validate(Config& cfg)
{
    cfg.photoDelaySeconds = ClampInt(cfg.photoDelaySeconds, 1, 3600);
    cfg.videoLengthSeconds = ClampInt(cfg.videoLengthSeconds, 0, 3600);
    cfg.transitionDurationMs = ClampInt(cfg.transitionDurationMs, 100, 5000);
    cfg.transition = TransitionFromInt(static_cast<int>(cfg.transition));
    cfg.photoSizing = PhotoSizingFromInt(static_cast<int>(cfg.photoSizing));
}

bool ConfigManager::Load(Config& cfg)
{
    cfg = Config();
    cfg.mediaFolders = DefaultFolders();

    const wxString path = ConfigFile();
    if (!wxFileExists(path))
        return false;

    wxString json;
    if (!ReadFileToString(path, json))
        return false;

    std::vector<wxString> folders;
    if (ExtractStringArray(json, "media_folders", folders) && !folders.empty())
        cfg.mediaFolders = folders;

    int delay = cfg.photoDelaySeconds;
    if (ExtractInt(json, "photo_delay_seconds", delay))
        cfg.photoDelaySeconds = delay;

    bool b = false;
    if (ExtractBool(json, "shuffle", b))
        cfg.shuffle = b;
    if (ExtractBool(json, "enable_videos", b))
        cfg.enableVideos = b;

    int transition = static_cast<int>(cfg.transition);
    if (ExtractInt(json, "transition", transition))
        cfg.transition = TransitionFromInt(transition);

    int videoLen = 0;
    if (ExtractInt(json, "video_length_seconds", videoLen))
        cfg.videoLengthSeconds = videoLen < 0 ? 0 : videoLen;

    if (ExtractBool(json, "random_video_start", b))
        cfg.randomVideoStart = b;
    if (ExtractBool(json, "mute_videos", b))
        cfg.muteVideos = b;

    int duration = cfg.transitionDurationMs;
    if (ExtractInt(json, "transition_duration_ms", duration))
        cfg.transitionDurationMs = duration;

    int sizing = static_cast<int>(cfg.photoSizing);
    if (ExtractInt(json, "photo_sizing", sizing))
        cfg.photoSizing = PhotoSizingFromInt(sizing);

    if (ExtractBool(json, "include_subfolders", b))
        cfg.includeSubfolders = b;
    if (ExtractBool(json, "random_start_item", b))
        cfg.randomStartItem = b;

    Validate(cfg);
    return true;
}

bool ConfigManager::Save(const Config& cfg)
{
    const wxString dir = ConfigDir();
    if (!wxDirExists(dir) && !wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL))
        return false;

    // Never persist out-of-range values, even if a caller constructed them
    // manually. This keeps a future Load() (and the playback timers) sane.
    Config normalized = cfg;
    Validate(normalized);

    wxString json;
    json += "{\n";
    json += "  \"media_folders\": [\n";
    for (size_t i = 0; i < normalized.mediaFolders.size(); ++i)
    {
        json += "    \"";
        json += JsonEscape(normalized.mediaFolders[i]);
        json += "\"";
        if (i + 1 < normalized.mediaFolders.size())
            json += ",";
        json += "\n";
    }
    json += "  ],\n";
    json += "  \"photo_delay_seconds\": ";
    json += wxString::Format("%d", normalized.photoDelaySeconds);
    json += ",\n";
    json += "  \"shuffle\": ";
    json += normalized.shuffle ? "true" : "false";
    json += ",\n";
    json += "  \"enable_videos\": ";
    json += normalized.enableVideos ? "true" : "false";
    json += ",\n";
    json += "  \"video_length_seconds\": ";
    json += wxString::Format("%d", normalized.videoLengthSeconds);
    json += ",\n";
    json += "  \"transition\": ";
    json += wxString::Format("%d", TransitionToInt(normalized.transition));
    json += ",\n";
    json += "  \"transition_duration_ms\": ";
    json += wxString::Format("%d", normalized.transitionDurationMs);
    json += ",\n";
    json += "  \"random_video_start\": ";
    json += normalized.randomVideoStart ? "true" : "false";
    json += ",\n";
    json += "  \"mute_videos\": ";
    json += normalized.muteVideos ? "true" : "false";
    json += ",\n";
    json += "  \"photo_sizing\": ";
    json += wxString::Format("%d", PhotoSizingToInt(normalized.photoSizing));
    json += ",\n";
    json += "  \"include_subfolders\": ";
    json += normalized.includeSubfolders ? "true" : "false";
    json += ",\n";
    json += "  \"random_start_item\": ";
    json += normalized.randomStartItem ? "true" : "false";
    json += "\n}\n";

    // Write to a temporary file and replace the real config atomically, so a
    // crash/power loss mid-write cannot leave a truncated config behind.
    // wxLogNull keeps a failed rename/delete from surfacing as a wxWidgets
    // error dialog; the caller handles the returned failure itself.
    const wxString path = ConfigFile();
    const wxString temp = path + ".tmp";
    {
        wxLogNull suppressLogs;
        if (WriteStringToFile(temp, json) && wxRenameFile(temp, path, true))
            return true;

        if (wxFileExists(temp))
            wxRemoveFile(temp);
    }
    return WriteStringToFile(path, json);
}

bool ConfigManager::IsUsable(const Config& cfg)
{
    for (const wxString& folder : cfg.mediaFolders)
    {
        if (!folder.empty() && wxDirExists(folder))
            return true;
    }
    return false;
}

void ConfigManager::Trace(const wxString& message)
{
    WriteTraceLine(message, false, LogLevel::Info);
}

void ConfigManager::Trace(LogLevel level, const wxString& message)
{
    WriteTraceLine(message, false, level);
}

void ConfigManager::TraceReset(const wxString& header)
{
    WriteTraceLine(TraceStamp() + header, true, LogLevel::Info);
}

} // namespace VideoSaver
