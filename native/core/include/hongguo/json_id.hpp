#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace hongguo {

inline std::optional<std::string> jsonIdString(const nlohmann::json& j, const char* key) {
    if (!j.is_object() || !j.contains(key)) return std::nullopt;
    const auto& v = j[key];
    if (v.is_string()) return v.get<std::string>();
    if (v.is_number_unsigned()) return std::to_string(v.get<uint64_t>());
    if (v.is_number_integer()) return std::to_string(static_cast<uint64_t>(v.get<int64_t>()));
    return std::nullopt;
}

inline bool jsonIdEquals(const nlohmann::json& j, const char* key, const std::string& expected) {
    auto got = jsonIdString(j, key);
    return got.has_value() && *got == expected;
}

}  // namespace hongguo
