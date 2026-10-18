#pragma once

#include "hongguo/types.hpp"

#include <string>

namespace hongguo {

CatalogPage parseCatalogHtml(const std::string& html, const std::string& category, int page, const std::string& source_url);

CatalogPage parseRankHtml(const std::string& html, const std::string& rank_id, int page, const std::string& source_url);

}  // namespace hongguo
