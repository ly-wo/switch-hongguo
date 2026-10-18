#pragma once

#include <cstdint>
#include <string>

namespace hongguo::icons {

inline std::string utf8(uint32_t codepoint) {
    std::string out;
    if (codepoint <= 0x7F) {
        out.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | ((codepoint >> 6) & 0x1F)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | ((codepoint >> 12) & 0x0F)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }
    return out;
}

// Material Icons codepoints (font private-use).
inline constexpr uint32_t PLAY = 0xE037;
inline constexpr uint32_t PAUSE = 0xE034;
inline constexpr uint32_t SKIP_PREVIOUS = 0xE045;
inline constexpr uint32_t SKIP_NEXT = 0xE044;
inline constexpr uint32_t REPLAY_10 = 0xE059;
inline constexpr uint32_t FORWARD_10 = 0xE056;
inline constexpr uint32_t VOLUME_UP = 0xE050;
inline constexpr uint32_t VOLUME_OFF = 0xE04F;
inline constexpr uint32_t SPEED = 0xE425;
inline constexpr uint32_t ROTATE_RIGHT = 0xE41A;
inline constexpr uint32_t PLAYLIST_PLAY = 0xE05F;
inline constexpr uint32_t FULLSCREEN = 0xE5D0;
inline constexpr uint32_t FULLSCREEN_EXIT = 0xE5D1;
inline constexpr uint32_t SCREEN_LOCK = 0xE1BE;
inline constexpr uint32_t REFRESH = 0xE5D5;
inline constexpr uint32_t MORE_HORIZ = 0xE5D3;

}  // namespace hongguo::icons
