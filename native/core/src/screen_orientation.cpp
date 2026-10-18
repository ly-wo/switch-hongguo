#include "hongguo/screen_orientation.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

#ifdef __SWITCH__
#include <sys/stat.h>
#endif

namespace hongguo {

namespace {

std::string trimCopy(std::string s) {
    auto not_space = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

std::string lowerCopy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

ScreenOrientationMetrics metricsFor(ScreenOrientationMode mode) {
    ScreenOrientationMetrics m;
    m.physical_width = kSwitchPhysicalWidth;
    m.physical_height = kSwitchPhysicalHeight;
    if (mode == ScreenOrientationMode::Landscape) {
        m.logical_width = kSwitchPhysicalWidth;
        m.logical_height = kSwitchPhysicalHeight;
    } else {
        m.logical_width = kSwitchPhysicalHeight;
        m.logical_height = kSwitchPhysicalWidth;
    }
    return m;
}

std::pair<float, float> mapPhysicalPointToLogical(ScreenOrientationMode mode, float physical_x, float physical_y) {
    switch (mode) {
        case ScreenOrientationMode::Landscape:
            return {physical_x, physical_y};
        case ScreenOrientationMode::PortraitClockwise:
            return {kSwitchPhysicalHeight - physical_y, physical_x};
        case ScreenOrientationMode::PortraitCounterClockwise:
            return {physical_y, kSwitchPhysicalWidth - physical_x};
    }
    return {physical_x, physical_y};
}

void remapNavigation(ScreenOrientationMode mode, bool& up, bool& right, bool& down, bool& left) {
    const bool u = up;
    const bool r = right;
    const bool d = down;
    const bool l = left;
    switch (mode) {
        case ScreenOrientationMode::Landscape:
            return;
        case ScreenOrientationMode::PortraitClockwise:
            up = l;
            right = u;
            down = r;
            left = d;
            return;
        case ScreenOrientationMode::PortraitCounterClockwise:
            up = r;
            right = d;
            down = l;
            left = u;
            return;
    }
}

void remapAnalog(ScreenOrientationMode mode, float& axis_x, float& axis_y) {
    const float x = axis_x;
    const float y = axis_y;
    switch (mode) {
        case ScreenOrientationMode::Landscape:
            return;
        case ScreenOrientationMode::PortraitClockwise:
            // Jacobian of mapPhysicalPointToLogical CW: (lx,ly)=(H-py,px) => (dlx,dly)=(-dpy,dpx).
            axis_x = -y;
            axis_y = x;
            return;
        case ScreenOrientationMode::PortraitCounterClockwise:
            axis_x = y;
            axis_y = -x;
            return;
    }
}

bool parseScreenOrientationMode(const std::string& text, ScreenOrientationMode* out) {
    const std::string key = lowerCopy(trimCopy(text));
    if (key == "landscape" || key == "横屏") {
        *out = ScreenOrientationMode::Landscape;
        return true;
    }
    if (key == "portrait_cw" || key == "portrait-clockwise" || key == "竖屏(顺时针)") {
        *out = ScreenOrientationMode::PortraitClockwise;
        return true;
    }
    if (key == "portrait_ccw" || key == "portrait-counterclockwise" || key == "竖屏(逆时针)") {
        *out = ScreenOrientationMode::PortraitCounterClockwise;
        return true;
    }
    return false;
}

std::string screenOrientationModeToString(ScreenOrientationMode mode) {
    switch (mode) {
        case ScreenOrientationMode::Landscape:
            return "landscape";
        case ScreenOrientationMode::PortraitClockwise:
            return "portrait_cw";
        case ScreenOrientationMode::PortraitCounterClockwise:
            return "portrait_ccw";
    }
    return "landscape";
}

const char* screenOrientationModeLabel(ScreenOrientationMode mode) {
    switch (mode) {
        case ScreenOrientationMode::Landscape:
            return "横屏";
        case ScreenOrientationMode::PortraitClockwise:
            return "竖屏·顺时针";
        case ScreenOrientationMode::PortraitCounterClockwise:
            return "竖屏·逆时针";
    }
    return "横屏";
}

void ScreenOrientationStore::setMode(ScreenOrientationMode mode) { mode_ = mode; }

namespace {

bool ensureParentDirectory(const std::string& sd_path) {
#ifdef __SWITCH__
    std::string local = sd_path;
    if (local.rfind("sdmc:", 0) == 0) local = local.substr(5);
    for (size_t i = 1; i < local.size(); ++i) {
        if (local[i] != '/') continue;
        const std::string partial = local.substr(0, i);
        if (partial.empty()) continue;
        mkdir(partial.c_str(), 0777);
    }
    return true;
#else
    (void)sd_path;
    return true;
#endif
}

}  // namespace

void ScreenOrientationStore::loadFromFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) return;
    std::string line;
    if (!std::getline(in, line)) return;
    ScreenOrientationMode parsed;
    if (parseScreenOrientationMode(line, &parsed))
        mode_ = parsed;
    else
        mode_ = ScreenOrientationMode::Landscape;
}

void ScreenOrientationStore::saveToFile(const std::string& path) const {
    const size_t slash = path.find_last_of('/');
    if (slash != std::string::npos) ensureParentDirectory(path.substr(0, slash));
    std::ofstream out(path, std::ios::trunc);
    if (!out) return;
    out << screenOrientationModeToString(mode_) << '\n';
}

}  // namespace hongguo
