#ifndef VIDEOSAVER_CONFIG_H
#define VIDEOSAVER_CONFIG_H

#include <wx/string.h>

#include <vector>

namespace VideoSaver
{

// Visual transition applied when advancing between two photos.
enum class TransitionType
{
    None   = 0, // instant switch
    Fade   = 1, // crossfade
    Slide  = 2, // old image slides out, new image slides in
    Random = 3  // pick Fade or Slide randomly each advance
};

// Application configuration. Persisted as JSON in %APPDATA%\VideoSaver\config.json.
struct Config
{
    std::vector<wxString> mediaFolders;  // folders to scan (recursively)
    int      photoDelaySeconds = 5;      // seconds to show each photo
    bool     shuffle          = false;
    bool     enableVideos     = true;
    int      videoLengthSeconds = 0;     // max seconds to play a video (0 = full video)
    TransitionType transition = TransitionType::Random;
    bool     randomVideoStart = true;    // start videos at a random position
};

class ConfigManager
{
public:
    // Directory that holds config.json (e.g. C:\Users\<you>\AppData\Roaming\VideoSaver).
    static wxString ConfigDir();

    // Full path to config.json.
    static wxString ConfigFile();

    // Default media folders (the user's Pictures and Videos), used on first run.
    static std::vector<wxString> DefaultFolders();

    // Load configuration from disk. Fills `cfg` with defaults first, then
    // overrides with any values found in the file. Returns true if the file
    // existed and was read successfully.
    static bool Load(Config& cfg);

    // Persist configuration to disk, creating the directory if needed.
    // Returns true on success.
    static bool Save(const Config& cfg);

    // True if at least one configured media folder exists.
    static bool IsUsable(const Config& cfg);

    // Diagnostics trace written to %APPDATA%\VideoSaver\trace.txt. Never
    // throws; failures to write are silently ignored.
    static void Trace(const wxString& message);
    static void TraceReset(const wxString& header);
};

} // namespace VideoSaver

#endif // VIDEOSAVER_CONFIG_H
