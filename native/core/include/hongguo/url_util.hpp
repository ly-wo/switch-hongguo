#pragma once

#include <string>

namespace hongguo {

bool isHongguoSiteUrl(const std::string& url);
std::string urlEncodePathSegment(const std::string& utf8);
std::string caBundlePath();

}  // namespace hongguo
