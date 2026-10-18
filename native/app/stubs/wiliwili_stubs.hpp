#pragma once

#include <string>

namespace wiliwili_stub {

class ProgramConfig {
public:
    static ProgramConfig& instance() {
        static ProgramConfig cfg;
        return cfg;
    }
    std::string getConfigDir() const { return "sdmc:/switch/.hongguo-native"; }
    bool getBoolOption(int) const { return true; }
    int64_t getSettingItem(int, int64_t def) const { return def; }
};

class APPVersion {
public:
    static const char* getPackageName() { return "hongguo-native"; }
};

enum SettingItem { PLAYER_AUTO_PLAY = 0, DEACTIVATED_TIME = 1 };

}  // namespace wiliwili_stub

#define ProgramConfig wiliwili_stub::ProgramConfig
#define APPVersion wiliwili_stub::APPVersion
#define SettingItem wiliwili_stub::SettingItem
