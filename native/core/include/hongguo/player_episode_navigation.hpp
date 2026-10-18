#pragma once

#include "hongguo/player_episode_grid.hpp"
#include "hongguo/types.hpp"

#include <vector>

namespace hongguo {

inline bool episodeIsPlayable(const EpisodeItem& ep) {
    return ep.web_available && !ep.vid.empty();
}

struct EpisodeNavTarget {
    int vid_index{0};
    std::string vid;
    int list_position{-1};
};

enum class EpisodeNavStatus { Ok, NoEpisodes, NotFound, NoPlayable, NoNextPlayable, AtListEnd };

struct EpisodeNavResult {
    EpisodeNavStatus status{EpisodeNavStatus::NoEpisodes};
    EpisodeNavTarget target{};
};

inline int episodeListPositionForCurrent(const std::vector<EpisodeItem>& episodes, const std::string& current_vid,
                                         int fallback_vid_index_1based) {
    if (!current_vid.empty()) {
        for (size_t i = 0; i < episodes.size(); ++i) {
            if (episodes[i].vid == current_vid) return static_cast<int>(i);
        }
    }
    return episodeListPositionForVidIndex(episodes, fallback_vid_index_1based);
}

inline EpisodeNavResult findPlayableStep(const std::vector<EpisodeItem>& episodes, const std::string& current_vid,
                                         int current_vid_index, int delta) {
    EpisodeNavResult out;
    if (episodes.empty()) return out;
    const int pos = episodeListPositionForCurrent(episodes, current_vid, current_vid_index);
    if (pos < 0) {
        out.status = EpisodeNavStatus::NotFound;
        return out;
    }
    if (delta == 0) {
        const auto& cur = episodes[static_cast<size_t>(pos)];
        if (!episodeIsPlayable(cur)) {
            out.status = EpisodeNavStatus::NoPlayable;
            return out;
        }
        out.status = EpisodeNavStatus::Ok;
        out.target = {cur.vid_index, cur.vid, pos};
        return out;
    }
    if (delta > 0) {
        bool saw_later = false;
        for (int i = pos + 1; i < static_cast<int>(episodes.size()); ++i) {
            saw_later = true;
            const auto& ep = episodes[static_cast<size_t>(i)];
            if (!episodeIsPlayable(ep)) continue;
            out.status = EpisodeNavStatus::Ok;
            out.target = {ep.vid_index, ep.vid, i};
            return out;
        }
        out.status = saw_later ? EpisodeNavStatus::NoNextPlayable : EpisodeNavStatus::AtListEnd;
        return out;
    }
    for (int i = pos - 1; i >= 0; --i) {
        const auto& ep = episodes[static_cast<size_t>(i)];
        if (!episodeIsPlayable(ep)) continue;
        out.status = EpisodeNavStatus::Ok;
        out.target = {ep.vid_index, ep.vid, i};
        return out;
    }
    out.status = pos <= 0 ? EpisodeNavStatus::AtListEnd : EpisodeNavStatus::NoNextPlayable;
    return out;
}

inline EpisodeNavResult findNextPlayableForAuto(const std::vector<EpisodeItem>& episodes, const std::string& current_vid,
                                                int current_vid_index) {
    return findPlayableStep(episodes, current_vid, current_vid_index, 1);
}

}  // namespace hongguo
