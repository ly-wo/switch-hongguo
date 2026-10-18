# Pinned native dependencies (build machine snapshot)

| Component | Source | Notes |
|-----------|--------|--------|
| borealis | `native/deps/borealis` (vendored) | wiliwili-yoga fork snapshot |
| cpr | `native/deps/cpr` (vendored) | mbedtls backend on Switch |
| pystring | `native/deps/pystring` | static lib |
| devkitPro toolchain | `/opt/devkitpro` | aarch64-none-elf-g++ (GCC 16.x observed) |
| switch-mpv / switch-ffmpeg / switch-curl | dkp pacman | via `pkg-config mpv` |
| CA bundle | curl.se `cacert.pem` | `native/resources/ssl/cacert.pem` |

Record git commits of vendored trees with: `git -C native/deps/borealis rev-parse HEAD` (when in a git worktree).
