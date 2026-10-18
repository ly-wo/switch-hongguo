#pragma once

#include "hongguo/types.hpp"

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace hongguo {

std::string normalizeVideoUrl(std::string raw);
bool contentUrlMatchesVid(const std::string& href, const std::string& vid);
bool matchesPlayerRef(const std::string& value, const std::string& actual_sid, const std::string& vid);
bool validatePlayerRouter(const nlohmann::json& data, const std::string& vid, const std::string& sid);

std::optional<PlayResult> parsePlayFromPlayerHtml(const std::string& html, const std::string& vid,
                                                  const std::string& sid);

SeriesDetail parseEpisodeListFromHtml(const std::string& html, const std::string& series_id);
std::string resolveSeriesIdInput(const std::string& input);

}  // namespace hongguo
