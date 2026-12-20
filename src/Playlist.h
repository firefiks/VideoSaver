#ifndef VIDEOSAVER_PLAYLIST_H
#define VIDEOSAVER_PLAYLIST_H

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

#include "MediaItem.h"

namespace VideoSaver
{

// Owns the media list and its play order. Pure C++ (no wxWidgets) so it can be
// unit-tested directly.
//
// Ordering rules:
//   - shuffle == false: items play in list order, wrapping at the end.
//   - shuffle == true : each cycle is a shuffle of the whole list, so an item
//     is not repeated until every other item has played once; a new cycle is
//     reshuffled when the previous one is exhausted (and the first item of the
//     new cycle is guaranteed not to equal the last item of the old one).
//   - randomStart    : start the first cycle at a random position.
class Playlist
{
public:
    Playlist();
    explicit Playlist(std::vector<MediaItem> items);

    void SetItems(std::vector<MediaItem> items);
    void SetShuffle(bool enabled);
    void SetRandomStart(bool enabled);

    // Seed the internal RNG (for deterministic tests).
    void Seed(std::uint64_t seed);

    // (Re)build the cycle order from the current items and flags. Must be
    // called after SetItems/SetShuffle/SetRandomStart and before playback.
    void Reset();

    bool   Empty() const { return m_items.empty(); }
    std::size_t Size() const { return m_items.size(); }
    std::size_t Position() const { return m_pos; }

    // Current and next items (the latter without committing). Only valid when
    // !Empty().
    const MediaItem& Current() const;
    const MediaItem& PeekNext() const;

    // Advance to the next item, reshuffling at the end of a cycle.
    void Advance();

private:
    void ReshuffleCycle(std::size_t avoidIndex);

    std::vector<MediaItem> m_items;
    std::vector<std::size_t> m_order; // indices into m_items for the cycle
    std::size_t m_pos = 0;
    bool m_shuffle = false;
    bool m_randomStart = false;
    std::mt19937_64 m_rng;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_PLAYLIST_H
