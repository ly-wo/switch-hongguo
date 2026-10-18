#pragma once

#include <string>
#include <vector>

namespace hongguo {

/** Linear scan for application/ld+json script bodies (no whole-page regex). */
std::vector<std::string> extractLdJsonBlocks(const std::string& html);

/** Find quoted JSON string value for key in HTML (episode list fields). */
std::string pickJsonStringLinear(const std::string& html, const std::string& key);

}  // namespace hongguo
