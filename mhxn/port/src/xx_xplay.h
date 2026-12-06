// MHXX crossplay hubs (xx_xplay.cpp): the engine's P2P-library wrapper answered over the hub server's link 0x3800.
#pragma once

#include <functional>
#include <string>
#include <vector>

struct RCodeInfo;

namespace XxXplay {
bool Enabled();  // MH4N_XPLAY=1
/// The hub server's last answer was that it doesn't take the crossplay link (an older server that lists only MHGU's own
/// hubs), told apart from no answer: the app's Play with MHGU players row says so
bool ServerRefused();
/// (the app, each frame) whether the hub server may be asked: the notice about playing online was let go. Until the
/// app says yes, a crossplay hub or search stays on the local network (nobody saying anything, the test runner: yes)
void SetOnlineAllowed(bool yes);
/// (the app, each frame) a hub or a search stayed on the local network for the notice: true once, to show it
bool TakeOnlineNoticeWish();
/// (the app, each frame) a notice to show over the game, once: 0 none, 1 the hub server doesn't host crossplay hubs
int TakeNotice();
/// Sets the hooks (XX 1.4's "xt:" hook points); the number set.
int Install(const RCodeInfo& info, std::vector<std::string>& log, std::function<void(const std::string&)> logger);
}  // namespace XxXplay
