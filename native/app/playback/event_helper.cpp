//
// Created by fang on 2024/1/10.
//

#include "event_helper.hpp"
#include "mpv_core.hpp"

MPVEvent *EventHelper::getMpvEvent() { return MPVCore::instance().getEvent(); }

CustomEvent *EventHelper::getCustomEvent() { return &customEvent; }

CustomEvent *EventHelper::getSearchEvent() { return &searchEvent; }