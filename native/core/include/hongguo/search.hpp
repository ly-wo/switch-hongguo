#pragma once

#include "hongguo/types.hpp"

#include <nlohmann/json.hpp>
#include <string>
#include <unordered_set>

namespace hongguo {

void collectSeriesFromJson(const nlohmann::json& node, std::vector<CatalogItem>& out, std::unordered_set<std::string>& seen);

CatalogPage parseSearchHtml(const std::string& html, const std::string& source_url);

}  // namespace hongguo
