#pragma once

#include <string>

namespace hongguo {

/** Truncate to at most max_chars Unicode scalar boundaries (not bytes). */
inline std::string utf8TruncateChars(const std::string& s, size_t max_chars) {
    if (max_chars == 0) return {};
    size_t i = 0;
    size_t chars = 0;
    const size_t n = s.size();
    while (i < n && chars < max_chars) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        size_t step = 1;
        if (c < 0x80)
            step = 1;
        else if ((c & 0xE0) == 0xC0)
            step = 2;
        else if ((c & 0xF0) == 0xE0)
            step = 3;
        else if ((c & 0xF8) == 0xF0)
            step = 4;
        else
            break;
        if (i + step > n) break;
        i += step;
        ++chars;
    }
    return s.substr(0, i);
}

}  // namespace hongguo
