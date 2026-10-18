#pragma once

#include <string>
#include <vector>

namespace hongguo {

struct HistoryEntry {
    std::string series_id;
    std::string series_title;
    int episode_index{0};
    std::string vid;
    std::string cover;
    int64_t updated_at{0};
};

class WatchHistory {
public:
    explicit WatchHistory(const std::string& storage_path);

    std::vector<HistoryEntry> list() const;
    void push(const HistoryEntry& entry);
    void reload();
    void save();

private:
    std::string path_;
    std::vector<HistoryEntry> entries_;
    void load();
};

/** Shared on-device watch history (single JSON file). */
WatchHistory& defaultWatchHistory();

}  // namespace hongguo
