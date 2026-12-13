// The app's interface (ui.h): Dear ImGui on SDL_Renderer, and on it the touch controls in the Monster Hunter style
// (touch.cpp, from the MHGU port) and the settings (settings_panel.cpp, from the MHGU port too). Everything here runs on
// the app's main thread.
#include "ui.h"

#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>
#ifdef MHXX_CJK_FREETYPE
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

#include "imgui.h"
#include "imgui_internal.h"  // (ImFontAtlasGetFontLoaderForStbTruetype: the app's own fonts keep ImGui's reader)
#ifdef MHXX_CJK_FREETYPE
#include "imgui_freetype.h"
#endif
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "game_keyboard.h"
#include "hunt_bars.h"
#include "quick_items.h"
#include "hunt_numbers.h"
#include "settings_panel.h"
#include "touch.h"
#include "town.h"
#ifndef __ANDROID__
#include "pc_input.h"  // (the PC's list of the controls: pc/pc_input.cpp)
#endif
#include "weapon_tree_ui.h"
#include "item_wheel_ui.h"

namespace {

SDL_Renderer* g_renderer = nullptr;
SDL_Window* g_window = nullptr;
UiInput g_input;
std::string g_ini;
bool g_settings_open = false;  // the settings panel is over the game

// The phone's own fonts (ImGui 1.92 draws them at any size, crisp): a bold sans for the letters and labels, a serif
// for titles, as the game's own. The first one found of each.
const char* first_font(std::initializer_list<const char*> paths) {
    for (const char* p : paths)
        if (access(p, R_OK) == 0) return p;
    return nullptr;
}

// (ui_want_cjk) XX v1.0's texts are Japanese, which the app's fonts have no letters for: the first time they are wanted,
// a font of the system's with them is merged into the app's own two (Fonts[0], and Fonts[1] the serif of the titles, as
// the tree's weapon name; ImGui 1.92 loads its glyphs as they are drawn), between two frames (the atlas is locked during
// one). The file is kept for the app's life (the atlas reads it as glyphs are wanted).
std::atomic<bool> g_cjk_wanted{false};
bool g_cjk_merged = false;
#ifdef MHXX_CJK_FREETYPE
// A phone: the font is drawn by FreeType (third_party/freetype, through ImGui's FreeType loader: the atlas's loader, set in
// ui_init, which only this font's source uses), which reads every outline Android's fonts have: TrueType, CFF and the
// CFF2 of the variable Noto Sans CJK newer systems carry (Android 14's moto g06 has no other), which ImGui's own reader
// can't draw (the Smithy's tree showed ??? and the health bars no names there). The font: the one the system's font list
// gives Japanese (its family with lang "ja", and its index in a collection), else the first of the usual names; one
// FreeType opens with Japanese letters in it. Mapped from the system's file, not read into memory (a CJK font is 15 to
// 30 MB; only the pages of the letters drawn are touched).
struct CjkFont {
    std::string path;
    int index;
};
// The system's Japanese font from a font list's XML (fonts.xml; font_fallback.xml on Android 15 and later): the first
// <font> of the first <family> whose lang has "ja" among its words, and its index attribute
bool cjk_from_font_list(const char* xml_path, CjkFont* out) {
    FILE* f = std::fopen(xml_path, "rb");
    if (f == nullptr) return false;
    std::string x;
    char buf[16384];
    for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) x.append(buf, n);
    std::fclose(f);
    auto attr = [](const std::string& tag, const char* name) -> std::string {
        const std::string key = std::string(" ") + name + "=\"";
        const std::size_t at = tag.find(key);
        if (at == std::string::npos) return {};
        const std::size_t v = at + key.size(), end = tag.find('"', v);
        return end == std::string::npos ? std::string() : tag.substr(v, end - v);
    };
    for (std::size_t at = 0; (at = x.find("<family", at)) != std::string::npos;) {
        const std::size_t tag_end = x.find('>', at), close = x.find("</family>", at);
        if (tag_end == std::string::npos || close == std::string::npos) return false;
        const std::string tag = x.substr(at, tag_end - at);
        at = close;
        std::string lang = " " + attr(tag, "lang") + " ";
        for (char& c : lang)
            if (c == ',') c = ' ';
        if (lang.find(" ja ") == std::string::npos && lang.find(" ja-") == std::string::npos) continue;
        const std::size_t font = x.find("<font", tag_end);
        if (font == std::string::npos || font > close) continue;
        const std::size_t font_end = x.find('>', font);
        if (font_end == std::string::npos) continue;
        const std::string font_tag = x.substr(font, font_end - font);
        std::size_t name = font_end + 1, name_end = x.find('<', name);
        if (name_end == std::string::npos) continue;
        while (name < name_end && std::isspace(static_cast<unsigned char>(x[name]))) ++name;
        while (name_end > name && std::isspace(static_cast<unsigned char>(x[name_end - 1]))) --name_end;
        if (name_end <= name) continue;
        out->path = "/system/fonts/" + x.substr(name, name_end - name);
        const std::string index = attr(font_tag, "index");
        out->index = index.empty() ? 0 : std::atoi(index.c_str());
        return true;
    }
    return false;
}
// Whether FreeType opens the face and finds Japanese letters in it (あ and 一); `why` says what it found
bool cjk_face_usable(const unsigned char* data, std::size_t size, int index, char* why, std::size_t why_size) {
    FT_Library lib = nullptr;
    if (FT_Init_FreeType(&lib) != 0) return std::snprintf(why, why_size, "FreeType didn't start"), false;
    FT_Face face = nullptr;
    const FT_Error e = FT_New_Memory_Face(lib, data, static_cast<FT_Long>(size), index, &face);
    bool ok = false;
    if (e != 0) {
        std::snprintf(why, why_size, "FreeType can't open it (error %d): passed over", e);
    } else {
        ok = FT_Select_Charmap(face, FT_ENCODING_UNICODE) == 0 && FT_Get_Char_Index(face, 0x3042) != 0 &&
             FT_Get_Char_Index(face, 0x4e00) != 0;
        std::snprintf(why, why_size, "%s, %s outlines%s", ok ? "Japanese letters" : "no Japanese letters",
                      FT_HAS_MULTIPLE_MASTERS(face) ? "variable" : "static", ok ? "" : ": passed over");
        FT_Done_Face(face);
    }
    FT_Done_FreeType(lib);
    return ok;
}
void merge_cjk() {
    if (g_cjk_merged || !g_cjk_wanted.load(std::memory_order_relaxed)) return;
    g_cjk_merged = true;
    std::vector<CjkFont> fonts;
    for (const char* list : {"/system/etc/font_fallback.xml", "/system/etc/fonts.xml"}) {
        CjkFont f;
        if (cjk_from_font_list(list, &f)) {
            fonts.push_back(f);
            std::fprintf(stderr, "[Info] App: Japanese letters: %s names %s (face %d)\n", list, f.path.c_str(), f.index);
            break;
        }
    }
    // (the usual names after it: Noto Sans CJK's first face is the Japanese one; Samsung's SECCJK; the older systems')
    for (const char* path : {"/system/fonts/NotoSansCJK-Regular.ttc", "/system/fonts/SECCJK-Regular.ttc",
                             "/system/fonts/NotoSansJP-Regular.otf", "/system/fonts/DroidSansJapanese.ttf",
                             "/system/fonts/DroidSansFallbackFull.ttf", "/system/fonts/DroidSansFallback.ttf",
                             "/system/fonts/NotoSerifCJK-Regular.ttc"})
        fonts.push_back(CjkFont{path, 0});
    ImGuiIO& io = ImGui::GetIO();
    ImFont* added = nullptr;
    std::string from;
    for (std::size_t k = 0; k < fonts.size() && added == nullptr; ++k) {
        const CjkFont& font = fonts[k];
        if (k > 0 && font.path == fonts[0].path && font.index == fonts[0].index) continue;  // (the list's, tried)
        const int fd = open(font.path.c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        struct stat st {};
        void* map = fstat(fd, &st) == 0 && st.st_size > 0
                        ? mmap(nullptr, static_cast<std::size_t>(st.st_size), PROT_READ, MAP_PRIVATE, fd, 0)
                        : MAP_FAILED;
        close(fd);
        if (map == MAP_FAILED) continue;
        const std::size_t size = static_cast<std::size_t>(st.st_size);
        char why[96];
        const bool usable = cjk_face_usable(static_cast<const unsigned char*>(map), size, font.index, why, sizeof why);
        std::fprintf(stderr, "[Info] App: Japanese letters: %s (face %d): %s\n", font.path.c_str(), font.index, why);
        if (!usable) {
            munmap(map, size);
            continue;
        }
        for (int i = 0; i < std::min(2, io.Fonts->Fonts.Size); ++i) {
            ImFontConfig cfg;
            cfg.MergeMode = true;
            cfg.DstFont = io.Fonts->Fonts[i];
            cfg.FontNo = font.index;
            cfg.FontDataOwnedByAtlas = false;  // (the mapping, kept for the app's life)
            // (no FontLoader: the atlas's, FreeType, ui_init)
            if (ImFont* f = io.Fonts->AddFontFromMemoryTTF(map, static_cast<int>(size), 0.f, &cfg)) added = f;
        }
        if (added != nullptr) from = font.path;
        else munmap(map, size);
    }
    std::fprintf(stderr, "[Info] App: Japanese letters %s%s\n", added ? "from " : "wanted, but no font of the system's has them",
                 from.c_str());
}
#else
// The PC: Windows' own Japanese fonts, TrueType outlines, which ImGui's own reader (stb_truetype) draws. Whether it can
// draw a font file's first face: TrueType outlines (glyf) or CFF ones (not a variable font's CFF2).
std::vector<unsigned char> g_cjk_data;
bool cjk_font_usable(const std::vector<unsigned char>& d) {
    auto u32 = [&](std::size_t at) -> std::uint32_t {
        return at + 4 <= d.size() ? (std::uint32_t(d[at]) << 24 | std::uint32_t(d[at + 1]) << 16 | std::uint32_t(d[at + 2]) << 8 | d[at + 3]) : 0;
    };
    std::size_t face = 0;
    if (d.size() >= 16 && std::memcmp(d.data(), "ttcf", 4) == 0) face = u32(12);  // (a collection: its first face)
    if (face + 12 > d.size()) return false;
    const std::size_t tables = std::size_t(d[face + 4]) << 8 | d[face + 5];
    for (std::size_t i = 0; i < tables && face + 12 + 16 * i + 4 <= d.size(); ++i) {
        const unsigned char* tag = d.data() + face + 12 + 16 * i;
        if (std::memcmp(tag, "glyf", 4) == 0 || std::memcmp(tag, "CFF ", 4) == 0) return true;
    }
    return false;
}
void merge_cjk() {
    if (g_cjk_merged || !g_cjk_wanted.load(std::memory_order_relaxed)) return;
    g_cjk_merged = true;
    const std::initializer_list<const char*> fonts = {"C:/Windows/Fonts/YuGothM.ttc", "C:/Windows/Fonts/meiryo.ttc",
                                                      "C:/Windows/Fonts/msgothic.ttc"};
    ImGuiIO& io = ImGui::GetIO();
    ImFont* added = nullptr;
    const char* cjk = nullptr;
    for (const char* path : fonts) {  // (the first one there whose outlines ImGui can read)
        if (access(path, R_OK) != 0) continue;
        FILE* f = std::fopen(path, "rb");
        if (f == nullptr) continue;
        std::fseek(f, 0, SEEK_END);
        const long size = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        g_cjk_data.clear();
        if (size > 0 && size < (64l << 20)) {
            g_cjk_data.resize(static_cast<std::size_t>(size));
            if (std::fread(g_cjk_data.data(), 1, g_cjk_data.size(), f) != g_cjk_data.size()) g_cjk_data.clear();
        }
        std::fclose(f);
        if (!g_cjk_data.empty() && cjk_font_usable(g_cjk_data)) {
            cjk = path;
            break;
        }
        std::fprintf(stderr, "[Info] App: Japanese letters: %s passed over (outlines ImGui can't read)\n", path);
        g_cjk_data.clear();
    }
    for (int i = 0; !g_cjk_data.empty() && i < std::min(2, io.Fonts->Fonts.Size); ++i) {
        ImFontConfig cfg;
        cfg.MergeMode = true;
        cfg.DstFont = io.Fonts->Fonts[i];
        cfg.FontDataOwnedByAtlas = false;  // (g_cjk_data's, shared)
        const int bytes = static_cast<int>(g_cjk_data.size());
        if (ImFont* font = io.Fonts->AddFontFromMemoryTTF(g_cjk_data.data(), bytes, 0.f, &cfg)) added = font;
    }
    std::fprintf(stderr, "[Info] App: Japanese letters %s%s\n", added ? "from " : "wanted, but no font of the system's has them",
                 added ? cjk : "");
}
#endif

// The town's list or large touch screen came up: what the fingers held on the touch controls lets go (their ups go to
// town.cpp now); the settings over them close the list
void town_watch() {
    static bool was = false;
    if (g_settings_open) town_close();
    if (g_settings_open) weapon_tree_close();  // (1.0.2: the Smithy's weapon tree, weapon_tree_ui.h: the same)
    const bool busy = town_busy() || weapon_tree_is_open();
    if (busy && !was) touch_reset();
    was = busy;
}

// Whether the window can take a frame of the menus now. SDL marks it minimized as the app goes to the background
// (another of the app's screens over the game, as the code builder's; the home screen; the screen off) for the one loop
// turn before it waits, and ImGui's SDL backend then gives a 0 x 0 display: the settings' sizes, made from the screen's,
// came out at 0 or below, and a section's name asked for at a size below 0 crashed ImGui's font atlas (a SIGSEGV in
// stbrp__skyline_find_best_pos, the settings open behind the builder: "the app closes at Translate the game's code
// (10 %)"). Nothing of the menus is drawn then; the next frame, back in front, is as before.
bool ui_drawable() {
    if (g_window == nullptr) return true;
    int w = 0, h = 0;
    const bool minimized = (SDL_GetWindowFlags(g_window) & SDL_WINDOW_MINIMIZED) != 0;
    const bool drawable = !minimized && SDL_GetWindowSize(g_window, &w, &h) && w > 0 && h > 0;
    static bool was = true;
    static int said = 0;
    if (drawable != was && said < 20) {  // (each change, the first 20 times)
        ++said;
        std::fprintf(stderr, "[Info] App: %s\n", drawable ? "the window is back: the menus drawn again"
                                                          : minimized ? "the window is minimized: no frame of the menus"
                                                                      : "the window has no size: no frame of the menus");
    }
    was = drawable;
    return drawable;
}

}  // namespace

void ui_init(SDL_Window* window, SDL_Renderer* renderer, const std::string& data_dir) {
    g_renderer = renderer;
    g_window = window;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    g_ini = data_dir + "/imgui.ini";
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;
    ImFontConfig cfg;
    cfg.SizePixels = 32.0f;
#ifdef MHXX_CJK_FREETYPE
    // (the atlas's loader FreeType, for the phone's Japanese font alone, merge_cjk; the app's own fonts keep ImGui's reader,
    // drawn as before)
    io.Fonts->SetFontLoader(ImGuiFreeType::GetFontLoader());
    cfg.FontLoader = ImFontAtlasGetFontLoaderForStbTruetype();
#endif
#ifdef _WIN32  // (the PC: Windows' own, Segoe UI's semibold and Georgia's bold)
    const char* sans = first_font({"C:/Windows/Fonts/seguisb.ttf", "C:/Windows/Fonts/segoeuib.ttf", "C:/Windows/Fonts/arialbd.ttf"});
    const char* serif = first_font({"C:/Windows/Fonts/georgiab.ttf", "C:/Windows/Fonts/georgia.ttf"});
#else
    const char* sans = first_font({"/system/fonts/SourceSansPro-SemiBold.ttf", "/system/fonts/Roboto-Medium.ttf",
                                   "/system/fonts/DroidSans-Bold.ttf", "/system/fonts/RobotoStatic-Regular.ttf",
                                   "/system/fonts/Roboto-Regular.ttf"});
    const char* serif = first_font({"/system/fonts/NotoSerif-Bold.ttf", "/system/fonts/NotoSerif-Regular.ttf"});
#endif
    ImFont* font = sans ? io.Fonts->AddFontFromFileTTF(sans, cfg.SizePixels, &cfg) : nullptr;
    if (!font) io.Fonts->AddFontDefaultVector(&cfg);
    if (serif) io.Fonts->AddFontFromFileTTF(serif, cfg.SizePixels, &cfg);  // (Fonts[1]: touch.cpp's titles)
    std::fprintf(stderr, "[Info] App: ImGui %s, font %s, titles %s\n", IMGUI_VERSION, sans ? sans : "ImGui's",
                 serif ? serif : "the same");
    ImGui::StyleColorsDark();
    ImGui::GetStyle().FontSizeBase = cfg.SizePixels;
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);
    touch_init(renderer, data_dir);
}

// (1.0.2, after tabarong's floating chat) The chat window afloat (settings_panel.h). A finger is the window's only on its
// controls - those reach Dear ImGui as its mouse, by hand; the mouse SDL makes of the fingers is left out meanwhile. A
// finger anywhere else goes past the settings to the touch controls and the game, as with the menu closed; while typing,
// such a tap closes the window and the phone's keyboard as well. A desktop's mouse the same way: a button pressed on the
// window's controls is the window's until it lets go, anywhere else the game's (typing: the window closes first), its other
// moves both's; the keys and the text are the game's - it goes on under the window - but while Say something is typed in
// it (a key's release both's, so nothing stays held). Routes:
enum { ROUTE_MENU, ROUTE_TAKEN, ROUTE_GAME, ROUTE_BOTH };
static SDL_FingerID g_chat_finger;
static bool g_chat_fingered, g_chat_mouse;
static int chat_float_event(const SDL_Event& e) {
    ImGuiIO& io = ImGui::GetIO();
    auto on_window = [&](float x, float y) {
        return io.DisplaySize.x > 0 && io.DisplaySize.y > 0 && settings_panel_chat_claims(x / io.DisplaySize.x, y / io.DisplaySize.y);
    };
    switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION:
        if (e.motion.which == SDL_TOUCH_MOUSEID) return ROUTE_TAKEN;  // (the mouse made of a finger: the fingers say)
        return g_chat_mouse ? ROUTE_MENU : ROUTE_BOTH;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.which == SDL_TOUCH_MOUSEID) return ROUTE_TAKEN;
        if (on_window(e.button.x, e.button.y)) {
            g_chat_mouse = true;
            return ROUTE_MENU;
        }
        if (settings_panel_chat_typing()) {
            settings_panel_chat_request(SETTINGS_CHAT_CLOSE);
            std::fprintf(stderr, "[input] a click away from the chat window while typing: it closes\n");
        }
        return ROUTE_GAME;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.which == SDL_TOUCH_MOUSEID) return ROUTE_TAKEN;
        if (g_chat_mouse) {
            g_chat_mouse = false;
            return ROUTE_MENU;
        }
        return ROUTE_BOTH;
    case SDL_EVENT_MOUSE_WHEEL:
        if (e.wheel.which == SDL_TOUCH_MOUSEID) return ROUTE_TAKEN;
        return on_window(e.wheel.mouse_x, e.wheel.mouse_y) ? ROUTE_MENU : ROUTE_GAME;
#ifndef __ANDROID__  // (a phone's keys - Back, its keyboard's - stay the menu's, as before)
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_TEXT_INPUT:
        return settings_panel_chat_typing() ? ROUTE_MENU : ROUTE_GAME;
    case SDL_EVENT_KEY_UP:
        return settings_panel_chat_typing() ? ROUTE_MENU : ROUTE_BOTH;
#endif
    case SDL_EVENT_FINGER_DOWN:
        if (e.tfinger.touchID == SDL_MOUSE_TOUCHID) return ROUTE_GAME;
        if (!g_chat_fingered && on_window(e.tfinger.x * io.DisplaySize.x, e.tfinger.y * io.DisplaySize.y)) {
            g_chat_fingered = true, g_chat_finger = e.tfinger.fingerID;
            io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
            io.AddMousePosEvent(e.tfinger.x * io.DisplaySize.x, e.tfinger.y * io.DisplaySize.y);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            return ROUTE_TAKEN;
        }
        if (settings_panel_chat_typing()) {
            settings_panel_chat_request(SETTINGS_CHAT_CLOSE);
            std::fprintf(stderr, "[touch] a tap away from the chat window while typing: it closes, the keyboard too\n");
        }
        return ROUTE_GAME;
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        if (!g_chat_fingered || e.tfinger.fingerID != g_chat_finger) return ROUTE_GAME;
        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
        if (e.type == SDL_EVENT_FINGER_CANCELED) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);  // (taken by the system: no tap)
        else io.AddMousePosEvent(e.tfinger.x * io.DisplaySize.x, e.tfinger.y * io.DisplaySize.y);
        if (e.type != SDL_EVENT_FINGER_MOTION) {
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);  // (the finger is gone: nothing stays hovered)
            g_chat_fingered = false;
        }
        return ROUTE_TAKEN;
    default:
        return ROUTE_MENU;
    }
}

// (1.0.2) the settings are up as a menu, the game's input theirs: the chat window afloat is none - the game and its
// controls go on under it -, but while Say something is typed in it (the keys are the text then)
bool ui_menu_up() {
    return g_settings_open && !(settings_panel_chat_floating() && !settings_panel_chat_typing());
}

bool ui_event(const SDL_Event& e, const UiScreens& screens) {
    // (1.0.2) the chat window afloat: whose each event is (chat_float_event) - taken here, the menu's as ever, past the
    // settings to the controls and the game, or both
    int route = ROUTE_MENU;
    if (g_settings_open && settings_panel_chat_floating()) {
        route = chat_float_event(e);
        if (route == ROUTE_TAKEN) return true;
    } else if (g_chat_fingered && (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) &&
               e.tfinger.fingerID == g_chat_finger) {  // (the window gone under the finger: let go of)
        g_chat_fingered = false;
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        return true;
    }
    // A press carries its place: when another screen of the app's came over the game (a file picker), ImGui's backend
    // forgot the mouse's place at the window's mouse-leave, and a tap where the last one was comes with no motion event,
    // so it landed nowhere (the Mods and Cheats pages' import rows took no second tap after a cancelled pick)
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP)
        ImGui::GetIO().AddMousePosEvent(e.button.x, e.button.y);
    if (route != ROUTE_GAME) ImGui_ImplSDL3_ProcessEvent(&e);
    if (settings_panel_thanks_event(e)) return true;  // (the thanks card takes everything while it shows)
#ifndef __ANDROID__
    if (pc_input_event(e)) return true;  // (the list of the controls, while it shows)
    // (the PC: the layout editor with the mouse's wheel, in the window's pixels as the fingers are, and Esc to cancel)
    if (!g_settings_open && touch_editing()) {
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE && !e.key.repeat && touch_edit_escape()) return true;
        if (e.type == SDL_EVENT_MOUSE_WHEEL && e.wheel.which != SDL_TOUCH_MOUSEID) {
            int ww = 0, wh = 0, pw = 0, ph = 0;
            SDL_GetWindowSize(g_window, &ww, &wh);
            SDL_GetRenderOutputSize(g_renderer, &pw, &ph);
            const float kx = ww > 0 ? (float)pw / ww : 1.f, ky = wh > 0 ? (float)ph / wh : 1.f;
            const int n = (int)e.wheel.integer_y * (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1);
            if (touch_edit_wheel(e.wheel.mouse_x * kx, e.wheel.mouse_y * ky, n)) return true;
        }
    }
#endif
    // the settings, while open, take the fingers, the controller and the keys (not their releases); closed, the Android
    // Back key or a controller's guide button opens them, as the settings button does (touch.cpp)
    if (route == ROUTE_MENU && settings_panel_event(e, g_settings_open)) return true;
    if (!g_settings_open && game_keyboard_event(e)) return true;  // (the phone's keyboard for the game's text)
    // (Android's Back, the key or the gesture: the town's list or large touch screen closes first, and the Smithy's
    // weapon tree)
    if (!g_settings_open && e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_AC_BACK && !e.key.repeat &&
        (item_wheel_back() || weapon_tree_back() || town_back()))
        return true;
    if (!g_settings_open && ((e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_AC_BACK && !e.key.repeat) ||
                             (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE))) {
        ui_open_settings();
        return true;
    }
    switch (e.type) {
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        touch_reset();  // (every finger gone: their ups will not come)
        return false;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        // (the town's list or its large touch screen: the touch controls are away, the module takes the fingers)
        if (item_wheel_is_open() && item_wheel_event(e)) return true;  // (1.2: the item wheel: its own fingers)
        if (weapon_tree_is_open()) return weapon_tree_event(e);  // (1.0.2: over everything but the settings)
        if (town_busy()) return town_event(e);
        return touch_event(e, screens);
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        return touch_pad_button(e);
    default:
        return false;
    }
}

void ui_frame(int width, int height, const UiScreens& screens, bool controller) {
    if (!ui_drawable()) {  // (going to the background: no frame of the menus, nothing held)
        g_input = UiInput{};
        return;
    }
    merge_cjk();  // (once, when wanted: before the frame locks the font atlas)
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    // this frame's buttons and sticks (the camera's turn adds up until ui_take_input hands it over)
    UiInput in;
    in.cam_yaw = g_input.cam_yaw, in.cam_pitch = g_input.cam_pitch;
    town_watch();
    // (under the settings: none; under the town's list and large touch screen neither: town.h. The chat window afloat is
    // no menu here: the game goes on under it with all of these, 1.0.2)
    const bool thanks = settings_panel_thanks_open();
    const bool menu = g_settings_open && !settings_panel_chat_floating();
    if (!menu && !thanks) hunt_numbers_draw(screens.top);  // (1.0.1: damage numbers, under the controls)
    if (!menu && !thanks) hunt_bars_draw(screens.top);     // (1.0.1: the monsters' health bars, the same)
    if (!menu && !thanks) quick_items_draw_stand_in();     // (1.0.1.1: the quick items' stand-in, the editor's)
    if (!menu && !town_busy() && !weapon_tree_is_open() && !thanks) touch_frame(width, height, screens, controller, in);
    if (!menu && !thanks) town_frame(width, height, controller);
    if (!menu && !thanks) weapon_tree_frame(width, height, controller);  // (1.0.2: the Smithy's weapon tree)
    if (!menu && !thanks) item_wheel_frame(width, height, screens.top);  // (1.2: the item wheel, over the controls)
    game_keyboard_frame(width, height, g_settings_open);
#ifndef __ANDROID__
    pc_input_frame(width, height);  // (the list of the controls; the first starts' line)
#endif
    settings_panel(&g_settings_open);  // (also the FPS counter, while it is on)
    g_input = in;
    ImGui::Render();
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), g_renderer);
}

void ui_want_cjk() {
    g_cjk_wanted.store(true, std::memory_order_relaxed);
}

void ui_redraw() {
    ImDrawData* d = ImGui::GetDrawData();
    if (ui_drawable() && d != nullptr && d->Valid) ImGui_ImplSDLRenderer3_RenderDrawData(d, g_renderer);
}

void ui_update(int width, int height, const UiScreens& screens, bool controller) {
    if (!ui_drawable()) {  // (as ui_frame)
        g_input = UiInput{};
        return;
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    UiInput in;
    in.cam_yaw = g_input.cam_yaw, in.cam_pitch = g_input.cam_pitch;
    town_watch();
    if ((!g_settings_open || settings_panel_chat_floating()) && !town_busy() && !weapon_tree_is_open() && !settings_panel_thanks_open())
        touch_frame(width, height, screens, controller, in);
    game_keyboard_frame(width, height, g_settings_open);
    settings_panel(&g_settings_open);
    g_input = in;
    ImGui::EndFrame();
}

UiInput ui_take_input() {
    UiInput out = g_input;
    g_input.cam_yaw = g_input.cam_pitch = 0;
    return out;
}

bool ui_bottom_wanted() {
    return touch_bottom_wanted();
}

void ui_set_bottom_default(bool shown) {
    touch_set_bottom_default(shown);
}

void ui_set_one_screen(bool on) {
    touch_set_one_screen(on);
}

void ui_toggle_bottom() {
    touch_toggle_bottom();
}

void ui_set_game_state(const UiGameState& state) {
    touch_set_game_state(state);
}

void ui_open_settings() {
    if (g_settings_open && settings_panel_chat_floating()) {  // (1.0.2: the settings button, the chat window afloat: the menu)
        settings_panel_chat_request(SETTINGS_CHAT_TO_MENU);
        return;
    }
    if (g_settings_open) return;
    g_settings_open = true;
    touch_reset();  // (what the fingers held lets go: the settings take the screen)
    std::fprintf(stderr, "[Info] App: settings\n");
}

bool ui_settings_open() {
    return g_settings_open;
}

void ui_shutdown() {
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}
