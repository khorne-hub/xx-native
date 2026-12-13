// MH4U for Android's side of the port's chat (app_native/chat/chat.h, the same files as MHGU's runtime/chat; the menu's
// Chat and Friends pages are settings_chat.inc's):
//   - the chat started with the app's interface: the room nickname for a name, chat.txt beside mh4u-app.ini, the app's
//     ChatSocket for the relays
//   - the room's chat as the chat's Room: the room's own chat (Azahar's, net_rooms.cpp), which an emulator's players in
//     the room read too. A line from it comes as "room:<nickname>" (the room says no more of who it is). Only with the
//     room chat on (off as it comes): off, the room's lines are not the chat's and show as in 0.1.9.3
//   - (1.2) a crossplay hub with the MHGU port's players (mhxn port/src/xx_xplay.cpp over xplink.c) is no room: its
//     lines go in the link's AUX frames as the MHGU port's hub lines go (its runtime/chat_port.cpp: the same "MHPC"
//     message, signed with the player's chat key and bound to the hub, here by its host's user id, the same in every game
//     of it); the host passes them on. A game of an older version passes over that frame: its players don't get them
//   - over the game: the chat button and the last lines (chat/chat_overlay.cpp), with this app's touch controls and menu
#include "chat_app.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "app_settings.h"
#include "app_version.h"
#include "chat/chat.h"
#include "chat/chat_crypto.h"
#include "chat/chat_overlay.h"
#include "chat/chat_text.h"
#include "game_features.h"
#include "imgui.h"
#include "mh4n/hubs.h"
#include "mh4n/rooms.h"
#include "net_rooms.h"
#include "settings_panel.h"
#include "touch.h"
#include "ui.h"
#include "xplink.h"  // (mhxn port/src: the crossplay hubs' link)

namespace rooms = mh4n::rooms;

namespace {
bool g_started;
bool in_room(const rooms::Status& st) { return st.state == rooms::State::Joined || st.state == rooms::State::Moderator; }
void chat_log(const char* s) { std::fprintf(stderr, "%s\n", s); }
// (1.0.2, tests: MH4U_CHAT_TEST=1 in launch.txt's env=) a room that isn't there to talk in, and lines in each chat as if
// they had come (chat::test_lines): the chat window's tabs and the lines beside the button with no one else
bool chat_test() {
    static int on = -1;
    if (on < 0) on = std::getenv("MH4U_CHAT_TEST") && std::atoi(std::getenv("MH4U_CHAT_TEST")) > 0;
    return on > 0;
}

// (1.2) the crossplay hub's lines. The message, as MHGU's: "MHPC", u8 version (1), u8 name bytes, u16 text bytes, i64
// unix time, the key (32), the signature (64), the name, the text (little endian)
constexpr std::uint8_t kLineVersion = 1;
constexpr std::size_t kLineHead = 4 + 1 + 1 + 2 + 8 + 32 + 64;
// The crossplay hub this game is in (its link up, a station of its own): its id for the lines, by its host's user id
std::string xplay_hub_id() {
    XplPeer host;
    if (xpl_state() != XPL_UP || xpl_station() < 0 || !xpl_peer(0, &host)) return std::string();
    char id[40];
    std::snprintf(id, sizeof id, "xplay-%016llx", static_cast<unsigned long long>(host.uid));
    return id;
}
bool xplay_say(const std::string& text) {
    const std::string id = xplay_hub_id();
    if (id.empty()) return false;
    std::string name = chat::name();
    if (name.size() > 64) name.resize(64);
    const std::int64_t at = static_cast<std::int64_t>(std::time(nullptr));
    std::uint8_t pub[32], sig[64];
    if (!chat::hub_sign(id, at, name, text, pub, sig)) return false;
    std::vector<std::uint8_t> m(kLineHead + name.size() + text.size());
    std::memcpy(&m[0], "MHPC", 4);
    m[4] = kLineVersion, m[5] = static_cast<std::uint8_t>(name.size());
    m[6] = static_cast<std::uint8_t>(text.size() & 255), m[7] = static_cast<std::uint8_t>(text.size() >> 8);
    for (int i = 0; i < 8; i++) m[8 + i] = static_cast<std::uint8_t>(static_cast<std::uint64_t>(at) >> (8 * i));
    std::memcpy(&m[16], pub, 32);
    std::memcpy(&m[48], sig, 64);
    std::memcpy(&m[kLineHead], name.data(), name.size());
    std::memcpy(&m[kLineHead + name.size()], text.data(), text.size());
    if (!xpl_send_aux(m.data(), static_cast<std::uint32_t>(m.size()))) return false;
    chat::hub_line(chatc::hex(pub, 32), name, text, true);
    return true;
}
// Each frame: the lines that came (the host has passed them on already), read only with the room's chat on
void xplay_lines() {
    std::uint8_t m[XPL_MAX_AUX];
    int from = 0, n;
    while ((n = xpl_recv_aux(&from, m, sizeof m)) >= 0) {
        if (n < static_cast<int>(kLineHead) || std::memcmp(m, "MHPC", 4) || m[4] != kLineVersion || !chat::hub_chat()) continue;
        const std::size_t nn = m[5], tn = m[6] | static_cast<std::size_t>(m[7]) << 8;
        if (kLineHead + nn + tn != static_cast<std::size_t>(n) || !tn || tn > 600) continue;
        std::int64_t at = 0;
        for (int i = 0; i < 8; i++) at |= static_cast<std::int64_t>(m[8 + i]) << (8 * i);
        const std::string name(reinterpret_cast<const char*>(m) + kLineHead, nn);
        const std::string text(reinterpret_cast<const char*>(m) + kLineHead + nn, tn);
        const std::string id = xplay_hub_id();
        if (id.empty() || !chat::hub_verify(id, at, name, text, m + 16, m + 48)) {
            std::fprintf(stderr, "[chat] a crossplay hub line whose signature fails: dropped\n");
            continue;
        }
        chat::hub_line(chatc::hex(m + 16, 32), name, text, false);
    }
}
}  // namespace

void chat_app_init() {
    if (g_started) return;
    g_started = true;
    chat::Port p;
    // (General's chat is the game's, both versions of XX together: "mhxx" or "mhgen", game_features.h. At most 8 letters:
    // what the others' chat keeps of it)
    p.game = content_title() == kTitleGen ? "mhgen" : "mhxx";
    p.app = MH4U_APP_NAME;
    p.java_class = "com/mh4u/port/ChatSocket";
    std::string ini = app_settings_path();
    size_t slash = ini.find_last_of('/');
    p.dir = slash == std::string::npos ? std::string(".") : ini.substr(0, slash);
    p.hub_up = [](std::string* label) {
        if (chat_test()) {  // (1.0.2, tests: a room that isn't there to talk in)
            if (label) *label = "test";
            return true;
        }
        const rooms::Status st = rooms::GetStatus();
        if (!in_room(st)) {
            if (xplay_hub_id().empty()) return false;  // (1.2: a crossplay hub)
            if (label) {
                XplPeer all[XPL_MAX_PEERS];
                *label = std::to_string(xpl_peers(all, XPL_MAX_PEERS));
            }
            return true;
        }
        if (label) *label = st.room.name;
        return true;
    };
    p.hub_send = [](const std::string& text) {  // (its line comes back through net_rooms.cpp)
        if (chat_test()) {  // (the room that isn't there: the line as said, nothing sent)
            chat::hub_line(chat::my_key(), chat::name(), text, true);
            return true;
        }
        if (!in_room(rooms::GetStatus())) return xplay_say(text);  // (1.2: a crossplay hub's, over its link)
        return net_say(text);
    };
    p.default_name = []() { return app_setting("Network", "Nick"); };
    p.log = chat_log;
    p.shown = [](const std::string& text) {  // (1.2: a line in Japanese - kana and kanji's lead bytes - gets the system's
        for (const unsigned char b : text)  // Japanese font into the app's, ui_want_cjk)
            if (b >= 0xe3 && b <= 0xe9) {
                ui_want_cjk();
                break;
            }
        return text;
    };
    chat::init(p);
    chat::test_shares(std::getenv("MH4U_TEST_CHAT_SHARE"));  // (tests)
    chat::OverlayPort o;
    o.controls_shown = []() { return touch_controls_shown(); };
    // (1.0.2, after tabarong's floating chat: with the chat window afloat the button stays, and a tap on it closes the
    // window; the lines beside it go while a menu of the game's is open, or the chat window is up)
    o.menu_open = []() { return ui_settings_open() && !settings_panel_chat_floating(); };
    o.lines_hidden = []() { return ui_settings_open() || touch_game_menu(); };
    o.open_chat = []() {
        if (ui_settings_open() && settings_panel_chat_floating()) {
            settings_panel_chat_request(SETTINGS_CHAT_CLOSE);
            return;
        }
        ui_open_settings();
        settings_panel_open_chat();
    };
    o.place = [](float* x, float* y, float* r) { return touch_chat_place(x, y, r); };  // (1.0.2: the editor places it)
    o.log = chat_log;
    chat::overlay_setup(o);
}

// The game's own step, as these games have it (XX: a village's Connect; Generations: the World Map's Hub, Multiplayer;
// then Local Play's Create Hub / Search Hubs, the Spanish patch's Conectar, Crear, Buscar sala de reun.; seen on phones by
// the online group), for the notices here and the Multiplayer pages
#define EN_GAME "in XX a village's Connect, in Generations the World Map's Hub and Multiplayer; under Local Play one hunter " \
                "picks Create Hub, the others Search Hubs and that hub"
#define ES_GAME "en el XX Connect en una aldea (Conectar con el parche en español), en Generations el Hub del mapa del " \
                "mundo y Multiplayer; en el juego local un cazador elige Create Hub (Crear) y los demás Search Hubs (Buscar " \
                "sala de reun.) y ese hub"

// S34: in a room, the step players miss (4u-native #45, Discord): the game's own Local Play in the Gathering Hall, with
// the room's chat on (both chats start off, and this notice with them: 0.1.9.3 had none)
void room_notice() {
    static bool was;
    const rooms::Status st = rooms::GetStatus();
    const bool now = in_room(st);
    if (now && !was && chat::hub_chat()) {
        if (mh4n::hubs::InHub(st) || (st.hosting && mh4n::hubs::GetHostStatus().active))  // (1.0.1: a hub is a room too)
            settings_panel_notice("In the hub. Now, in the game: " EN_GAME ". "
                                  "The chat button talks to the hub.",
                                  "Ya estás en el hub. Ahora, en el juego: " ES_GAME ". "
                                  "El botón del chat habla con el hub.");
        else
            settings_panel_notice("In the room. Now, in the game: " EN_GAME ". "
                                  "The chat button talks to the room.",
                                  "Ya estás en la sala. Ahora, en el juego: " ES_GAME ". "
                                  "El botón del chat habla con la sala.");
    }
    was = now;
}

void chat_app_frame() {
    if (!g_started) return;
    xplay_lines();
    // (both chats off, as they come: no room watched, no notice, nothing over the game; the room's own lines show with
    // Room messages over the game, as in 0.1.9.3 - settings_panel.cpp draw_notices)
    if (!chat::active()) {
        chat::overlay_frame();
        return;
    }
    chat::set_spanish(settings_spanish());
    chat::tick();
    if (chat_test()) chat::test_lines();  // (1.0.2, tests: MH4U_CHAT_TEST)
    room_notice();
    if (!chat::overlay_frame()) return;
    ImGuiIO& io = ImGui::GetIO();
    chat::overlay_draw(io.DisplaySize.x, io.DisplaySize.y);
}

bool chat_app_test() { return chat_test(); }

void chat_app_room_line(const std::string& nick, const std::string& text, bool mine) {
    if (!g_started) return;
    chat::hub_line(mine ? chat::my_key() : "room:" + nick, nick, text, mine);
}
