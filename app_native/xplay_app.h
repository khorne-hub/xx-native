// Crossplay with the MHGU port's players (Multiplayer > Play with MHGU players: mh4u-app.ini [Network] Crossplay, and the
// hub server of [Network] HubServer), as the runtime takes it at the start: MH4N_XPLAY and MH4N_XPLAY_SERVER (mhxn
// port/src/xx_xplay.cpp). Set by android_main.cpp and pc/pc_main.cpp before the game starts; a test's own environment
// (launch.txt's env=, the PC's variables) stays as it is. With it on, the game's hubs (Create / Search Hubs in the
// Gathering Hall's local play) go through the hub server's crossplay link, or straight on the same Wi-Fi, with MHGU's
// players and this app's who have it on, and the runtime keeps Health by hunters, Small monsters synced and Village quests in the Hub off (mhxn
// port/src/xx_online.cpp). Only XX 1.4 has it (game_features.h crossplay).
#pragma once

#include <strings.h>

#include <string>

#include "app_settings.h"
#include "game_features.h"
#include "game_versions.h"

// (the hub server's default, settings_panel.cpp's DEFAULT_HUB_SERVER, crossplay's too: a community server that lists every
// game's hubs, crossplay's link 0x3800 among them, as MHGU's port's default for crossplay, config.h XPLAY_DEFAULT_SERVER)
inline constexpr const char* kXplayDefaultServer = "meoli.viewdns.net";

// Whether this start plays with MHGU's players: the setting on, for a version that has crossplay
inline bool xplay_wanted(const GameVersion* version) {
    return game_features_of(version != nullptr ? version->key : nullptr).crossplay &&
           app_setting_bool("Network", "Crossplay", false);
}

// The hub server crossplay uses: [Network] HubServer's, the default one when it is empty; Off: none, the hubs on the
// local network only (mhxn port/src/xplink.c's LAN direct mode, which works beside a server too)
inline std::string xplay_server() {
    const std::string s = app_setting("Network", "HubServer");
    return s.empty() ? std::string(kXplayDefaultServer) : !strcasecmp(s.c_str(), "off") ? std::string("off") : s;
}
