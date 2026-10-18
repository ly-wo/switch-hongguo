#include "hongguo/log_sanitize.hpp"

#include "hongguo/native_log.hpp"

#include <cctype>
#include <cstring>
#include <string>

namespace hongguo {

static bool isSchemeAt(const std::string& s, size_t i) {
    if (i + 8 > s.size()) return false;
    return (s.compare(i, 7, "http://") == 0 || s.compare(i, 8, "https://") == 0);
}

static void redactUrlLike(std::string& s, size_t start) {
    size_t end = start;
    while (end < s.size() && !std::isspace(static_cast<unsigned char>(s[end])) && s[end] != '"' && s[end] != '\'' &&
           s[end] != ')' && s[end] != ']') {
        ++end;
    }
    const std::string raw = s.substr(start, end - start);
    s.replace(start, end - start, nativeLogRedactUrl(raw));
}

static bool headerNameEquals(const std::string& name, const char* lit) {
    const size_t n = std::strlen(lit);
    if (name.size() != n) return false;
    for (size_t i = 0; i < n; ++i) {
        if (std::tolower(static_cast<unsigned char>(name[i])) !=
            std::tolower(static_cast<unsigned char>(lit[i])))
            return false;
    }
    return true;
}

static bool isSensitiveHeaderName(const std::string& lower_name) {
    return headerNameEquals(lower_name, "cookie") || headerNameEquals(lower_name, "set-cookie") ||
           headerNameEquals(lower_name, "authorization") || headerNameEquals(lower_name, "proxy-authorization");
}

static void redactSensitiveHeadersInLine(std::string& line) {
    size_t pos = 0;
    while (pos < line.size()) {
        const size_t colon = line.find(':', pos);
        if (colon == std::string::npos) break;
        std::string name = line.substr(pos, colon - pos);
        name.erase(0, name.find_first_not_of(" \t"));
        name.erase(name.find_last_not_of(" \t") + 1);
        std::string lower;
        lower.reserve(name.size());
        for (char c : name) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        const size_t value_start = colon + 1;
        size_t value_end = line.size();
        if (isSensitiveHeaderName(lower)) {
            line.replace(value_start, value_end - value_start, " <redacted>");
            break;
        }
        pos = value_end;
        break;
    }
}

static void redactSensitivePair(std::string& s, const char* key) {
    const std::string needle = key;
    size_t pos = 0;
    while ((pos = s.find(needle, pos)) != std::string::npos) {
        const char c0 = pos > 0 ? s[pos - 1] : '\0';
        if (pos > 0 && !std::isspace(static_cast<unsigned char>(c0)) && c0 != ';' && c0 != ',') {
            pos += needle.size();
            continue;
        }
        size_t val = pos + needle.size();
        while (val < s.size() && (s[val] == ' ' || s[val] == '=')) ++val;
        size_t end = val;
        while (end < s.size() && s[end] != '\n' && s[end] != '\r') ++end;
        if (end > val) s.replace(val, end - val, "<redacted>");
        pos = end;
    }
}

std::string sanitizeMpvLogText(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    size_t line_start = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == '\n') {
            std::string line = text.substr(line_start, i - line_start);
            for (size_t j = 0; j < line.size(); ++j) {
                if (isSchemeAt(line, j)) redactUrlLike(line, j);
            }
            redactSensitiveHeadersInLine(line);
            redactSensitivePair(line, "Cookie:");
            redactSensitivePair(line, "cookie:");
            redactSensitivePair(line, "Set-Cookie:");
            redactSensitivePair(line, "set-cookie:");
            redactSensitivePair(line, "Authorization:");
            redactSensitivePair(line, "authorization:");
            redactSensitivePair(line, "Bearer ");
            redactSensitivePair(line, "token=");
            redactSensitivePair(line, "ttwid=");
            if (line.size() > 480) line.resize(477, '.');
            out.append(line);
            if (i < text.size()) out.push_back('\n');
            line_start = i + 1;
        }
    }
    if (out.size() > 480 * 8) out.resize(480 * 8 - 3, '.');
    return out;
}

}  // namespace hongguo
