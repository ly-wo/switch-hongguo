#pragma once

#include "hongguo/types.hpp"

#include <string>

namespace hongguo::ui {

void openMainTabs();
void openSeriesDetail(const std::string& series_id, const std::string& title_hint = "");
void openPlayer(const std::string& series_id, const std::string& series_title, const std::string& vid, int index,
                int total, const SeriesDetail* cached_detail = nullptr);
void pushScreenOrientationPicker();

}  // namespace hongguo::ui
