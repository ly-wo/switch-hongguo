#pragma once

#include <string>

namespace hongguo {

void nativeLogInit();
void nativeLog(const std::string& line);
/** Host + path without query; truncates long paths (no signed query tokens). */
std::string nativeLogRedactUrl(const std::string& url);

}  // namespace hongguo
