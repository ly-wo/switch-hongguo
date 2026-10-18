#pragma once

namespace hongguo::platform {

/** Returns false if app must not start Borealis (album/applet mode). */
bool ensureApplicationModeOrShowConsoleHelp();

}  // namespace hongguo::platform
