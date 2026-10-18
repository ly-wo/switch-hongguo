#pragma once

#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

namespace hongguo {

/** Extract `_ROUTER_DATA` / `window._ROUTER_DATA` JSON object from HTML. */
nlohmann::json readRouterData(const std::string& html);

}  // namespace hongguo
