#include "Playlist.h"

#include <algorithm>
#include <utility>

namespace VideoSaver
{

Playlist::Playlist()
    : m_rng(std::random_device{}())
{
}

Playlist::Playlist(std::vector<MediaItem> items)
    : m_rng(std::random_device{}())
{
    SetItems(std::move(items));
}

void Playlist::SetItems(std::vector<MediaItem> items)
{
    m_items = std::move(items);
    m_order.clear();
    m_pos = 0;
}

void Playlist::SetShuffle(bool enabled)
{
    m_shuffle = enabled;
}

void Playlist::SetRandomStart(bool enabled)
{
    m_randomStart = enabled;
}

void Playlist::Seed(std::uint64_t seed)
{
    m_rng.seed(seed);
}

void Playlist::Reset()
{
    m_order.resize(m_items.size());
    for (std::size_t i = 0; i < m_order.size(); ++i)
        m_order[i] = i;

    if (m_shuffle && m_order.size() > 1)
        std::shuffle(m_order.begin(), m_order.end(), m_rng);

    if (m_randomStart && m_order.size() > 1)
        m_pos = static_cast<std::size_t>(m_rng() % m_order.size());
    else
        m_pos = 0;
}

const MediaItem& Playlist::Current() const
{
    return m_items[m_order[m_pos]];
}

const MediaItem& Playlist::PeekNext() const
{
    const std::size_t next = (m_pos + 1) % m_order.size();
    return m_items[m_order[next]];
}

void Playlist::Advance()
{
    if (m_order.empty())
        return;

    const std::size_t leaving = m_order[m_pos];
    m_pos = (m_pos + 1) % m_order.size();

    if (m_pos == 0)
        ReshuffleCycle(leaving);
}

void Playlist::ReshuffleCycle(std::size_t avoidIndex)
{
    if (!m_shuffle || m_order.size() <= 1)
        return;

    std::shuffle(m_order.begin(), m_order.end(), m_rng);

    // Avoid repeating the last item of the previous cycle as the first item of
    // the new cycle.
    if (m_order[0] == avoidIndex && m_order.size() > 1)
    {
        const std::size_t j = 1 + static_cast<std::size_t>(m_rng() % (m_order.size() - 1));
        std::swap(m_order[0], m_order[j]);
    }
}

} // namespace VideoSaver
