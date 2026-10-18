#pragma once

#include <string>
#include <utility>

namespace hongguo {

enum class ScreenOrientationMode { Landscape, PortraitClockwise, PortraitCounterClockwise };

struct ScreenOrientationMetrics {
    float physical_width{1280.f};
    float physical_height{720.f};
    float logical_width{1280.f};
    float logical_height{720.f};
};

inline constexpr float kSwitchPhysicalWidth = 1280.f;
inline constexpr float kSwitchPhysicalHeight = 720.f;

ScreenOrientationMetrics metricsFor(ScreenOrientationMode mode);

/** Map a physical touch point (post windowScale) into logical UI coordinates. */
std::pair<float, float> mapPhysicalPointToLogical(ScreenOrientationMode mode, float physical_x, float physical_y);

/** Remap d-pad / keyboard navigation for the active orientation. */
void remapNavigation(ScreenOrientationMode mode, bool& up, bool& right, bool& down, bool& left);

/** Remap left stick axes into logical navigation space. */
void remapAnalog(ScreenOrientationMode mode, float& axis_x, float& axis_y);

bool parseScreenOrientationMode(const std::string& text, ScreenOrientationMode* out);
std::string screenOrientationModeToString(ScreenOrientationMode mode);
const char* screenOrientationModeLabel(ScreenOrientationMode mode);

class ScreenOrientationStore {
public:
    static constexpr const char* kDefaultPath = "sdmc:/switch/.hongguo-native/screen-orientation.txt";

    ScreenOrientationMode mode() const { return mode_; }
    void setMode(ScreenOrientationMode mode);
    void loadFromFile(const std::string& path = kDefaultPath);
    void saveToFile(const std::string& path = kDefaultPath) const;

private:
    ScreenOrientationMode mode_{ScreenOrientationMode::Landscape};
};

}  // namespace hongguo
