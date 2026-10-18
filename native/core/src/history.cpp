#include "hongguo/history.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>

#ifdef __SWITCH__
#include <sys/stat.h>
#endif

namespace hongguo {

static void ensureParentDir(const std::string& file_path) {
    const size_t slash = file_path.find_last_of('/');
    if (slash == std::string::npos) return;
    std::string dir = file_path.substr(0, slash);
#ifdef __SWITCH__
    char path[512];
    std::snprintf(path, sizeof(path), "%s", dir.c_str());
    for (char* p = path + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            mkdir(path, 0777);
            *p = '/';
        }
    }
    mkdir(path, 0777);
#else
    (void)dir;
#endif
}

WatchHistory::WatchHistory(const std::string& storage_path) : path_(storage_path) {
    ensureParentDir(path_);
    load();
}

void WatchHistory::reload() { load(); }

void WatchHistory::load() {
    entries_.clear();
    std::ifstream in(path_);
    if (!in) return;
    try {
        nlohmann::json j;
        in >> j;
        if (!j.is_array()) return;
        for (const auto& item : j) {
            HistoryEntry e;
            e.series_id = item.value("series_id", "");
            e.series_title = item.value("series_title", "");
            e.episode_index = item.value("episode_index", 0);
            e.vid = item.value("vid", "");
            e.cover = item.value("cover", "");
            e.updated_at = item.value("updated_at", 0LL);
            if (!e.series_id.empty()) entries_.push_back(std::move(e));
        }
    } catch (...) {
        entries_.clear();
    }
}

void WatchHistory::save() {
    ensureParentDir(path_);
    nlohmann::json j = nlohmann::json::array();
    for (const auto& e : entries_) {
        j.push_back({{"series_id", e.series_id},
                     {"series_title", e.series_title},
                     {"episode_index", e.episode_index},
                     {"vid", e.vid},
                     {"cover", e.cover},
                     {"updated_at", e.updated_at}});
    }
    std::ofstream out(path_);
    if (out) out << j.dump(2);
}

std::vector<HistoryEntry> WatchHistory::list() const { return entries_; }

void WatchHistory::push(const HistoryEntry& entry) {
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                  [&](const HistoryEntry& e) { return e.series_id == entry.series_id; }),
                   entries_.end());
    HistoryEntry e = entry;
    if (e.updated_at == 0)
        e.updated_at = std::chrono::duration_cast<std::chrono::seconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    entries_.insert(entries_.begin(), e);
    while (entries_.size() > 30) entries_.pop_back();
    save();
}

WatchHistory& defaultWatchHistory() {
    static WatchHistory* h = nullptr;
    if (!h) h = new WatchHistory("sdmc:/switch/.hongguo-native/history.json");
    return *h;
}

}  // namespace hongguo
