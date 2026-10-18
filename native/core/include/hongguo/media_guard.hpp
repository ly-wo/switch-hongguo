#pragma once

#include <string>

namespace hongguo {

/** Public http(s) media URLs only; rejects loopback and obvious private hosts. */
bool isPublicMediaUrl(const std::string& value);

}  // namespace hongguo
