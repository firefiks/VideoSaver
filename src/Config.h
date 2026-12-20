#ifndef VIDEOSAVER_CONFIG_H
#define VIDEOSAVER_CONFIG_H

#include <wx/string.h>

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
    wxString mediaFolder;             // absolute path to the media folder
    int      photoDelaySeconds = 5;   // seconds to show each photo
    bool     shuffle          = false;
    bool     enableVideos     = true;
    int      videoLengthSeconds = 0;  // max seconds to play a video (0 = full video)
    TransitionType transition = TransitionType::None;
    bool     randomVideoStart = false; // start videos at a random position
};

class ConfigManager
{
public:
    // Directory that holds config.json (e.g. C:\Users\<you>\AppData\Roaming\VideoSaver).
    static wxString ConfigDir();

    // Full path to config.json.
    static wxString ConfigFile();

    // Load configuration from disk. Fills `cfg` with defaults first, then
    // overrides with any values found in the file. Returns true if the file
    // existed and was read successfully (even if the folder is missing).
    static bool Load(Config& cfg);

    // Persist configuration to disk, creating the directory if needed.
    // Returns true on success.
    static bool Save(const Config& cfg);

    // True if the config points at an existing media folder.
    static bool IsUsable(const Config& cfg);
};

} // namespace VideoSaver

#endif // VIDEOSAVER_CONFIG_H
