// Lightweight self-test harness for the pure parts of VideoSaver:
// Config::Validate + enum mapping, Playlist ordering, and MediaScanner.
// Run via ctest (no GUI, no wxApp required).

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <wx/string.h>

#include "Config.h"
#include "MediaScanner.h"
#include "Playlist.h"

using namespace VideoSaver;

static int g_failures = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            ++g_failures;                                                 \
        }                                                                 \
    } while (0)

static void TestConfigValidate()
{
    Config cfg;

    cfg.photoDelaySeconds = 0;
    cfg.videoLengthSeconds = -5;
    cfg.transitionDurationMs = 10;
    ConfigManager::Validate(cfg);
    CHECK(cfg.photoDelaySeconds == 1);
    CHECK(cfg.videoLengthSeconds == 0);
    CHECK(cfg.transitionDurationMs == 100);

    cfg.photoDelaySeconds = 99999;
    cfg.videoLengthSeconds = 99999;
    cfg.transitionDurationMs = 999999;
    ConfigManager::Validate(cfg);
    CHECK(cfg.photoDelaySeconds == 3600);
    CHECK(cfg.videoLengthSeconds == 3600);
    CHECK(cfg.transitionDurationMs == 5000);
}

static void TestEnumMapping()
{
    CHECK(TransitionFromInt(0) == TransitionType::None);
    CHECK(TransitionFromInt(1) == TransitionType::Fade);
    CHECK(TransitionFromInt(2) == TransitionType::Slide);
    CHECK(TransitionFromInt(3) == TransitionType::Random);
    CHECK(TransitionFromInt(7) == TransitionType::Random); // invalid -> default
    CHECK(TransitionFromInt(-1) == TransitionType::Random);

    CHECK(TransitionToInt(TransitionType::None) == 0);
    CHECK(TransitionToInt(TransitionType::Random) == 3);

    CHECK(PhotoSizingFromInt(0) == PhotoSizing::Fill);
    CHECK(PhotoSizingFromInt(1) == PhotoSizing::Fit);
    CHECK(PhotoSizingFromInt(9) == PhotoSizing::Fill); // invalid -> default
    CHECK(PhotoSizingToInt(PhotoSizing::Fit) == 1);
}

static std::vector<MediaItem> MakeItems(int n)
{
    std::vector<MediaItem> items;
    items.reserve(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
    {
        MediaItem item;
        item.path = "item_" + std::to_string(i) + ".jpg";
        item.type = MediaType::Photo;
        items.push_back(item);
    }
    return items;
}

static void TestPlaylistSequential()
{
    Playlist p(MakeItems(3));
    p.SetShuffle(false);
    p.SetRandomStart(false);
    p.Reset();

    CHECK(p.Size() == 3);
    CHECK(!p.Empty());
    CHECK(p.Position() == 0);
    CHECK(p.Current().path == "item_0.jpg");
    CHECK(p.PeekNext().path == "item_1.jpg");

    p.Advance();
    CHECK(p.Position() == 1);
    CHECK(p.Current().path == "item_1.jpg");

    p.Advance(); // -> 2
    p.Advance(); // -> wraps to 0
    CHECK(p.Position() == 0);
    CHECK(p.Current().path == "item_0.jpg");
}

static void TestPlaylistNoRepeat()
{
    const int n = 10;
    Playlist p(MakeItems(n));
    p.SetShuffle(true);
    p.SetRandomStart(false);
    p.Seed(12345u);
    p.Reset();

    std::set<std::string> seen;
    std::string lastOfCycle;
    for (int i = 0; i < n; ++i)
    {
        const std::string path = p.Current().path;
        CHECK(seen.insert(path).second); // no repeat within a cycle
        lastOfCycle = path;
        p.Advance();
    }

    CHECK(seen.size() == static_cast<size_t>(n));
    CHECK(p.Position() == 0); // back to the start of a fresh cycle

    // The first item of the new cycle must not repeat the last of the old one.
    CHECK(p.Current().path != lastOfCycle);
}

static void TestPlaylistRandomStart()
{
    Playlist p(MakeItems(5));
    p.SetShuffle(false);
    p.SetRandomStart(true);
    p.Seed(42u);
    p.Reset();
    CHECK(p.Position() < 5);
}

static void TestMediaScanner()
{
    namespace fs = std::filesystem;

    const std::string base =
        (fs::temp_directory_path() / "videosaver_test_core").string();
    std::error_code ec;
    fs::remove_all(base, ec);
    fs::create_directories(base + "/sub", ec);

    auto touch = [&](const std::string& rel) {
        std::ofstream f(base + "/" + rel);
        f << "x";
    };
    touch("a.jpg");
    touch("b.png");
    touch("c.mp4");
    touch("d.txt");
    touch("sub/e.bmp");

    const wxString folder = wxString::FromUTF8(base);

    std::vector<MediaItem> items;
    MediaScanner::Scan({ folder }, true, items, true);
    CHECK(items.size() == 4); // a.jpg, b.png, sub/e.bmp, c.mp4

    int photos = 0, videos = 0;
    for (const MediaItem& item : items)
        (item.type == MediaType::Photo ? photos : videos)++;
    CHECK(photos == 3);
    CHECK(videos == 1);

    items.clear();
    MediaScanner::Scan({ folder }, false, items, true);
    CHECK(items.size() == 3); // videos excluded

    items.clear();
    MediaScanner::Scan({ folder }, true, items, false); // non-recursive
    CHECK(items.size() == 3); // a.jpg, b.png, c.mp4 (sub/e.bmp skipped)

    fs::remove_all(base, ec);
}

int main()
{
    TestConfigValidate();
    TestEnumMapping();
    TestPlaylistSequential();
    TestPlaylistNoRepeat();
    TestPlaylistRandomStart();
    TestMediaScanner();

    if (g_failures == 0)
    {
        std::printf("test_core: all tests passed\n");
        return 0;
    }

    std::printf("test_core: %d failure(s)\n", g_failures);
    return 1;
}
