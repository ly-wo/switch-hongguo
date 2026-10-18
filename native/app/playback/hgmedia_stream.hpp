#pragma once

#include <mpv/client.h>

#include <string>

namespace hongguo {

/** Register read-only hgmedia:// stream with libmpv (call after mpv_create, before loadfile). */
void installHgmediaMpvProtocol(mpv_handle* mpv);

/**
 * Map an https media URL (+ headers) to hgmedia://<id> for loadfile.
 * Returns empty string if registration fails or URL is not allowed.
 */
std::string registerHgmediaPlayUrl(const std::string& https_url, const std::string& referer,
                                   const std::string& user_agent);

void parseMpvLoadfileExtra(const std::string& extra, std::string& referer, std::string& user_agent);

}  // namespace hongguo
