#pragma once

#include <string>

namespace hongguo {

/** Redact URLs, query strings, cookies, and bearer-like tokens for persistent logs. */
std::string sanitizeMpvLogText(const std::string& text);

}  // namespace hongguo
