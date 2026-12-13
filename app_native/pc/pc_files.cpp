// MHXX for PC: what the Android app's Java screens do with files and folders (pc_app.h pc_files_action), on Windows: the
// system's file and folder dialogs (SDL's), then the same work as the Java side's on the dialog's own thread; what the
// player has to know comes back over the game (settings_panel_notice, on the main thread), in a question (a message box on
// the main thread) or, for what is applied before the game starts, in a message box then. The same rules, texts and file
// layouts as Android's:
//   - Log folder (Share log on Android): File Explorer on the program's folder, log.txt picked.
//   - Licenses: the licenses folder beside MHXX.exe, in File Explorer.
//   - Cheats and mods (ImportActivity.java): a .txt, or a mod's .zip or folder, into the user folder; the outcome in
//     import_result.txt, which content.cpp reads as on Android.
//   - The game folder's mods/ into the user folder's load/mods at each start (GameFolderActivity.syncMods).
//   - Saves (SaveActivity, SaveFolder, SaveFolderActivity): each game's extra data (XX's 00001971, Generations' 00001870:
//     user/system and system_backup). Import save and Save folder are staged and applied before the
//     game starts again (the game holds the save in memory and writes it at any moment), the replaced save copied to
//     save_backups first; Export save copies it into a folder of the player's.
//   - DLC and event quests (ExtraImportActivity, DlcImport): the DLC installed into the game's own folder at once, the
//     quest files staged and put into the extra data before the game starts again.
#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "common/utf8.h"
#include "pc_app.h"
#include "settings_panel.h"
#include "unzip.h"
#include "verify_files.h"

#include <windows.h>  // (last: its macros)
#include <commctrl.h>
#include <shellapi.h>
#include <wincodec.h>

namespace fs = std::filesystem;

namespace {

const char* const TITLES[] = {kPcSaveGames[0].title, kPcSaveGames[1].title};  // XX's and Generations' saves (pc_game.h)
const char* const ZEROS = "00000000000000000000000000000000";
std::string GameProgram();    // (the running game's title folder, as a mods folder names it: XX's, else Generations')
std::string UpdateProgram();  // (its update's: 0004000E...)
constexpr uint64_t kMaxCheats = 4u << 20, kQuestMax = 1u << 20;

// ---- paths and files (UTF-8 names, as everywhere in the program)
fs::path P(const std::string& utf8) { return mh4n::utf8::PathFromUtf8(utf8); }
std::string U(const fs::path& p) { return mh4n::utf8::PathToUtf8(p); }
std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
bool IsDir(const fs::path& p) {
    std::error_code ec;
    return fs::is_directory(p, ec);
}
bool IsFile(const fs::path& p) {
    std::error_code ec;
    return fs::is_regular_file(p, ec);
}
uint64_t SizeOf(const fs::path& p) {
    std::error_code ec;
    const auto n = fs::file_size(p, ec);
    return ec ? 0 : n;
}
fs::file_time_type TimeOf(const fs::path& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    return ec ? fs::file_time_type::min() : t;
}
void DeleteTree(const fs::path& p) {
    std::error_code ec;
    fs::remove_all(p, ec);
}
std::vector<fs::path> Kids(const fs::path& dir, bool dirs) {
    std::vector<fs::path> out;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (dirs ? it->is_directory(e2) : it->is_regular_file(e2)) out.push_back(it->path());
    }
    std::sort(out.begin(), out.end());
    return out;
}
std::string Name(const fs::path& p) { return U(p.filename()); }
// d's child named `name` in any capitals (a folder, or a file)
fs::path Child(const fs::path& d, const std::string& name, bool folder) {
    for (const fs::path& k : Kids(d, folder))
        if (Lower(Name(k)) == Lower(name)) return k;
    return {};
}
struct Fail {
    std::string code, detail;
};
// A file copied whole (beside its place first, then renamed; its date kept): throws Fail
void CopyChecked(const fs::path& src, const fs::path& dst) {
    std::error_code ec;
    fs::create_directories(dst.parent_path(), ec);
    fs::path tmp = dst;
    tmp += ".mh4u-copy";
    fs::remove(tmp, ec);
    if (!fs::copy_file(src, tmp, fs::copy_options::overwrite_existing, ec) || SizeOf(tmp) != SizeOf(src)) {
        fs::remove(tmp, ec);
        throw Fail{"unwritable", "couldn't copy " + U(src) + (ec ? ": " + ec.message() : "")};
    }
    fs::rename(tmp, dst, ec);  // (std::filesystem's rename replaces a file on Windows)
    if (ec) {
        fs::remove(tmp, ec);
        throw Fail{"unwritable", "couldn't replace " + U(dst)};
    }
    fs::last_write_time(dst, TimeOf(src), ec);
}
void CopyTree(const fs::path& from, const fs::path& to) {
    if (IsDir(from)) {
        std::error_code ec;
        fs::create_directories(to, ec);
        if (ec) throw Fail{"unwritable", "couldn't make " + U(to)};
        for (const fs::path& f : Kids(from, false)) CopyChecked(f, to / f.filename());
        for (const fs::path& d : Kids(from, true)) CopyTree(d, to / d.filename());
        return;
    }
    CopyChecked(from, to);
}
void WriteText(const fs::path& p, const std::string& text) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
}
std::string ReadText(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::string s((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}
std::vector<std::string> Lines(const fs::path& p) {
    std::vector<std::string> out;
    std::ifstream in(p);
    for (std::string l; std::getline(in, l);) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        out.push_back(l);
    }
    return out;
}
std::string Stamp(const char* format = "%Y-%m-%d_%H-%M-%S") {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &now);
    char b[64];
    std::strftime(b, sizeof b, format, &tm);
    return b;
}
void Log(const std::string& line) { std::fprintf(stderr, "[files] %s\n", line.c_str()); }
// A test's variable, as the process has it now (the restart hands the next stage's on: Restart)
std::string TestEnv(const char* name) {
    char v[1024];
    const DWORD n = GetEnvironmentVariableA(name, v, sizeof v);
    return n > 0 && n < sizeof v ? std::string(v, n) : std::string();
}
std::string OneLine(std::string s) {
    for (char& c : s)
        if (c == '\n' || c == '\r') c = ' ';
    return s;
}

// ---- the program's places (pc_app.h)
fs::path Home() { return P(pc_paths().home); }
fs::path User() { return P(pc_paths().user); }
fs::path ModsDir() { return User() / "load" / "mods"; }
fs::path SaveRoot() { return P(pc_paths().save_folder); }  // (the folder that holds sdmc/)
fs::path Backups() { return P(pc_paths().backups); }
fs::path Sdmc(const fs::path& root) { return root / "sdmc" / "Nintendo 3DS" / ZEROS / ZEROS; }
// A game's save by its title ("00197100"), else null
const PcSaveGame* SaveGame(const std::string& t) {
    for (const PcSaveGame& g : kPcSaveGames)
        if (t == g.title) return &g;
    return nullptr;
}
std::string ExtId(const std::string& t) { return SaveGame(t) != nullptr ? SaveGame(t)->ext : kPcSaveGames[0].ext; }
uint64_t SystemSize(const std::string& t) { return SaveGame(t) != nullptr ? SaveGame(t)->system_size : 0; }
std::string GameName(const std::string& t, bool es) {  // (a game's, by its title, for a message)
    return SaveGame(t) != nullptr ? SaveGame(t)->name : es ? "otro juego" : "another game";
}
// The game's extra data (the save is its user/system and system_backup) and the save's folder in it
fs::path ExtDir(const fs::path& root, const std::string& t) { return Sdmc(root) / "extdata" / "00000000" / ExtId(t); }
fs::path DataDir(const fs::path& root, const std::string& t) { return ExtDir(root, t) / "user"; }

// The game's program id from the game files' exheader (0: none)
uint64_t ProgramId() {
    std::ifstream in(P(pc_paths().game_files) / "exheader.bin", std::ios::binary);
    unsigned char e[0x208];
    if (!in.read(reinterpret_cast<char*>(e), sizeof e)) return 0;
    uint64_t id = 0;
    for (int i = 7; i >= 0; i--) id = (id << 8) | e[0x200 + i];
    return id;
}
// The game the program runs, as its save's places name it: the exheader's (an update's id counts as the game's), else the
// one with a save, else XX (SaveFolder.gameTitle)
std::string GameTitle() {
    const uint64_t id = ProgramId();
    char low[16];
    std::snprintf(low, sizeof low, "%08llx", static_cast<unsigned long long>(id & 0xffffffffull));
    if (((id >> 32) & ~0xEull) == 0x00040000ull)
        for (const char* t : TITLES)
            if (low == std::string(t)) return t;
    for (const char* t : TITLES)
        if (IsFile(DataDir(SaveRoot(), t) / "system")) return t;
    return TITLES[0];
}
std::string GameProgram() {
    char b[20];
    std::snprintf(b, sizeof b, "00040000%s", GameTitle().c_str());
    std::string t = b;
    for (char& c : t) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return t;
}
std::string UpdateProgram() {
    std::string t = GameProgram();
    t[7] = 'E';
    return t;
}

// ---- the main thread's: notices, questions, the restart
SDL_Window* GameWindow() {
    int n = 0;
    SDL_Window** list = SDL_GetWindows(&n);
    SDL_Window* w = list != nullptr && n > 0 ? list[0] : nullptr;
    SDL_free(list);
    return w;
}
bool Spanish() { return settings_spanish(); }
struct NoticeArg {
    std::string en, es;
    double seconds;
};
void SDLCALL NoticeOnMain(void* ud) {
    std::unique_ptr<NoticeArg> a(static_cast<NoticeArg*>(ud));
    settings_panel_notice(a->en, a->es, a->seconds);
}
// A notice over the game, from any thread
void Notice(const std::string& en, const std::string& es, double seconds = 10) {
    Log(en);
    SDL_RunOnMainThread(NoticeOnMain, new NoticeArg{en, es, seconds}, false);
}
struct AskArg {
    std::string title, text;
    std::vector<std::string> buttons;
    int answer = -1;
};
// Windows' task dialog (comctl32 6, MH4U.manifest): the question as Windows' own, its text wrapped and its buttons as wide
// as their words at any display scaling (SDL's box cut long ones short at 150 %); false when it can't be shown
bool TaskDialogAsk(AskArg* a) {
    using Fn = HRESULT(WINAPI*)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);
    static const Fn fn = reinterpret_cast<Fn>(
        reinterpret_cast<void*>(GetProcAddress(LoadLibraryW(L"comctl32.dll"), "TaskDialogIndirect")));
    if (fn == nullptr) return false;
    std::vector<std::wstring> labels;
    for (const std::string& b : a->buttons) labels.push_back(mh4n::utf8::ToWide(b));
    std::vector<TASKDIALOG_BUTTON> buttons;
    for (size_t i = 0; i < labels.size(); i++) buttons.push_back({static_cast<int>(100 + i), labels[i].c_str()});
    const std::wstring title = mh4n::utf8::ToWide(a->title), text = mh4n::utf8::ToWide(a->text);
    TASKDIALOGCONFIG c{};
    c.cbSize = sizeof c;
    if (SDL_Window* w = GameWindow())
        c.hwndParent = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    c.pszWindowTitle = L"" PC_GAME;
    c.pszMainInstruction = title.c_str();
    c.pszContent = text.c_str();
    c.pButtons = buttons.data();
    c.cButtons = static_cast<UINT>(buttons.size());
    c.nDefaultButton = 100;
    int pressed = 0;
    if (FAILED(fn(&c, &pressed, nullptr, nullptr))) return false;
    a->answer = pressed >= 100 && pressed < 100 + static_cast<int>(buttons.size()) ? pressed - 100
                                                                                  : static_cast<int>(buttons.size()) - 1;  // (Esc)
    return true;
}
void SDLCALL AskOnMain(void* ud) {
    auto* a = static_cast<AskArg*>(ud);
    if (TaskDialogAsk(a)) return;
    std::vector<SDL_MessageBoxButtonData> b;
    for (size_t i = 0; i < a->buttons.size(); i++) {
        SDL_MessageBoxButtonData d{};
        d.buttonID = static_cast<int>(i);
        d.text = a->buttons[i].c_str();
        if (i == 0) d.flags |= SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
        if (i + 1 == a->buttons.size()) d.flags |= SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
        b.push_back(d);
    }
    SDL_MessageBoxData m{};
    m.flags = SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    m.window = GameWindow();
    m.title = a->title.c_str();
    m.message = a->text.c_str();
    m.numbuttons = static_cast<int>(b.size());
    m.buttons = b.data();
    if (!SDL_ShowMessageBox(&m, &a->answer)) a->answer = -1;
}
// A question with buttons (the first one the default, the last one Esc's), on the main thread; the button chosen, -1 none.
// MH4U_TEST_ANSWER=<n> (a test) answers every question with button n, unasked; <n>;<m>;... one answer for each question
// in turn (the last one for every question after it)
int Ask(const std::string& title, const std::string& text, const std::vector<std::string>& buttons) {
    Log("asked: " + title + ": " + OneLine(text));
    if (std::string forced = TestEnv("MH4U_TEST_ANSWER"); !forced.empty()) {
        if (const size_t cut = forced.find(';'); cut != std::string::npos) {
            SetEnvironmentVariableA("MH4U_TEST_ANSWER", forced.c_str() + cut + 1);
            forced.resize(cut);
        }
        const int n = SDL_atoi(forced.c_str());
        Log("answered by MH4U_TEST_ANSWER: " + std::to_string(n));
        return n < static_cast<int>(buttons.size()) ? n : static_cast<int>(buttons.size()) - 1;
    }
    AskArg a{title, text, buttons};
    if (SDL_IsMainThread()) AskOnMain(&a);
    else SDL_RunOnMainThread(AskOnMain, &a, true);
    Log("answer: " + std::to_string(a.answer));
    return a.answer;
}
void SDLCALL RestartOnMain(void*) { pc_action("restartApp"); }
// The game closes and starts again (the program's restart: pc_main.cpp). Tests: MH4U_TEST_<X>_NEXT becomes MH4U_TEST_<X>
// for the program it starts, and _NEXT2 its _NEXT (ACTIONS, PICK, ANSWER: a test of an import and of its applying at the
// next start, or of a change and its undoing)
void Restart() {
    for (const char* x : {"ACTIONS", "PICK", "ANSWER"}) {
        const std::string now = std::string("MH4U_TEST_") + x, next = now + "_NEXT", next2 = now + "_NEXT2";
        const std::string v = TestEnv(next.c_str()), v2 = TestEnv(next2.c_str());
        if (v.empty() && v2.empty() && TestEnv(now.c_str()).empty()) continue;
        SetEnvironmentVariableA(now.c_str(), v.empty() ? nullptr : v.c_str());
        SetEnvironmentVariableA(next.c_str(), v2.empty() ? nullptr : v2.c_str());
        SetEnvironmentVariableA(next2.c_str(), nullptr);
    }
    SDL_RunOnMainThread(RestartOnMain, nullptr, false);
}

// The system's dialogs: the work goes on in `then` with the path picked, on a thread of its own. MH4U_TEST_PICK=<path>
// (a test; paths with ';' between: one for each dialog, in turn) answers the next dialog with that path, unshown
struct Dialog {
    std::function<void(const std::string&)> then;
};
void SDLCALL Picked(void* ud, const char* const* list, int) {
    std::shared_ptr<Dialog> d(static_cast<Dialog*>(ud));
    if (list == nullptr || list[0] == nullptr) return;  // (cancelled, or the dialog failed)
    const std::string picked = list[0];
    Log("picked: " + picked);
    std::thread([d, picked] { d->then(picked); }).detach();
}
// (1.1, A9) Several files at once (Button images: a set of pictures to share), each given to `each` one after the other
// on one thread, then `done` with how many went well of how many. MH4U_TEST_PICK (a test): the files, ';' between them
struct DialogMany {
    std::function<bool(const std::string&)> each;
    std::function<void(int, int)> done;
};
void SDLCALL PickedMany(void* ud, const char* const* list, int) {
    std::shared_ptr<DialogMany> d(static_cast<DialogMany*>(ud));
    if (list == nullptr || list[0] == nullptr) return;  // (cancelled, or the dialog failed)
    std::vector<std::string> picked;
    for (int i = 0; list[i]; i++) picked.push_back(list[i]);
    Log("picked: " + std::to_string(picked.size()) + " files");
    std::thread([d, picked] {
        int ok = 0;
        for (const std::string& p : picked) ok += d->each(p) ? 1 : 0;
        d->done(ok, (int)picked.size());
    }).detach();
}
void PickFiles(const SDL_DialogFileFilter* filters, int n, std::function<bool(const std::string&)> each,
               std::function<void(int, int)> done) {
    auto* d = new DialogMany{std::move(each), std::move(done)};
    const std::string forced = TestEnv("MH4U_TEST_PICK");
    if (!forced.empty()) {
        SetEnvironmentVariableA("MH4U_TEST_PICK", nullptr);
        std::vector<std::string> files;
        for (size_t at = 0, end; at <= forced.size(); at = end + 1) {
            end = forced.find(';', at);
            if (end == std::string::npos) end = forced.size();
            if (end > at) files.push_back(forced.substr(at, end - at));
        }
        std::vector<const char*> list;
        for (const std::string& f : files) list.push_back(f.c_str());
        list.push_back(nullptr);
        PickedMany(d, list.data(), 0);
        return;
    }
    SDL_ShowOpenFileDialog(PickedMany, d, GameWindow(), filters, n, nullptr, true);
}
bool TestPick(Dialog* d) {
    std::string forced = TestEnv("MH4U_TEST_PICK");
    if (forced.empty()) return false;
    const size_t cut = forced.find(';');
    SetEnvironmentVariableA("MH4U_TEST_PICK", cut == std::string::npos ? nullptr : forced.c_str() + cut + 1);
    if (cut != std::string::npos) forced.resize(cut);
    const char* list[] = {forced.c_str(), nullptr};
    Picked(d, list, 0);
    return true;
}
void PickFolder(std::function<void(const std::string&)> then) {
    auto* d = new Dialog{std::move(then)};
    if (!TestPick(d)) SDL_ShowOpenFolderDialog(Picked, d, GameWindow(), nullptr, false);
}
void PickFile(const SDL_DialogFileFilter* filters, int n, std::function<void(const std::string&)> then) {
    auto* d = new Dialog{std::move(then)};
    if (!TestPick(d)) SDL_ShowOpenFileDialog(Picked, d, GameWindow(), filters, n, nullptr, false);
}
// File Explorer on a folder, or on a file's folder with it picked. MH4U_TEST_NO_EXPLORER (a test) only logs it
void Explore(const fs::path& path, bool select) {
    const fs::path p = fs::path(path).make_preferred();  // (File Explorer's /select wants backslashes only)
    Log("File Explorer: " + U(p) + (select ? " (picked)" : ""));
    if (!TestEnv("MH4U_TEST_NO_EXPLORER").empty()) return;
    const std::wstring w = p.wstring();
    if (select) {
        const std::wstring args = L"/select,\"" + w + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
    } else {
        ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

// ---- cheats and mods (ImportActivity.java)
void ImportResult(const fs::path& dir, const std::string& text) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    WriteText(dir / "import_result.txt.tmp", text);
    fs::rename(dir / "import_result.txt.tmp", dir / "import_result.txt", ec);
}

void ImportCheats(const std::string& picked) {
    const fs::path dir = User() / "cheats", src = P(picked);
    std::string outcome;
    try {
        const uint64_t n = SizeOf(src);
        if (n > kMaxCheats) throw Fail{"too_large", std::to_string(n) + " bytes"};
        std::ifstream in(src);
        bool section = false;
        for (std::string l; !section && std::getline(in, l);) {
            while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
            while (!l.empty() && l.front() == ' ') l.erase(0, 1);
            section = l.size() > 2 && l.front() == '[' && l.back() == ']';
        }
        if (!section) throw Fail{"no_cheats", ""};
        CopyChecked(src, dir / "import.txt");
        outcome = "ok\n" + OneLine(Name(src)) + "\n";
    } catch (const Fail& f) {
        outcome = "error\n" + f.code + "\n" + OneLine(f.detail) + "\n";
    }
    ImportResult(dir, outcome);
    Log("cheats import from " + picked + ": " + OneLine(outcome));
}

bool IsTitle(const std::string& n) {
    if (n.size() != 16) return false;
    for (char c : n)
        if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    return true;
}
bool IsOurs(const std::string& n) {
    const std::string l = Lower(n);
    return l == Lower(GameProgram()) || l == Lower(UpdateProgram());  // (the running game's title folders)
}
bool IsModRoot(const fs::path& d) {
    for (const char* part : {"romfs", "romfs_ext", "exefs"})
        if (!Child(d, part, true).empty()) return true;
    for (const char* file : {"code.ips", "code.bps", "code.bin"})
        if (IsFile(d / file)) return true;
    return false;
}
const auto& ROMFS_TOP = kPcGameRomfsTop;  // (the game's RomFS top folders: pc_game.h)
fs::path FindGameFolders(const fs::path& d, int depth) {
    for (const char* top : ROMFS_TOP)
        if (!Child(d, top, true).empty()) return d;
    if (depth >= 3) return {};
    for (const fs::path& k : Kids(d, true))
        if (fs::path r = FindGameFolders(k, depth + 1); !r.empty()) return r;
    return {};
}
int Rank(const std::string& name) {
    const std::string l = Lower(name);
    return l == Lower(GameProgram()) ? 0 : l == Lower(UpdateProgram()) ? 1 : IsTitle(name) ? 3 : 2;
}
fs::path FindRoot(const fs::path& d, int depth) {
    if (IsModRoot(d)) return d;
    if (depth >= 4) return {};
    std::vector<fs::path> kids = Kids(d, true);
    std::stable_sort(kids.begin(), kids.end(), [](const fs::path& a, const fs::path& b) {
        const int ra = Rank(Name(a)), rb = Rank(Name(b));
        return ra != rb ? ra < rb : Lower(Name(a)) < Lower(Name(b));
    });
    for (const fs::path& k : kids)
        if (fs::path r = FindRoot(k, depth + 1); !r.empty()) return r;
    return {};
}
// The parts' names as the runtime reads them (RomFS/ -> romfs/, ExeFS/ -> exefs/, Code.ips -> code.ips)
void LowerParts(const fs::path& root) {
    std::vector<std::pair<fs::path, bool>> parts;
    std::error_code ec;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        parts.push_back({it->path(), it->is_directory(e2)});
    }
    for (const auto& [path, dir] : parts) {
        const std::string name = Name(path), low = Lower(name);
        const bool part = dir ? low == "romfs" || low == "romfs_ext" || low == "exefs"
                              : low == "code.ips" || low == "code.bps" || low == "code.bin";
        if (!part || low == name) continue;
        std::error_code e2;
        fs::rename(path, root / (".rename-" + low), e2);  // (two steps: Windows' names ignore capitals)
        if (!e2) fs::rename(root / (".rename-" + low), root / low, e2);
        if (e2) throw Fail{"unwritable", U(root / low)};
    }
}
bool ChangesCode(const fs::path& d) {
    for (const char* f : {"exefs/code.ips", "exefs/code.bps", "exefs/code.bin", "code.ips", "code.bps", "code.bin"})
        if (IsFile(d / f)) return true;
    return false;
}
std::string SafeName(const std::string& s) {
    std::string n;
    for (char c : s) {
        const unsigned char u = static_cast<unsigned char>(c);
        n += u < 0x80 && (std::isalnum(u) || std::strchr(" ._()[]+-", c) != nullptr) ? c : '_';
    }
    while (!n.empty() && (n.front() == '.' || n.front() == '_' || n.front() == ' ')) n.erase(0, 1);
    while (!n.empty() && n.back() == ' ') n.pop_back();
    if (n.size() > 60) n.resize(60);
    return n;
}
std::set<std::string> GameFolderMods() {
    std::set<std::string> out;
    for (const std::string& l : Lines(ModsDir() / ".from_game_folder")) {
        const std::string name = l.substr(0, l.find('\t'));
        if (!name.empty()) out.insert(name);
    }
    return out;
}
// A mod that changes the code starts off: load_order.txt gets "# off: <name>" unless it lists the name already
void KeepOff(const fs::path& mods, const std::string& name) {
    const fs::path list = mods / "load_order.txt";
    std::vector<std::string> lines = Lines(list);
    for (const std::string& l : lines)
        if (l == name || l == "# off: " + name) return;
    if (lines.empty()) lines.push_back("# Written by the app: the mods in load order, one per line; \"# off: name\" keeps one that is off.");
    lines.push_back("# off: " + name);
    std::string text;
    for (const std::string& l : lines) text += l + "\n";
    WriteText(list, text);
}
// A .zip unpacked into `to` (nothing outside it)
void Unpack(const std::string& zip, const fs::path& to) {
    Unzip z;
    if (unzip_open(&z, zip.c_str()) != UNZIP_OK) {
        unzip_close(&z);
        throw Fail{"not_zip", SDL_GetError()};
    }
    bool any = false;
    for (int i = 0; i < z.count; i++) {
        const UnzipEntry& e = z.entries[i];
        const std::string rel = e.name;
        bool bad = rel.empty() || rel[0] == '/' || rel.find(':') != std::string::npos;
        for (size_t at = 0; !bad;) {
            const size_t end = rel.find('/', at);
            if (rel.substr(at, end == std::string::npos ? std::string::npos : end - at) == "..") bad = true;
            if (end == std::string::npos) break;
            at = end + 1;
        }
        if (bad) continue;
        any = true;
        const fs::path out = to / P(rel);
        std::error_code ec;
        if (e.dir) {
            fs::create_directories(out, ec);
            continue;
        }
        fs::create_directories(out.parent_path(), ec);
        const UnzipResult r = unzip_extract(&z, i, U(out).c_str(), nullptr, nullptr);
        if (r != UNZIP_OK) {
            const std::string why = std::string(e.name) + ": " + SDL_GetError();
            unzip_close(&z);
            throw Fail{r == UNZIP_WRITE ? "unwritable" : "unreadable", why};
        }
    }
    unzip_close(&z);
    if (!any) throw Fail{"not_zip", ""};
}

void ImportMod(const std::string& picked, bool folder) {
    const fs::path mods = ModsDir(), tmp = mods / ".new";
    std::string outcome;
    try {
        std::error_code ec;
        DeleteTree(tmp);
        fs::create_directories(tmp, ec);
        if (ec) throw Fail{"unwritable", U(tmp)};
        std::string shown = Name(P(picked));
        if (folder) {
            CopyTree(P(picked), tmp);
        } else {
            if (Lower(shown).ends_with(".zip")) shown.resize(shown.size() - 4);
            Unpack(picked, tmp);
        }
        fs::path root = FindRoot(tmp, 0);
        if (root.empty()) {  // the game's own folders without a romfs/ around them: into one
            root = FindGameFolders(tmp, 0);
            if (root.empty()) throw Fail{"no_parts", ""};
            const fs::path romfs = root / ".romfs-new";
            fs::create_directories(romfs, ec);
            for (const char* top : ROMFS_TOP)
                if (fs::path g = Child(root, top, true); !g.empty()) {
                    fs::rename(g, romfs / g.filename(), ec);
                    if (ec) throw Fail{"unwritable", U(g)};
                }
            fs::rename(romfs, root / "romfs", ec);
            if (ec) throw Fail{"unwritable", U(romfs)};
            Log("mod import: the game's own folders put in a romfs/");
        }
        LowerParts(root);
        for (fs::path p = root; p != tmp && p.has_relative_path() && p != p.parent_path(); p = p.parent_path())
            if (IsTitle(Name(p)) && !IsOurs(Name(p))) throw Fail{"not_this_game", Name(p)};
        std::string name = SafeName(shown);
        if (name.empty() || IsTitle(name) || Lower(name) == "romfs" || Lower(name) == "exefs" || Lower(name) == "mods") {
            const std::string own = root == tmp ? "" : SafeName(Name(root));
            name = own.empty() || IsTitle(own) ? "Mod" : own;
        }
        const std::set<std::string> from_game = GameFolderMods();
        const std::string base = name;
        for (int i = 2; from_game.count(name) || Lower(name) == Lower(GameProgram()); i++) name = base + " (" + std::to_string(i) + ")";
        const bool code = ChangesCode(root);
        const fs::path to = mods / P(name);
        DeleteTree(to);  // (the same mod again: the new copy replaces it, its place and state kept)
        fs::rename(root, to, ec);
        if (ec) throw Fail{"unwritable", U(to)};
        if (code) KeepOff(mods, name);
        outcome = "ok\n" + name + "\n" + (code ? "1" : "0") + "\n";
    } catch (const Fail& f) {
        outcome = "error\n" + f.code + "\n" + OneLine(f.detail) + "\n";
    }
    DeleteTree(tmp);
    ImportResult(mods, outcome);
    Log("mod import from " + picked + ": " + OneLine(outcome));
}

// ---- saves (SaveActivity.java, SaveFolder.java): each game's extra data, extdata/00000000/<ext>/user/system (and
// system_backup, the game's own second copy), XX's and Generations' side by side in one save folder
struct SaveInfo {
    bool valid = false;
    int hunters = 0;
    uint64_t size = 0;  // (1.2: every file of its title folders and extra data)
    std::string names;  // (1.2: the hunters' names, from the system file)
    fs::file_time_type time = fs::file_time_type::min();
};
uint64_t TreeSize(const fs::path& p) {
    if (IsFile(p)) return SizeOf(p);
    uint64_t n = 0;
    for (const fs::path& f : Kids(p, false)) n += SizeOf(f);
    for (const fs::path& d : Kids(p, true)) n += TreeSize(d);
    return n;
}
// (1.2) The hunters' names in a system file (SaveFolder.hunterNames): each slot in use, its place at 0x10 + 4 x slot, its
// first 32 bytes UTF-8 up to a zero; "" when they don't read as names
std::string HunterNames(const fs::path& system) {
    std::ifstream in(system, std::ios::binary);
    unsigned char h[0x1C];
    if (!in.read(reinterpret_cast<char*>(h), sizeof h)) return "";
    const uint64_t size = SizeOf(system);
    std::string out;
    for (int k = 0; k < 3; k++) {
        if (h[4 + k] != 1) continue;
        const int o = 0x10 + 4 * k;
        const uint64_t at = h[o] | h[o + 1] << 8 | h[o + 2] << 16 | static_cast<uint64_t>(h[o + 3]) << 24;
        char name[33] = {};
        if (at < 0x1C || at + 32 > size || !in.seekg(static_cast<std::streamoff>(at)) || !in.read(name, 32)) {
            in.clear();
            continue;
        }
        std::string one(name);
        bool ok = !one.empty();
        for (unsigned char c : one) ok &= c >= 0x20;
        if (ok) out += (out.empty() ? "" : ", ") + one;
    }
    return out;
}
// The hunters in a system file (Game.hunters): its bytes 4 to 6 are the three slots' "in use" flags; 0 when they say
// anything else or the file can't be read
int Hunters(const fs::path& system) {
    std::ifstream in(system, std::ios::binary);
    unsigned char h[8] = {};
    if (!in.read(reinterpret_cast<char*>(h), sizeof h)) return 0;
    int n = 0;
    for (int i = 4; i < 7; i++) {
        if (h[i] == 1) n++;
        else if (h[i] != 0) return 0;
    }
    return n;
}
SaveInfo DescribeSave(const fs::path& root) {
    SaveInfo i;
    for (const char* t : TITLES) {
        const fs::path system = DataDir(root, t) / "system";
        if (SizeOf(system) != SystemSize(t)) continue;
        i.valid = true;
        i.time = std::max(i.time, TimeOf(system));
        i.hunters += Hunters(system);
        i.size += TreeSize(ExtDir(root, t));
        if (const std::string n = HunterNames(system); !n.empty()) i.names += (i.names.empty() ? "" : ", ") + n;
    }
    return i;
}
std::string SizeText(uint64_t b) {
    char s[32];
    if (b >= (1u << 20)) std::snprintf(s, sizeof s, "%.1f MB", b / 1048576.0);
    else std::snprintf(s, sizeof s, "%llu KB", static_cast<unsigned long long>(std::max<uint64_t>(1, (b + 1023) / 1024)));
    return s;
}
std::string When(fs::file_time_type t) {
    if (t == fs::file_time_type::min()) return "?";
    const auto sys = std::chrono::system_clock::now() +
                     std::chrono::duration_cast<std::chrono::system_clock::duration>(t - fs::file_time_type::clock::now());
    const std::time_t tt = std::chrono::system_clock::to_time_t(sys);
    std::tm tm{};
    localtime_s(&tm, &tt);
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M", &tm);
    return b;
}
std::string SaveLine(const SaveInfo& i, bool es) {
    if (!i.valid) return es ? "sin partida" : "no save";
    const std::string who = !i.names.empty() ? i.names
                            : es ? (i.hunters == 1 ? "1 cazador" : std::to_string(i.hunters) + " cazadores")
                                 : (i.hunters == 1 ? "1 hunter" : std::to_string(i.hunters) + " hunters");
    return who + (es ? " · guardada el " : " · saved ") + When(i.time) + " · " + SizeText(i.size);
}
// ---- 1.2: a file's CRC-32 (the copy checked, and the save's fingerprint)
uint32_t Crc32(const fs::path& p) {
    static uint32_t table[256];
    static const bool made = [] {
        for (uint32_t n = 0; n < 256; n++) {
            uint32_t c = n;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[n] = c;
        }
        return true;
    }();
    (void)made;
    std::ifstream in(p, std::ios::binary);
    uint32_t c = 0xFFFFFFFFu;
    std::vector<char> buf(1 << 16);
    while (in) {
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        for (std::streamsize i = 0; i < in.gcount(); i++) c = table[(c ^ static_cast<unsigned char>(buf[i])) & 0xFF] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}
// Every file of `from`'s tree is in `to`, the same bytes; throws Fail
void SameTree(const fs::path& from, const fs::path& to) {
    if (IsDir(from)) {
        for (const fs::path& f : Kids(from, false))
            if (Name(f)[0] != '.') SameTree(f, to / f.filename());
        for (const fs::path& d : Kids(from, true)) SameTree(d, to / d.filename());
        return;
    }
    if (!IsFile(to) || SizeOf(from) != SizeOf(to) || Crc32(from) != Crc32(to)) throw Fail{"unwritable", "the copy of " + U(from) + " differs"};
}
// A copy of the save of root in save_backups/<date>-<what>/<title>/extdata (each game's extra data whole)
fs::path Backup(const fs::path& root, const std::string& what) {
    fs::path keep = Backups() / (Stamp() + "-" + what);
    for (int n = 2; IsDir(keep); n++) keep = Backups() / (Stamp() + "-" + what + "-" + std::to_string(n));
    for (const char* t : TITLES)
        if (IsDir(ExtDir(root, t))) CopyTree(ExtDir(root, t), keep / t / "extdata");
    Log("the save of " + U(root) + " kept in " + U(keep));
    return keep;
}
void Swap(const fs::path& staged, const fs::path& place, const fs::path& aside) {
    std::error_code ec;
    fs::create_directories(place.parent_path(), ec);
    if (fs::exists(place, ec)) {
        fs::create_directories(aside.parent_path(), ec);
        fs::rename(place, aside, ec);
        if (ec) throw Fail{"unwritable", "couldn't move " + U(place) + " aside"};
    }
    fs::rename(staged, place, ec);
    if (ec) {
        std::error_code e2;
        if (fs::exists(aside, e2)) fs::rename(aside, place, e2);  // (the old one back)
        throw Fail{"unwritable", "couldn't put " + U(place) + " in place"};
    }
}
// The save of one root (the folder that holds sdmc/) into another, for each game it has: copied first into
// <to>/.mh4u-incoming (each file checked), then each game's extra data takes the old one's place by renames
void CopySave(const fs::path& from, const fs::path& to) {
    const fs::path incoming = to / ".mh4u-incoming", old = to / ".mh4u-old";
    DeleteTree(incoming);
    DeleteTree(old);
    std::vector<std::string> titles;
    for (const char* t : TITLES) {
        if (!IsFile(DataDir(from, t) / "system")) continue;
        titles.push_back(t);
        CopyTree(ExtDir(from, t), incoming / t / "extdata");
    }
    for (const std::string& t : titles) Swap(incoming / t / "extdata", ExtDir(to, t), old / t / "extdata");
    DeleteTree(incoming);
    DeleteTree(old);
    for (const std::string& t : titles) SameTree(ExtDir(from, t), ExtDir(to, t));  // (1.2: checked, every file the same bytes)
}

// ---- Import save: what a folder holds
struct Source {
    fs::path data, ext;  // data: the save's files' folder; ext: its whole extra data in an emulator's tree ("" the files alone)
    const PcSaveGame* game = nullptr;   // the game its system file is of, by its size
    const PcSaveGame* named = nullptr;  // the game its place names
    std::string label, problem;         // problem: why not ("" it can)
    int hunters = 0;
    fs::file_time_type time = fs::file_time_type::min();
};
// The save's files in dir by name (system, system_backup, in any letter case)
std::map<std::string, fs::path> SaveFiles(const fs::path& dir) {
    std::map<std::string, fs::path> m;
    for (const fs::path& f : Kids(dir, false)) {
        const std::string n = Lower(Name(f));
        for (const char* s : {"system", "system_backup"})
            if (n == s && !m.count(n)) m[n] = f;
    }
    return m;
}
const PcSaveGame* BySize(uint64_t size) {
    for (const PcSaveGame& g : kPcSaveGames)
        if (g.system_size == size) return &g;
    return nullptr;
}
// The game a folder's name says (lower case): its extra data's id, its title, a backup tool's folder for it (Checkpoint's
// "0x01971 ...", JKSM's by the game's name); null when it says none (Game.named)
const PcSaveGame* Named(const std::string& n) {
    for (const PcSaveGame& g : kPcSaveGames)
        if (n == g.ext || n == g.title || n.rfind(g.jksm, 0) == 0 || n.find(Lower(g.name)) != std::string::npos) return &g;
    return nullptr;
}
const PcSaveGame* TitleOf(const fs::path& dir) {
    int up = 0;
    for (fs::path d = dir; d.has_relative_path() && up < 8; d = d.parent_path(), up++) {
        if (const PcSaveGame* g = Named(Lower(Name(d)))) return g;
        if (d == d.parent_path()) break;
    }
    return nullptr;
}
// The whole extra data a save's user/ is in, in an emulator's tree (extdata/00000000/<its id>/user); else ""
fs::path ExtFor(const fs::path& data, const PcSaveGame* game) {
    const fs::path ext = data.parent_path(), all = ext.parent_path(), top = all.parent_path();
    if (game == nullptr || Name(data) != "user" || Lower(Name(ext)) != game->ext || Name(all) != "00000000" ||
        Lower(Name(top)) != "extdata")
        return {};
    return ext;
}
// The saves of an emulator's "Nintendo 3DS" folder: <id0>/<id1>/extdata/00000000/<id>/user, each game's
std::vector<fs::path> EmulatorSaves(const fs::path& n3ds) {
    std::vector<fs::path> out;
    for (const fs::path& id0 : Kids(n3ds, true))
        for (const fs::path& id1 : Kids(id0, true))
            for (const PcSaveGame& g : kPcSaveGames)
                if (const fs::path d = id1 / "extdata" / "00000000" / g.ext / "user"; IsFile(d / "system")) out.push_back(d);
    return out;
}
bool Under(const fs::path& p, const fs::path& dir) {
    const std::string a = Lower(U(p)), b = Lower(U(dir));
    return a.size() > b.size() && a.rfind(b, 0) == 0 && (a[b.size()] == '/' || a[b.size()] == '\\');
}
bool InUse(const fs::path& dir) { return Under(dir, User()) || Under(dir, SaveRoot()); }
std::string Problem(const Source& s, const fs::path& system, bool es) {
    if (InUse(s.data)) return es ? "Esa es la partida que el juego usa ahora." : "That is the save the game uses now.";
    const std::string sizes = std::string(kPcSaveGames[0].short_name) + " " + std::to_string(kPcSaveGames[0].system_size) +
                              ", " + kPcSaveGames[1].short_name + " " + std::to_string(kPcSaveGames[1].system_size);
    const uint64_t size = SizeOf(system);
    if (s.game == nullptr && size == kPcGuSaveSize)  // (the MHGU port's)
        return es ? "Esa es una partida del port de MHGU: estos juegos no pueden leerla así. Para traerla a XX usa Partida del "
                    "port del GU (en los ajustes, Sistema, Tu partida). No se cambió nada."
                  : "That is a save of the MHGU port: these games can't read it as it is. To bring it to XX use Save from the GU "
                    "port (in the settings, System, Your game). Nothing was changed.";
    if (s.game == nullptr)
        return es ? "El archivo system de esa carpeta tiene " + std::to_string(size) + " bytes, y el de una partida tiene siempre "
                    "lo mismo (" + sizes + "): no es una partida de estos juegos, o la copia está cortada o dañada. Cópiala otra "
                    "vez, con el juego o el emulador cerrado. No se cambió nada."
                  : "The system file in that folder is " + std::to_string(size) + " bytes, and a save's is always the same (" +
                        sizes + "): it isn't a save of these games, or the copy is cut short or damaged. Copy it again, with the "
                        "game or the emulator closed. Nothing was changed.";
    if (s.named != nullptr && s.named != s.game)
        return es ? std::string("El archivo system de esa carpeta es de una partida de ") + s.game->name + " (por su tamaño), "
                        "pero la carpeta dice " + s.named->name + ": revisa que sea la partida que quieres traer. No se cambió nada."
                  : std::string("The system file in that folder is a ") + s.game->name + " save (by its size), but the folder "
                        "says " + s.named->name + ": check that it is the save you want. Nothing was changed.";
    return "";
}
std::string Label(const Source& s, bool es) {
    const std::string p = U(s.data), low = Lower(p);
    std::string where = low.find("citra") != std::string::npos        ? "Citra"
                        : low.find("azahar") != std::string::npos     ? "Azahar"
                        : low.find("lime3ds") != std::string::npos    ? "Lime3DS"
                        : low.find("checkpoint") != std::string::npos ? "Checkpoint"
                        : low.find("jksm") != std::string::npos       ? "JKSM"
                                                                      : "";
    if (where.empty()) {
        size_t cut = low.find("/sdmc/");
        if (cut == std::string::npos) cut = low.find("\\sdmc\\");
        where = cut != std::string::npos ? p.substr(0, cut) : Name(s.data) == "user" ? U(s.data.parent_path()) : p;
    }
    std::string line = where + " · " + (s.game != nullptr ? s.game->short_name : (es ? "¿juego?" : "game?"));
    if (s.hunters > 0)
        line += " · " + std::to_string(s.hunters) + (es ? (s.hunters == 1 ? " cazador" : " cazadores") : (s.hunters == 1 ? " hunter" : " hunters"));
    return line + " · " + When(s.time);
}
bool Candidate(const fs::path& dir, bool es, Source* out) {
    const auto files = SaveFiles(dir);
    const auto system = files.find("system");
    if (system == files.end()) return false;
    Source s;
    s.data = dir;
    s.game = BySize(SizeOf(system->second));
    s.named = TitleOf(dir);
    s.ext = ExtFor(dir, s.game);
    s.hunters = s.game != nullptr ? Hunters(system->second) : 0;
    for (const auto& [n, f] : files) s.time = std::max(s.time, TimeOf(f));
    s.label = Label(s, es);
    s.problem = Problem(s, system->second, es);
    *out = s;
    return true;
}
void Collect(const fs::path& dir, int depth, std::vector<Source>& out, int& budget, bool es) {
    if (depth > 9 || --budget < 0 || out.size() > 40) return;
    if (Name(dir) == "Nintendo 3DS") {  // (an emulator's: straight to its games' extra data)
        for (const fs::path& d : EmulatorSaves(dir))
            if (Source s; Candidate(d, es, &s)) out.push_back(s);
        return;
    }
    if (Source s; Candidate(dir, es, &s)) {
        out.push_back(s);
        return;
    }
    for (const fs::path& k : Kids(dir, true)) {
        const std::string n = Name(k);
        if (n.empty() || n[0] == '.' || n == "content" || n == "cache" || n == "shaders") continue;
        Collect(k, depth + 1, out, budget, es);
    }
}
std::string NothingHere(const fs::path& dir, bool es) {
    bool ext = false, sav = false, zip = false;
    std::vector<fs::path> look{dir};
    for (size_t i = 0; i < look.size() && i < 400; i++) {
        if (Named(Lower(Name(look[i]))) != nullptr) ext = true;
        for (const fs::path& k : Kids(look[i], true))
            if (!Name(k).empty() && Name(k)[0] != '.' && look.size() < 400) look.push_back(k);
        for (const fs::path& f : Kids(look[i], false)) {
            const std::string fn = Lower(Name(f));
            if (fn.ends_with(".sav")) sav = true;
            if (fn.ends_with(".zip") || fn.ends_with(".7z") || fn.ends_with(".rar")) zip = true;
        }
    }
    if (ext)
        return es ? "Ahí están los datos extra del juego, pero sin su archivo system: no hay una partida guardada ahí. Si la "
                    "copiaste, cópiala otra vez entera (la carpeta user, con system y system_backup)."
                  : "That holds the game's extra data, but without its system file: there is no save in it. If you copied it, "
                    "copy it again whole (the user folder, with system and system_backup).";
    if (sav)
        return es ? "Ahí hay una imagen de partida (.sav): MHXX y MHGen no guardan así, sino en los datos extra de la tarjeta SD. "
                    "Respáldalos con Checkpoint o JKSM (extdata) en la consola e importa esa carpeta."
                  : "There's a raw save image there (.sav): MHXX and MHGen don't save like that, but in the SD card's extra data. "
                    "Back it up with Checkpoint or JKSM (extdata) on the console and import that folder.";
    const std::string base = es ? "En esa carpeta no hay una partida de MHXX ni de MHGen. Elige la que tiene el archivo system (una "
                                  "copia de los datos extra de Checkpoint o JKSM), o la carpeta sdmc de tu emulador."
                                : "There is no MHXX or MHGen save in that folder. Choose the one with the system file (a Checkpoint "
                                  "or JKSM extra data backup), or your emulator's sdmc folder.";
    return zip ? base + (es ? " Si tu partida está en un .zip, descomprímelo primero." : " If your save is in a .zip, unzip it first.") : base;
}

void ImportSave(const std::string& picked) {
    const bool es = Spanish();
    const std::string game = GameTitle();
    std::vector<Source> found;
    int budget = 4000;
    Collect(P(picked), 0, found, budget, es);
    const Source* best = nullptr;
    for (const Source& s : found)
        if (s.problem.empty() && (best == nullptr || s.time > best->time)) best = &s;
    if (best == nullptr && !found.empty()) best = &found[0];
    const fs::path staged = Home() / "save_import";
    std::string record = Stamp("%Y-%m-%d %H:%M:%S") + " chosen folder " + picked + ": ";
    const std::string cant = es ? "NO SE PUEDE IMPORTAR" : "IT CAN'T BE IMPORTED", ok = es ? "Entendido" : "OK";
    if (best == nullptr) {
        const std::string why = NothingHere(P(picked), es);
        WriteText(Home() / "save_import.txt", record + why + "\n");
        Ask(cant, why, {ok});
        return;
    }
    record += "from " + U(best->data) + " (" + best->label + "), the system file is " +
              (best->game ? std::string(best->game->short_name) + "'s" : std::string("neither game's")) + ", the place says " +
              (best->named ? best->named->short_name : "nothing of the game") + ", the game is " + game +
              (best->ext.empty() ? ", the save's files alone" : ", whole extra data " + U(best->ext));
    if (!best->problem.empty()) {
        WriteText(Home() / "save_import.txt", record + "\nrefused: " + best->problem + "\n");
        Ask(cant, best->problem, {ok});
        return;
    }
    const int sure = Ask(es ? "IMPORTAR PARTIDA" : "IMPORT SAVE",
                         (es ? "Se encontró: " : "Found: ") + best->label + "\n\n" +
                             (es ? "La partida actual queda guardada en save_backups antes de reemplazarla. El juego se reinicia: "
                                   "guarda antes lo que no quieras perder."
                                 : "The current save is kept in save_backups before it is replaced. The game restarts: save first "
                                   "if you have progress to keep."),
                         {es ? "Importar y reiniciar" : "Import and restart", es ? "Cancelar" : "Cancel"});
    if (sure != 0) return;
    DeleteTree(staged);
    const fs::path to = staged / best->game->title, ext = to / "extdata";
    std::string names;
    try {
        if (!best->ext.empty()) {  // (an emulator's tree: its whole extra data, the icon and the format record with it)
            CopyTree(best->ext, ext);
            WriteText(to / "whole", "");
            names = " the whole extra data";
        } else {
            for (const auto& [name, f] : SaveFiles(best->data)) {
                if (SizeOf(f) != best->game->system_size) continue;  // (a system_backup not whole: the game makes it again)
                CopyChecked(f, ext / "user" / name);
                names += " " + name + "=" + std::to_string(SizeOf(f));
            }
        }
        if (SizeOf(ext / "user" / "system") != best->game->system_size) throw Fail{"", "the system file didn't come whole"};
    } catch (const Fail& f) {
        DeleteTree(staged);
        WriteText(Home() / "save_import.txt", record + "\nnot copied: " + f.detail + "\n");
        Ask(es ? "NO SE IMPORTÓ LA PARTIDA" : "THE SAVE WASN'T IMPORTED",
            es ? "No se pudo copiar esa partida (" + f.detail + "). No se cambió nada." : "That save could not be copied (" + f.detail + "). Nothing was changed.",
            {ok});
        return;
    }
    WriteText(staged / "from.txt", best->label.substr(0, best->label.find(" · ")));
    WriteText(staged / "ready", "");
    WriteText(Home() / "save_import.txt", record + "\nstaged for " + best->game->short_name + ":" + names + "\n");
    Log("save import staged from " + U(best->data) + ": the game restarts");
    Restart();
}

// Before the game starts: the staged save in place of the current one (SaveActivity.applyPending): the staged extra
// data, with the current extra data's other files beside the save when only the save's files came. {title, text} or {}
std::pair<std::string, std::string> ApplySaveImport(bool es) {
    const fs::path staged = Home() / "save_import";
    if (!IsFile(staged / "ready")) return {};
    const fs::path root = SaveRoot(), from = staged / "root";
    const std::string where = ReadText(staged / "from.txt");
    int hunters = 0;
    std::vector<const PcSaveGame*> games;
    fs::path backup;
    std::string error;
    try {
        DeleteTree(from);
        for (const PcSaveGame& g : kPcSaveGames) {
            const fs::path src = staged / g.title / "extdata", system = src / "user" / "system";
            if (!IsFile(system)) continue;
            if (SizeOf(system) != g.system_size)
                throw Fail{"", es ? "su archivo system no está entero (" + std::to_string(SizeOf(system)) + " bytes)"
                                  : "its system file isn't whole (" + std::to_string(SizeOf(system)) + " bytes)"};
            const fs::path ext = ExtDir(from, g.title);
            CopyTree(src, ext);
            if (!IsFile(staged / g.title / "whole"))
                for (const fs::path& k : Kids(DataDir(root, g.title), false)) {
                    const std::string n = Name(k);
                    if (n == "system" || n == "system_backup" || n.empty() || n[0] == '.' || IsFile(ext / "user" / n)) continue;
                    CopyChecked(k, ext / "user" / n);  // (the current extra data's other files stay with it)
                }
            hunters += Hunters(system);
            games.push_back(&g);
        }
        if (games.empty()) throw Fail{"", es ? "no había nada preparado" : "nothing was staged"};
        if (DescribeSave(root).valid) backup = Backup(root, "import");
        CopySave(from, root);
        Log("save import applied in " + U(root) + (backup.empty() ? " (there was no save before)" : ", the old save kept in " + U(backup)));
    } catch (const Fail& f) {
        error = f.detail;
        Log("save import NOT applied, the save stays as it was: " + error);
    }
    DeleteTree(staged);
    if (!error.empty())
        return {es ? "NO SE IMPORTÓ LA PARTIDA" : "THE SAVE WASN'T IMPORTED",
                (es ? "No se pudo traer la partida: " : "The save couldn't be brought in: ") + error + ".\n\n" +
                    (es ? "Tu partida quedó como estaba. Puedes intentarlo otra vez en los ajustes (F1), Sistema, Tu partida, Importar partida."
                        : "Your save is as it was. You can try again in the settings (F1), System, Your game, Import save.")};
    std::string names;
    bool running = false;
    for (const PcSaveGame* g : games) {
        names += (names.empty() ? "" : " + ") + std::string(g->short_name);
        running = running || GameTitle() == g->title;
    }
    const std::string who = hunters == 0 ? ""
                            : es         ? (hunters == 1 ? " (1 cazador)" : " (" + std::to_string(hunters) + " cazadores)")
                                         : (hunters == 1 ? " (1 hunter)" : " (" + std::to_string(hunters) + " hunters)");
    const PcSaveGame* now = SaveGame(GameTitle());
    const std::string other = running || now == nullptr ? ""
                              : es ? " Es una partida de " + names + ": el juego la usa cuando corre ese juego (la de " +
                                         now->short_name + " no cambió)."
                                   : " It is a " + names + " save: the game uses it when it runs that game (" + now->short_name +
                                         "'s didn't change).";
    const std::string kept = backup.empty() ? ""
                             : es           ? "\n\nLa partida que tenías quedó guardada en " + U(backup) + "."
                                            : "\n\nThe save you had is kept in " + U(backup) + ".";
    return {es ? "PARTIDA IMPORTADA" : "SAVE IMPORTED",
            (es ? "Se trajo la partida de " + names + who : "The " + names + " save was brought in" + who) +
                (where.empty() ? "" : (es ? " desde " : " from ") + where) + "." + other + " " +
                (es ? "Elige tu cazador en la selección de personaje del juego." : "Pick your hunter on the game's Character Select.") + kept};
}

// Export save: a new folder "MHXX save <date>" in the one chosen, each game's extra data whole in Azahar's layout
// (sdmc/.../extdata/00000000/<id>/: user/ with the save, the format record, the icon, boss/)
void ExportSave(const std::string& picked) {
    const bool es = Spanish();
    const fs::path out = P(picked) / (PC_GAME " save " + Stamp());
    std::string users;
    try {
        for (const char* t : TITLES) {
            if (SizeOf(DataDir(SaveRoot(), t) / "system") != SystemSize(t)) continue;  // (none, or not whole)
            CopyTree(ExtDir(SaveRoot(), t), ExtDir(out, t));
            users += (users.empty() ? "" : (es ? " y " : " and ")) + std::string("extdata/00000000/") + ExtId(t) + "/user";
        }
        if (users.empty()) throw Fail{"", es ? "todavía no hay una partida" : "there is no save yet"};
    } catch (const Fail& f) {
        Ask(es ? "EXPORTAR PARTIDA" : "EXPORT SAVE", (es ? "No se pudo copiar: " : "Could not copy it: ") + f.detail, {es ? "Entendido" : "OK"});
        return;
    }
    Log("save export: " + U(out) + " (" + users + ")");
    Notice("Done: folder \"" + Name(out) + "\". For Azahar or Citra, copy its sdmc folder over the emulator's. For Checkpoint or "
           "JKSM, the files in its " + users + " folder are the extra data backup.",
           "Listo: carpeta \"" + Name(out) + "\". Para Azahar o Citra, copia su carpeta sdmc sobre la del emulador. Para "
           "Checkpoint o JKSM, los archivos de su carpeta " + users + " son la copia de los datos extra.", 14);
    Explore(out, false);
}

// ---- the MHGU port's saves (GuSave.java, GuSaveActivity.java): XX's system file to the GU's and back, the same game's
// save on the two consoles (MHXX_Android docs/xx-gu-saves.md). The GU's file is a 0x24-byte head and then XX's layout,
// with the chat phrases 104 bytes long instead of 60, one more byte of a GU-only setting and its own downloaded event
// quests (not carried). Generations' save is another one (refused).
namespace gu {
constexpr uint32_t XX_SIZE = 4726152, GU_SIZE = 5159100, GU_HEAD = 0x24, MARK = 0x36B2EE74, MARK_AT = 0x14, FORMAT = 0xC6,
                   CHAT_AT = 0x11D089, CHATS = 72 + 27, COMMON = 0x1C, COMMON_SAME = 0xB280 - 0x1C, TAIL = 2;
struct Layout {
    uint32_t size, box_b, slot0, slot, msg, equip_vtable;
};
constexpr Layout XX = {XX_SIZE, 0xB280, 0x126474, 0x11E7C0, 60, 0x00D18C28};
constexpr Layout GU = {GU_SIZE - GU_HEAD, 0xB281, 0x18CC78, 0x11F8C4, 104, 0x0193A514};
struct Result {
    std::vector<unsigned char> data;
    std::string hunters[3];  // ("" an empty slot)
    std::vector<std::string> left_out, left_out_es;
};
uint32_t U32(const std::vector<unsigned char>& b, size_t o) {
    return uint32_t(b[o]) | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24;
}
void Put32(std::vector<unsigned char>& b, size_t o, uint32_t v) {
    for (int i = 0; i < 4; i++) b[o + i] = static_cast<unsigned char>(v >> (8 * i));
}
bool IsGu(const std::vector<unsigned char>& f) { return f.size() == GU_SIZE && U32(f, MARK_AT) == MARK; }
std::string NameAt(const std::vector<unsigned char>& f, size_t at) {
    size_t n = 0;
    while (n < 32 && f[at + n] != 0) n++;
    std::string s(reinterpret_cast<const char*>(f.data() + at), n);
    return s.empty() ? "?" : s;
}
bool Check(const std::vector<unsigned char>& f, size_t at, const Layout& l) {
    bool ok = U32(f, at) == FORMAT && U32(f, at + 8) == COMMON && U32(f, at + 0xC) == l.box_b;
    for (uint32_t k = 0; k < 3; k++) ok = ok && U32(f, at + 0x10 + 4 * k) == l.slot0 + k * l.slot;
    for (int k = 0; k < 3; k++) ok = ok && (f[at + 4 + k] == 0 || f[at + 4 + k] == 1);
    return ok;
}
void Body(const std::vector<unsigned char>& s, size_t s_at, const Layout& S, std::vector<unsigned char>& d, size_t d_at,
          const Layout& D, Result& r) {
    const bool to_gu = &D == &GU;
    std::copy_n(s.begin() + s_at, 8, d.begin() + d_at);  // (the format word and the three slots' "in use" marks)
    Put32(d, d_at + 0x08, COMMON);
    Put32(d, d_at + 0x0C, D.box_b);
    for (uint32_t k = 0; k < 3; k++) Put32(d, d_at + 0x10 + 4 * k, D.slot0 + k * D.slot);
    std::copy_n(s.begin() + s_at + COMMON, COMMON_SAME, d.begin() + d_at + COMMON);  // (the shared part)
    if (!to_gu && s[s_at + 0xB280] != 0)
        r.left_out.push_back("a GU-only setting the GU sets again by itself"),
            r.left_out_es.push_back("un ajuste propio del GU, que el GU vuelve a poner solo");
    for (size_t i = s_at + S.box_b; i < s_at + S.slot0; i++)  // (the downloaded event quests: not carried)
        if (s[i] != 0) {
            r.left_out.push_back(to_gu ? "the event quests XX downloaded (the GU port takes them from the game's files)"
                                       : "the GU's downloaded event quests (XX keeps its own downloads)");
            r.left_out_es.push_back(to_gu ? "las misiones de evento que bajó XX (el port del GU las toma de los archivos del juego)"
                                          : "las misiones de evento bajadas del GU (XX guarda las suyas)");
            break;
        }
    int cut = 0;
    for (uint32_t k = 0; k < 3; k++) {
        const size_t a = s_at + S.slot0 + k * S.slot, b = d_at + D.slot0 + k * D.slot;
        std::copy_n(s.begin() + a, CHAT_AT, d.begin() + b);
        for (int i = 0; i < 7; i++) {  // (the summary's seven pieces of equipment: each game's own class mark)
            const size_t o = 0x10C + 0x2C * i;
            if (U32(s, a + o) == S.equip_vtable) Put32(d, b + o, D.equip_vtable);
        }
        for (uint32_t i = 0; i < CHATS; i++) {
            const size_t from = a + CHAT_AT + i * S.msg, to = b + CHAT_AT + i * D.msg;
            size_t n = 0;
            while (n < S.msg && s[from + n] != 0) n++;
            if (n > D.msg - 1) {  // (GU -> XX: a phrase longer than XX keeps, cut at a whole character)
                n = D.msg - 1;
                while (n > 0 && (s[from + n] & 0xC0) == 0x80) n--;
                cut++;
            }
            std::copy_n(s.begin() + from, n, d.begin() + to);
        }
        std::copy_n(s.begin() + a + CHAT_AT + CHATS * S.msg, TAIL, d.begin() + b + CHAT_AT + CHATS * D.msg);
        if (d[d_at + 4 + k] == 1) r.hunters[k] = NameAt(d, b);
    }
    if (cut > 0)
        r.left_out.push_back("the end of " + std::to_string(cut) + " chat phrase" + (cut == 1 ? "" : "s") + " longer than XX keeps"),
            r.left_out_es.push_back("el final de " + std::to_string(cut) + (cut == 1 ? " frase del chat más larga" : " frases del chat más largas") +
                                    " de lo que guarda XX");
}
// The conversions: "" or why not (English, Spanish)
std::pair<std::string, std::string> GuToXx(const std::vector<unsigned char>& f, Result* r) {
    if (!IsGu(f))
        return {"that isn't a save of the MHGU port (" + std::to_string(f.size()) + " bytes; its saves have " + std::to_string(GU_SIZE) +
                    " and a mark the game writes)",
                "eso no es una partida del port de MHGU (" + std::to_string(f.size()) + " bytes; las suyas tienen " +
                    std::to_string(GU_SIZE) + " y una marca que escribe el juego)"};
    if (!Check(f, GU_HEAD, GU))
        return {"its GU save has a layout this program doesn't know (it may be damaged): nothing was changed",
                "su partida del GU tiene una forma que el programa no conoce (puede estar dañada): no se cambió nada"};
    r->data.assign(XX_SIZE, 0);
    Body(f, GU_HEAD, GU, r->data, 0, XX, *r);
    return {};
}
std::pair<std::string, std::string> XxToGu(const std::vector<unsigned char>& f, Result* r) {
    if (f.size() != XX_SIZE || !Check(f, 0, XX))
        return {"that isn't a whole Monster Hunter XX save", "eso no es una partida entera de Monster Hunter XX"};
    r->data.assign(GU_SIZE, 0);
    Put32(r->data, 0x08, 4), Put32(r->data, 0x10, 0x14), Put32(r->data, MARK_AT, MARK), Put32(r->data, 0x18, 0x0C);
    Put32(r->data, 0x1C, GU.size);
    Body(f, 0, XX, r->data, GU_HEAD, GU, *r);
    return {};
}
// GU -> XX over an XX save already here: its downloaded event quests (the part all three hunters share) stay
bool KeepDownloads(std::vector<unsigned char>& xx_new, const std::vector<unsigned char>& xx_old) {
    if (xx_new.size() != XX_SIZE || xx_old.size() != XX_SIZE) return false;
    bool any = false;
    for (uint32_t i = XX.box_b; i < XX.slot0 && !any; i++) any = xx_old[i] != 0;
    if (any) std::copy(xx_old.begin() + XX.box_b, xx_old.begin() + XX.slot0, xx_new.begin() + XX.box_b);
    return any;
}
std::vector<unsigned char> Read(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::vector<unsigned char>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
std::string Names(const Result& r, bool es) {
    std::string s;
    for (const std::string& h : r.hunters)
        if (!h.empty()) s += (s.empty() ? "" : ", ") + h;
    return s.empty() ? (es ? "ninguno (la partida no tiene cazadores)" : "none (the save has no hunters)") : s;
}
std::string LeftOut(const Result& r, bool es) {
    const auto& l = es ? r.left_out_es : r.left_out;
    if (l.empty()) return es ? "No queda nada afuera de esta partida." : "Nothing of this save is left out.";
    std::string s = es ? "Queda afuera: " : "Left out: ";
    for (size_t i = 0; i < l.size(); i++) s += (i ? "; " : "") + l[i];
    return s + ".";
}
// The GU port's system file in a folder the player chose (its Export save's folder, or the GU's PC save/save_0), or the
// file itself; "" none
fs::path FindGuSystem(const fs::path& picked) {
    for (const fs::path& p : {picked, picked / "system", picked / "save" / "save_0" / "system", picked / "save_0" / "system"})
        if (IsFile(p) && SizeOf(p) == GU_SIZE) return p;
    return {};
}
}  // namespace gu

// Save from the GU port: its system file into XX's save, staged as Import save stages one (the game restarts, the
// current save kept in save_backups first)
void ImportGuSave(const std::string& picked) {
    const bool es = Spanish();
    const std::string title = es ? "PARTIDA DEL PORT DEL GU" : "SAVE FROM THE GU PORT", ok = es ? "Entendido" : "OK";
    const fs::path file = gu::FindGuSystem(P(picked));
    std::string record = Stamp("%Y-%m-%d %H:%M:%S") + " from the GU port: " + picked + ": ";
    if (file.empty()) {
        const std::string why = es ? "En esa carpeta no está la partida del port del GU: elige la carpeta que hizo su Exportar partida, "
                                     "o la carpeta save\\save_0 de su versión de PC (con su archivo system)."
                                   : "The GU port's save isn't in that folder: choose the folder its Export save made, or its PC "
                                     "version's save\\save_0 folder (with its system file).";
        WriteText(Home() / "save_import.txt", record + why + "\n");
        Ask(title, why, {ok});
        return;
    }
    gu::Result r;
    const auto refused = gu::GuToXx(gu::Read(file), &r);
    if (!refused.first.empty()) {
        WriteText(Home() / "save_import.txt", record + "refused: " + refused.first + "\n");
        Ask(title, es ? refused.second : refused.first, {ok});
        return;
    }
    std::string kept;
    if (const fs::path mine = DataDir(SaveRoot(), kPcSaveGames[0].title) / "system"; SizeOf(mine) == gu::XX_SIZE &&
                                                                                    gu::KeepDownloads(r.data, gu::Read(mine)))
        kept = es ? " Las misiones de evento que bajaste en XX se quedan." : " The event quests you downloaded in XX stay.";
    const SaveInfo now = DescribeSave(SaveRoot());
    const std::string keep = now.valid ? (es ? "Tu partida de ahora (" + SaveLine(now, true) + ") se guarda antes en save_backups."
                                             : "Your save now (" + SaveLine(now, false) + ") is kept in save_backups first.")
                                       : (es ? "Todavía no tenías una partida." : "You had no save yet.");
    if (Ask(es ? "¿TRAER ESTA PARTIDA?" : "BRING THIS SAVE IN?",
            (es ? "Cazadores que llegan: " : "Hunters coming in: ") + gu::Names(r, es) + "\n\n" + keep + "\n\n" +
                gu::LeftOut(r, es) + kept + (es ? "\n\nEl juego se reinicia y carga la partida." : "\n\nThe game starts again and loads the save."),
            {es ? "Traerla" : "Bring it in", es ? "Cancelar" : "Cancel"}) != 0)
        return;
    const fs::path staged = Home() / "save_import", user = staged / kPcSaveGames[0].title / "extdata" / "user";
    DeleteTree(staged);
    try {
        for (const char* name : {"system", "system_backup"}) {
            std::error_code ec;
            fs::create_directories(user, ec);
            std::ofstream o(user / name, std::ios::binary | std::ios::trunc);
            o.write(reinterpret_cast<const char*>(r.data.data()), static_cast<std::streamsize>(r.data.size()));
            o.close();
            if (!o || SizeOf(user / name) != r.data.size()) throw Fail{"unwritable", U(user / name)};
        }
    } catch (const Fail& f) {
        DeleteTree(staged);
        WriteText(Home() / "save_import.txt", record + "not staged: " + f.detail + "\n");
        Ask(title, es ? "No se pudo preparar la partida (" + f.detail + "). No se cambió nada."
                      : "The save couldn't be made ready (" + f.detail + "). Nothing was changed.", {ok});
        return;
    }
    WriteText(staged / "from.txt", es ? "el port del GU" : "the GU port");
    WriteText(staged / "ready", "");
    std::string left;
    for (const std::string& l : r.left_out) left += (left.empty() ? "" : "; ") + l;
    WriteText(Home() / "save_import.txt", record + "staged for MHXX from " + U(file) + ", hunters " + gu::Names(r, false) +
                                              ", left out: " + (left.empty() ? "nothing" : left) + "\n");
    Log("save from the GU port staged from " + U(file) + ": the game restarts");
    Restart();
}

// Save for the GU port: XX's save converted, in a new folder "MHGU_save_<date>" (system and system_backup) in the one
// chosen; XX's save doesn't change
void ExportGuSave(const std::string& picked) {
    const bool es = Spanish();
    const std::string title = es ? "PARTIDA PARA EL PORT DEL GU" : "SAVE FOR THE GU PORT", ok = es ? "Entendido" : "OK";
    const fs::path mine = DataDir(SaveRoot(), kPcSaveGames[0].title) / "system";
    gu::Result r;
    std::pair<std::string, std::string> refused = {"there is no XX save yet", "todavía no hay una partida de XX"};
    if (SizeOf(mine) == gu::XX_SIZE) refused = gu::XxToGu(gu::Read(mine), &r);
    if (!refused.first.empty()) {
        Ask(title, (es ? "No se pudo convertir: " + refused.second : "It couldn't be converted: " + refused.first) + ".", {ok});
        return;
    }
    const fs::path out = P(picked) / ("MHGU_save_" + Stamp());
    try {
        for (const char* name : {"system", "system_backup"}) {
            std::error_code ec;
            fs::create_directories(out, ec);
            std::ofstream o(out / name, std::ios::binary | std::ios::trunc);
            o.write(reinterpret_cast<const char*>(r.data.data()), static_cast<std::streamsize>(r.data.size()));
            o.close();
            if (!o || SizeOf(out / name) != r.data.size()) throw Fail{"unwritable", U(out / name)};
        }
    } catch (const Fail& f) {
        Ask(title, (es ? "No se pudo crear: " : "It couldn't be made: ") + f.detail + ".", {ok});
        return;
    }
    Log("save for the GU port: " + U(out) + ", hunters " + gu::Names(r, false));
    Notice("Done: folder " + Name(out) + " (hunters: " + gu::Names(r, false) + "). In the GU: Settings, Import save, and choose its "
           "system file.",
           "Listo: carpeta " + Name(out) + " (cazadores: " + gu::Names(r, true) + "). En el GU: Ajustes, Importar partida, y elige su "
           "archivo system.", 14);
    Explore(out, false);
}

constexpr const char* kKhornePort = "MHXX";      // (1.2, khorne-ports: this port's folder there, khorne_ports.inc)
constexpr const char* kMarker = ".mhxx-in-use";  // (the in-use mark: SaveFolder.java's MARKER)
constexpr const char* kMarkFile = "mhxx-in-use.txt";  // (1.2: the same, visible: SaveFolder.java's MARK_FILE)
#include "khorne_ports.inc"

// Save folder (SaveFolderActivity): a change waits in save_folder_pending.txt and is applied before the game starts again
void SaveFolderChosen(const std::string& picked) {
    const bool es = Spanish();
    const std::string title = es ? "CARPETA DE PARTIDAS" : "SAVE FOLDER", ok = es ? "Entendido" : "OK";
    fs::path to = P(picked);
    // (1.2) khorne-ports, or its folder for this port: as "Use khorne-ports" does (never a "<port> save" inside it)
    if (Lower(Name(to)) == kKhorne || (Lower(Name(to)) == Lower(kKhornePort) && Lower(Name(to.parent_path())) == kKhorne)) {
        KhorneAt(KhorneRootOf(to));
        return;
    }
    // (1.2) as Android's SaveFolder.resolve, so both use the same folder: one with the save in it as it is; else its
    // "<game> save" (made there when it isn't)
    if (!DescribeSave(to).valid && Lower(Name(to)) != Lower(PC_GAME " save")) to /= PC_GAME " save";
    if (Under(to, Home()) || Under(Home(), to) || Lower(U(to)) == Lower(U(Home()))) {
        Ask(title, es ? "Esa es la carpeta del programa (o la contiene). Elige otra." : "That is the program's own folder (or holds it). Choose another one.", {ok});
        return;
    }
    const fs::path probe = to / ".mh4u_write_test";
    WriteText(probe, "0");
    if (!IsFile(probe)) {
        Ask(title, es ? "El juego no puede escribir en esa carpeta. Elige otra." : "The game can't write in that folder. Choose another one.", {ok});
        return;
    }
    std::error_code ec;
    fs::remove(probe, ec);
    const SaveInfo there = DescribeSave(to), here = DescribeSave(SaveRoot());
    bool keep_folder = there.valid;
    if (there.valid && here.valid) {
        const int a = Ask(es ? "DOS PARTIDAS" : "TWO SAVES",
                          (es ? "Esa carpeta ya tiene una partida (" : "That folder has a save already (") + SaveLine(there, es) + ")" +
                              (es ? " y la que usas ahora es otra (" : " and the one you use now is another (") + SaveLine(here, es) + ").\n\n" +
                              (es ? "¿Cuál sigue? La otra queda en save_backups. El juego se reinicia."
                                  : "Which one goes on? The other one is kept in save_backups. The game restarts."),
                          {es ? "La de esa carpeta" : "That folder's", es ? "La de ahora" : "The one I use now", es ? "Cancelar" : "Cancel"});
        if (a != 0 && a != 1) return;
        keep_folder = a == 0;
    } else if (Ask(title,
                   (es ? "La partida se guardará en " : "The save will be kept in ") + U(to) + "." +
                       (here.valid && !there.valid ? (es ? " Tu partida se copia ahí." : " Your save is copied there.") : "") +
                       (there.valid ? (es ? " Se usa la partida que tiene." : " Its save is used.") : "") +
                       (es ? "\n\nEl juego se reinicia: guarda antes lo que no quieras perder." : "\n\nThe game restarts: save first if you have progress to keep."),
                   {es ? "Cambiar y reiniciar" : "Change and restart", es ? "Cancelar" : "Cancel"}) != 0) {
        return;
    }
    WriteText(Home() / "save_folder_pending.txt", "folder=" + U(to) + "\nkeep=" + (keep_folder ? "folder" : "device") + "\n");
    Restart();
}
void SaveFolderAction() {
    const bool es = Spanish();
    const std::string now = pc_paths().save_folder, own = pc_paths().own_saves;
    const bool chosen = Lower(now) != Lower(own);
    // (1.2) khorne-ports first, and Sync between devices
    const bool khorne = !UsesKhorne();
    std::vector<std::string> buttons;
    if (khorne) buttons.push_back(es ? "Usar khorne-ports (sincronizar)" : "Use khorne-ports (sync)");
    buttons.push_back(es ? "Elegir carpeta" : "Choose a folder");
    buttons.push_back(es ? "Sincronizar entre dispositivos" : "Sync between devices");
    if (chosen) buttons.push_back(es ? "Volver a la carpeta propia" : "Back to the game's own folder");
    buttons.push_back(es ? "Cancelar" : "Cancel");
    int a = Ask(es ? "CARPETA DE PARTIDAS" : "SAVE FOLDER",
                (es ? "La partida está en " : "The save is kept in ") + now + " (" + SaveLine(DescribeSave(SaveRoot()), es) + ").\n\n" +
                    (es ? "Puedes elegir otra carpeta, por ejemplo una que una app de sincronización comparte con tus otros "
                          "equipos. Nada se pisa sin preguntar: la partida que no sigue queda en save_backups."
                        : "You can choose another folder, for example one a sync app shares with your other devices. Nothing is "
                          "overwritten without asking: the save that doesn't go on is kept in save_backups.") +
                    (khorne ? (es ? "\n\nkhorne-ports: una carpeta para las partidas de todos los ports de KHORNE, con una carpeta por "
                                    "juego, para sincronizar con tu nube."
                                  : "\n\nkhorne-ports: one folder for the saves of every KHORNE port, a folder for each game, to sync "
                                    "with your cloud.")
                            : (es ? "\n\nEstá en khorne-ports: sincroniza esa carpeta para llevarla a tus otros dispositivos."
                                  : "\n\nIt is in khorne-ports: sync that folder to take it to your other devices.")),
                buttons);
    if (khorne && a == 0) {
        KhorneAction();
        return;
    }
    if (khorne && a > 0) a--;  // (the buttons as before: Choose a folder, then Sync between devices, then Back)
    if (a == 1) {
        SyncHelp();
        return;
    }
    if (a == 2) a = chosen ? 1 : -1;
    else if (a > 2) a = -1;
    if (a == 0) {
        SDL_RunOnMainThread([](void*) { PickFolder(SaveFolderChosen); }, nullptr, false);
    } else if (chosen && a == 1) {
        const SaveInfo there = DescribeSave(SaveRoot()), here = DescribeSave(P(own));
        bool keep_folder = there.valid;
        if (there.valid && here.valid) {
            const int b = Ask(es ? "DOS PARTIDAS" : "TWO SAVES",
                              (es ? "La carpeta propia tiene otra partida (" : "The game's own folder has another save (") + SaveLine(here, es) + ").\n\n" +
                                  (es ? "¿Cuál sigue? La otra queda en save_backups." : "Which one goes on? The other one is kept in save_backups."),
                              {es ? "La de la carpeta elegida" : "The chosen folder's", es ? "La de la carpeta propia" : "The own folder's",
                               es ? "Cancelar" : "Cancel"});
            if (b != 0 && b != 1) return;
            keep_folder = b == 0;
        }
        WriteText(Home() / "save_folder_pending.txt", std::string("folder=\nkeep=") + (keep_folder ? "folder" : "device") + "\n");
        Restart();
    }
}
// Before the game starts (SaveFolder.applyPending): "" or why not
std::string ApplySaveFolder() {
    const fs::path pend = Home() / "save_folder_pending.txt";
    if (!IsFile(pend)) return "";
    std::map<std::string, std::string> k;
    for (const std::string& l : Lines(pend))
        if (const size_t eq = l.find('='); eq != std::string::npos) k[l.substr(0, eq)] = l.substr(eq + 1);
    const bool keep_folder = k["keep"] == "folder";
    const fs::path from = SaveRoot(), own = P(pc_paths().own_saves);
    std::string error;
    try {
        if (!k["folder"].empty()) {
            const fs::path to = P(k["folder"]);
            std::error_code ec;
            fs::create_directories(to / "sdmc", ec);
            if (ec) throw Fail{"", "couldn't make " + U(to / "sdmc")};
            const SaveInfo there = DescribeSave(to), here = DescribeSave(from);
            if (Lower(U(to)) != Lower(U(from))) {
                if (!keep_folder || !there.valid) {
                    // (1.2: also files there that aren't a whole save - a sync app's half-brought one -: never written over unkept)
                    if (there.valid || Fingerprint(to) != 0) Backup(to, "folder");
                    if (here.valid) {
                        CopySave(from, to);     // (copied and checked: CopySave)
                        Backup(from, "moved");  // (1.2: a copy of it kept too; only then the folder is used)
                    }
                } else if (here.valid) {
                    Backup(from, "device");
                }
            }
            WriteText(Home() / "save_folder.txt", U(to) + "\n");
            Log("save folder: " + U(to) + (keep_folder ? " (its save kept)" : " (this PC's save copied there)"));
        } else {
            const SaveInfo there = DescribeSave(from), here = DescribeSave(own);
            if (keep_folder && there.valid) {
                if (here.valid) Backup(own, "device");
                CopySave(from, own);
            }
            std::error_code ec;
            fs::remove(Home() / "save_folder.txt", ec);
            Log(std::string("save folder: back to the game's own") + (keep_folder ? " (the folder's save copied)" : ""));
        }
    } catch (const Fail& f) {
        error = f.detail;
        Log("save folder: " + error);
    }
    std::error_code ec;
    fs::remove(pend, ec);
    return error;
}

// ---- DLC and event quests (ExtraImportActivity.java, DlcImport.java)
uint32_t Be32(const unsigned char* b) { return uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3]; }
uint16_t Be16(const unsigned char* b) { return static_cast<uint16_t>(b[0] << 8 | b[1]); }
uint64_t Be64(const unsigned char* b) { return uint64_t(Be32(b)) << 32 | Be32(b + 4); }
uint32_t Le32(const unsigned char* b) { return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24; }
uint64_t Align(uint64_t x, uint64_t a) { return (x + a - 1) / a * a; }
struct Content {
    uint32_t id = 0;
    uint16_t index = 0, type = 0;
    uint64_t size = 0;
    int64_t offset = -1;  // in the .cia (-1: not in it)
    fs::path app;         // the installed .app (none for a .cia)
    std::string state;    // "" readable; else why not (encrypted, compressed, notncch, noromfs, short, missing)
};
struct Title {
    uint64_t title_id = 0;
    uint16_t version = 0;
    fs::path folder, cia;
    std::vector<Content> contents;
    uint64_t bytes = 0;
    std::string problem;
    int readable = 0;
    std::string Id() const {
        char b[20];
        std::snprintf(b, sizeof b, "%016llX", static_cast<unsigned long long>(title_id));
        return b;
    }
    std::string Low() const {
        char b[12];
        std::snprintf(b, sizeof b, "%08x", static_cast<unsigned>(title_id & 0xffffffffu));
        return b;
    }
};
bool ReadAt(std::ifstream& f, uint64_t at, unsigned char* out, size_t n) {
    f.clear();
    f.seekg(static_cast<std::streamoff>(at));
    f.read(reinterpret_cast<char*>(out), static_cast<std::streamsize>(n));
    return static_cast<size_t>(f.gcount()) == n;
}
bool ParseTmd(const std::vector<unsigned char>& tmd, Title* t) {
    if (tmd.size() < 4) return false;
    size_t sig;
    switch (Be32(tmd.data())) {
    case 0x10000: case 0x10003: sig = 0x200; break;
    case 0x10001: case 0x10004: sig = 0x100; break;
    case 0x10002: case 0x10005: sig = 0x3C; break;
    default: return false;
    }
    const size_t body = Align(sig + 4, 0x40);
    if (tmd.size() < body + 0x9C4) return false;
    const size_t count = Be16(&tmd[body + 0x9E]);
    if (tmd.size() < body + 0x9C4 + count * 0x30) return false;
    t->title_id = Be64(&tmd[body + 0x4C]);
    t->version = Be16(&tmd[body + 0x9C]);
    t->contents.clear();
    for (size_t i = 0; i < count; i++) {
        const unsigned char* c = &tmd[body + 0x9C4 + i * 0x30];
        Content k;
        k.id = Be32(c), k.index = Be16(c + 4), k.type = Be16(c + 6), k.size = Be64(c + 8);
        t->contents.push_back(k);
    }
    return true;
}
bool InSubfolder(const Title& t) { return t.contents.size() > 1 && (t.contents[1].type & 0x4000) != 0; }
std::string NcchState(std::ifstream& f, uint64_t at, uint64_t length) {
    unsigned char h[0x200];
    if (!ReadAt(f, at, h, sizeof h)) return "short";
    if (!std::memcmp(h, "Z3DS", 4)) return "compressed";
    if (std::memcmp(h + 0x100, "NCCH", 4)) return "notncch";
    if ((h[0x188 + 7] & 0x04) == 0) return "encrypted";
    const uint64_t unit = 0x200ull << h[0x188 + 6];
    const uint64_t size = Le32(h + 0x1B4) * unit;
    if (size <= 0x1000) return "noromfs";
    if (at + Le32(h + 0x1B0) * unit + size > length) return "short";
    return "";
}
constexpr uint64_t kDlcHigh = 0x0004008Cull;
bool ReadInstalled(const fs::path& folder, Title* out) {
    const fs::path content = folder / "content";
    fs::path tmd;
    for (const fs::path& f : Kids(content, false)) {
        const std::string n = Lower(Name(f));
        if (n.size() == 12 && n.ends_with(".tmd") && (tmd.empty() || n < Lower(Name(tmd)))) tmd = f;
    }
    if (tmd.empty() || SizeOf(tmd) > (1u << 20)) return false;
    Title t;
    t.folder = folder;
    std::ifstream in(tmd, std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!ParseTmd(bytes, &t) || (t.title_id >> 32) != kDlcHigh) return false;
    t.bytes = SizeOf(tmd);
    const bool sub = InSubfolder(t);
    for (Content& k : t.contents) {
        char name[16];
        std::snprintf(name, sizeof name, "%08x.app", k.id);
        const fs::path first = sub ? content / "00000000" / name : content / name, second = sub ? content / name : content / "00000000" / name;
        k.app = IsFile(first) || !IsFile(second) ? first : second;
        if (!IsFile(k.app)) {
            k.state = "missing";
            continue;
        }
        std::ifstream f(k.app, std::ios::binary);
        k.state = NcchState(f, 0, SizeOf(k.app));
        t.bytes += SizeOf(k.app);
    }
    *out = t;
    return true;
}
bool ReadCia(const fs::path& cia, Title* out) {
    std::ifstream f(cia, std::ios::binary);
    const uint64_t length = SizeOf(cia);
    std::vector<unsigned char> head(0x2040);
    if (length < 0x2040 || !ReadAt(f, 0, head.data(), head.size()) || Le32(head.data()) != 0x2020) return false;
    const uint64_t cert = Align(0x2020, 64), tik = Align(cert + Le32(&head[8]), 64), tmd_at = Align(tik + Le32(&head[12]), 64);
    const uint64_t tmd_size = Le32(&head[16]);
    if (tmd_size > (1u << 20)) return false;
    Title t;
    t.cia = cia;
    std::vector<unsigned char> tmd(tmd_size);
    if (!ReadAt(f, tmd_at, tmd.data(), tmd.size()) || !ParseTmd(tmd, &t) || (t.title_id >> 32) != kDlcHigh) return false;
    uint64_t pos = Align(tmd_at + tmd_size, 64);
    t.bytes = tmd_size;
    for (size_t i = 0; i < t.contents.size(); i++) {
        Content& k = t.contents[i];
        const bool present = i < 0x2000 * 8 && (head[0x20 + (i >> 3)] & (0x80 >> (i & 7))) != 0;
        if (!present) {
            k.offset = -1, k.state = "missing";
            continue;
        }
        k.offset = static_cast<int64_t>(pos);
        pos += k.size;
        if (k.type & 1) {
            k.state = "encrypted";
            continue;
        }
        if (static_cast<uint64_t>(k.offset) + k.size > length) {
            k.state = "short";
            continue;
        }
        k.state = NcchState(f, static_cast<uint64_t>(k.offset), length);
        t.bytes += k.size;
    }
    *out = t;
    return true;
}
std::vector<Title> FindDlc(const fs::path& dir) {
    std::vector<Title> out;
    if (!IsDir(dir)) return out;
    if (Title here; ReadInstalled(dir, &here)) return {here};
    std::vector<fs::path> roots;
    const std::string name = Lower(Name(dir));
    if (name == "0004008c") roots.push_back(dir);
    if (name == "title") roots.push_back(dir / "0004008c");
    for (const fs::path& base : {dir, dir / "sdmc"}) {
        const fs::path n3ds = Name(base) == "Nintendo 3DS" ? base : base / "Nintendo 3DS";
        for (const fs::path& id0 : Kids(n3ds, true))
            for (const fs::path& id1 : Kids(id0, true)) roots.push_back(id1 / "title" / "0004008c");
    }
    for (const fs::path& root : roots)
        for (const fs::path& low : Kids(root, true))
            if (Title t; ReadInstalled(low, &t)) out.push_back(t);
    for (const fs::path& f : Kids(dir, false))
        if (Lower(Name(f)).ends_with(".cia"))
            if (Title t; ReadCia(f, &t)) out.push_back(t);
    std::vector<Title> unique;
    for (const Title& t : out)
        if (std::none_of(unique.begin(), unique.end(), [&](const Title& u) { return u.title_id == t.title_id; })) unique.push_back(t);
    return unique;
}
std::string Why(const std::string& state, bool es) {
    if (state == "encrypted")
        return es ? "está cifrado. El juego solo puede leer una copia descifrada, la tuya (un .cia descifrado, o el DLC como Azahar instala un .cia descifrado). La app no descifra nada."
                  : "is encrypted. The game can only read a decrypted copy of your own (a decrypted .cia, or the DLC as Azahar installs a decrypted .cia). The app decrypts nothing.";
    if (state == "compressed")
        return es ? "está comprimido por Azahar (la opción de comprimir los CIA instalados). Apaga esa opción en Azahar e instala el DLC de nuevo, o elige el .cia descifrado."
                  : "was compressed by Azahar (its option to compress installed CIA content). Turn that option off in Azahar and install the DLC again, or choose the decrypted .cia.";
    if (state == "notncch")
        return es ? "no se puede leer: Azahar lo guardó cifrado para su propia consola, o la copia está dañada. Usa el .cia descifrado, el tuyo."
                  : "can't be read: Azahar stored it encrypted for its own console, or the copy is damaged. Use your own decrypted .cia.";
    if (state == "noromfs") return es ? "no tiene datos (RomFS)." : "has no data (RomFS).";
    if (state == "short") return es ? "termina antes de tiempo (¿una copia cortada?)." : "ends too early (a copy cut short?).";
    return es ? "no está." : "is not there.";
}
void CheckDlc(Title& t, const std::string& game, bool es) {
    t.readable = 0;
    std::string first;
    for (const Content& k : t.contents) {
        if (k.state.empty()) t.readable++;
        else if (first.empty() && k.state != "missing") first = k.state;
    }
    const std::string low = t.Low();
    if (low != game)  // (the running game's own DLC only)
        t.problem = es ? "El DLC " + t.Id() + " no es de " + GameName(game, es) + "." : "The DLC " + t.Id() + " is not " + GameName(game, es) + "'s.";
    else if (t.readable == 0)
        t.problem = (es ? "El DLC " : "The DLC ") + t.Id() + " " + Why(first.empty() ? "missing" : first, es);
    else if (!first.empty())
        t.problem = (es ? "En el DLC " + t.Id() + " hay contenido que " : "Part of the DLC " + t.Id() + " ") + Why(first, es);
    else
        t.problem.clear();
}
fs::path DlcTarget(const Title& t) { return Sdmc(User()) / "title" / "0004008c" / t.Low(); }
void WritePart(std::ifstream& f, uint64_t at, uint64_t size, const fs::path& to) {
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    std::ofstream out(to, std::ios::binary | std::ios::trunc);
    std::vector<char> buf(1 << 16);
    f.clear();
    f.seekg(static_cast<std::streamoff>(at));
    for (uint64_t left = size; left > 0;) {
        const size_t n = static_cast<size_t>(std::min<uint64_t>(buf.size(), left));
        if (!f.read(buf.data(), static_cast<std::streamsize>(n))) throw Fail{"", "short read in " + Name(to)};
        out.write(buf.data(), static_cast<std::streamsize>(n));
        left -= n;
    }
    out.close();
    if (!out) throw Fail{"", "couldn't write " + U(to)};
}
void InstallDlc(const Title& t) {
    const fs::path place = DlcTarget(t), work = place.parent_path() / (t.Low() + ".importing"), content = work / "content";
    DeleteTree(work);
    std::error_code ec;
    fs::create_directories(content, ec);
    if (ec) throw Fail{"", "couldn't make " + U(content)};
    const bool sub = InSubfolder(t);
    try {
        if (!t.cia.empty()) {
            std::ifstream f(t.cia, std::ios::binary);
            unsigned char head[0x40];
            if (!ReadAt(f, 0, head, sizeof head)) throw Fail{"", "short read"};
            const uint64_t cert = Align(0x2020, 64), tik = Align(cert + Le32(&head[8]), 64), tmd_at = Align(tik + Le32(&head[12]), 64);
            WritePart(f, tmd_at, Le32(&head[16]), content / "00000000.tmd");
            for (const Content& k : t.contents) {
                if (k.offset < 0 || !k.state.empty()) continue;
                char name[16];
                std::snprintf(name, sizeof name, "%08x.app", k.id);
                WritePart(f, static_cast<uint64_t>(k.offset), k.size, sub ? content / "00000000" / name : content / name);
            }
        } else {
            for (const fs::path& tmd : Kids(t.folder / "content", false))
                if (Lower(Name(tmd)).ends_with(".tmd")) CopyChecked(tmd, content / Lower(Name(tmd)));
            for (const Content& k : t.contents) {
                if (!k.state.empty()) continue;
                char name[16];
                std::snprintf(name, sizeof name, "%08x.app", k.id);
                CopyChecked(k.app, sub ? content / "00000000" / name : content / name);
            }
        }
        const fs::path old = place.parent_path() / (t.Low() + ".old");
        DeleteTree(old);
        if (fs::exists(place, ec)) {
            fs::rename(place, old, ec);
            if (ec) throw Fail{"", "couldn't move " + U(place) + " aside"};
        }
        fs::rename(work, place, ec);
        if (ec) {
            std::error_code e2;
            fs::rename(old, place, e2);
            throw Fail{"", "couldn't put " + U(work) + " in place"};
        }
        DeleteTree(old);
    } catch (...) {
        DeleteTree(work);
        throw;
    }
    Log("dlc import: DLC title " + t.Id() + " (version " + std::to_string(t.version) + ", " + std::to_string(t.readable) + " of " +
        std::to_string(t.contents.size()) + " contents) from " + U(t.cia.empty() ? t.folder : t.cia) + " into " + U(place));
}
bool IsQuest(const std::string& n) {
    const std::string l = Lower(n);
    return l.size() == 6 && l.rfind("quest", 0) == 0 && l[5] >= '1' && l[5] <= '5';
}
std::vector<fs::path> QuestsIn(const fs::path& dir) {
    for (const fs::path& d : {dir, dir / "user"}) {
        std::vector<fs::path> out;
        for (const fs::path& f : Kids(d, false))
            if (IsQuest(Name(f))) out.push_back(f);
        if (!out.empty()) return out;
    }
    return {};
}
std::string QuestTitleOf(const fs::path& dir) {
    for (fs::path d = dir; d.has_relative_path(); d = d.parent_path()) {
        const std::string n = Lower(Name(d));
        for (const PcSaveGame& g : kPcSaveGames)
            if (n == g.ext || n.find(g.jksm) != std::string::npos) return g.title;
        if (d == d.parent_path()) break;
    }
    return "";
}
struct Quests {
    std::vector<fs::path> files;
    std::string title;
    fs::path from;
};
bool FindQuests(const fs::path& dir, int depth, Quests* out) {
    if (dir.empty() || depth > 3) return false;
    if (auto here = QuestsIn(dir); !here.empty()) {
        out->files = here, out->from = here[0].parent_path(), out->title = QuestTitleOf(out->from);
        return true;
    }
    fs::path n3ds = Name(dir) == "Nintendo 3DS" ? dir : dir / "Nintendo 3DS";
    if (!IsDir(n3ds) && IsDir(dir / "sdmc" / "Nintendo 3DS")) n3ds = dir / "sdmc" / "Nintendo 3DS";
    if (IsDir(n3ds)) {
        Quests best;
        bool any = false;
        for (const fs::path& id0 : Kids(n3ds, true))
            for (const fs::path& id1 : Kids(id0, true))
                for (const char* ext : {kPcSaveGames[0].ext, kPcSaveGames[1].ext})
                    if (Quests q; FindQuests(id1 / "extdata" / "00000000" / ext, 3, &q) && (!any || q.files.size() > best.files.size()))
                        best = q, any = true;
        if (any) {
            *out = best;
            return true;
        }
    }
    if (depth >= 2) return false;
    std::vector<fs::path> kids = Kids(dir, true);
    if (kids.size() > 40) return false;
    std::sort(kids.begin(), kids.end(), [](const fs::path& a, const fs::path& b) { return TimeOf(a) > TimeOf(b); });
    for (const fs::path& k : kids)
        if (!Name(k).empty() && Name(k)[0] != '.' && FindQuests(k, depth + 1, out)) return true;
    return false;
}

void ImportExtra(const std::string& picked) {
    const bool es = Spanish();
    const std::string game = GameTitle(), title = es ? "IMPORTAR DLC Y MISIONES DE EVENTO" : "IMPORT DLC AND EVENT QUESTS",
                      ok = es ? "Entendido" : "OK";
    const fs::path dir = P(picked);
    Quests q;
    const bool quests = FindQuests(dir, 0, &q);
    std::vector<Title> dlc = FindDlc(dir);
    std::string wrong;
    if (!quests && dlc.empty())
        wrong = es ? "En esa carpeta no hay misiones de evento de " PC_GAME ". Elige la que tiene quest1, quest2..., o la de tu emulador (la que tiene sdmc)."
                   : "There are no " PC_GAME " event quests in that folder. Choose the one with quest1, quest2..., or your emulator's (the one with sdmc).";
    uint64_t need = 0;
    for (Title& t : dlc) {
        if (!wrong.empty()) break;
        CheckDlc(t, game, es);
        if (!t.problem.empty()) wrong = t.problem + (es ? " No se copió nada." : " Nothing was copied.");
        else if (!t.folder.empty() && Lower(U(t.folder)) == Lower(U(DlcTarget(t))))
            wrong = es ? "Ese es el DLC que el juego ya usa." : "That is the DLC the game already uses.";
        need += t.bytes;
    }
    if (wrong.empty() && need > 0) {
        std::error_code ec;
        const auto space = fs::space(User(), ec);
        if (!ec && space.available < need + (need >> 4) + (64u << 20))
            wrong = es ? "No hay espacio para el DLC (" + std::to_string(need >> 20) + " MB). Libera espacio y vuelve a intentarlo."
                       : "There is no room for the DLC (" + std::to_string(need >> 20) + " MB). Free some space and try again.";
    }
    if (wrong.empty() && quests) {
        if (!q.title.empty() && q.title != game)
            wrong = es ? "Esas misiones son de otro juego (" + GameName(q.title, es) + "): " PC_GAME " no puede usarlas."
                       : "Those quests are for another game (" + GameName(q.title, es) + "): " PC_GAME " can't use them.";
        for (const fs::path& f : q.files) {
            if (!wrong.empty()) break;
            const uint64_t n = SizeOf(f);
            if (n == 0 || n > kQuestMax)
                wrong = Name(f) + (es ? " no parece un archivo de misiones (" : " doesn't look like a quest file (") + std::to_string(n) +
                        (es ? " bytes). No se copió nada." : " bytes). Nothing was copied.");
            else if (InUse(f.parent_path()))
                wrong = es ? "Esas son las misiones que el juego ya usa." : "Those are the quests the game already uses.";
        }
        if (wrong.empty() && !IsDir(ExtDir(SaveRoot(), game) / "user"))
            wrong = es ? "Todavía no hay datos extra del juego: empieza a jugar y guarda una vez, y vuelve a importarlas."
                       : "The game has no extra data yet: start playing and save once, then import them again.";
    }
    if (!wrong.empty()) {
        Ask(title, wrong, {ok});
        return;
    }
    std::string what;
    if (quests) {
        std::string names;
        for (const fs::path& f : q.files) names += (names.empty() ? "" : ", ") + Name(f);
        what += std::to_string(q.files.size()) +
                (es ? (q.files.size() == 1 ? " archivo de misiones" : " archivos de misiones") : (q.files.size() == 1 ? " quest file" : " quest files")) +
                " (" + names + "). ";
    }
    for (const Title& t : dlc)
        what += "DLC " + t.Id() + " (" + std::to_string(t.readable) + (es ? " contenidos, " : " contents, ") +
                std::to_string(std::max<uint64_t>(1, t.bytes >> 20)) + " MB). ";
    const int sure = Ask(title, what + "\n\n" +
                                    (es ? "Solo se copian los archivos de misiones: tus cazadores, tarjetas de gremio y Felyne quedan como "
                                          "están; los archivos de misiones que se reemplazan quedan en save_backups. El DLC se copia a la "
                                          "carpeta de " PC_GAME " y reemplaza el que estaba. El juego se reinicia: guarda antes lo que no "
                                          "quieras perder."
                                        : "Only the quest files are copied: your hunters, guild cards and Palico stay as they are; the quest "
                                          "files they replace are kept in save_backups. The DLC is copied into " PC_GAME "'s own folder and "
                                          "replaces the one there. The game restarts: save first if you have progress to keep."),
                         {es ? "Importar y reiniciar" : "Import and restart", es ? "Cancelar" : "Cancel"});
    if (sure != 0) return;
    try {
        for (const Title& t : dlc) InstallDlc(t);
    } catch (const Fail& f) {
        Ask(title, es ? "No se pudo copiar el DLC (" + f.detail + "). No se cambió nada." : "The DLC could not be copied (" + f.detail + "). Nothing was changed.", {ok});
        return;
    }
    const fs::path staged = Home() / "save_import_extra";
    DeleteTree(staged);
    if (quests) {
        try {
            for (const fs::path& f : q.files) CopyChecked(f, staged / game / Lower(Name(f)));
            WriteText(staged / "ready", "");
            Log("dlc import: " + std::to_string(q.files.size()) + " quest files from " + U(q.from) + " staged");
        } catch (const Fail& f) {
            DeleteTree(staged);
            Ask(title, es ? "No se pudieron copiar las misiones (" + f.detail + ")." : "The quests could not be copied (" + f.detail + ").", {ok});
        }
    }
    Restart();
}
// Before the game starts (ExtraImportActivity.applyPending): the staged quest files into the extra data
void ApplyExtra() {
    const fs::path staged = Home() / "save_import_extra";
    if (!IsFile(staged / "ready")) return;
    try {
        int copied = 0;
        for (const char* t : TITLES) {
            std::vector<fs::path> files;
            for (const fs::path& f : Kids(staged / t, false))
                if (IsQuest(Name(f))) files.push_back(f);
            if (files.empty()) continue;
            const fs::path user = ExtDir(SaveRoot(), t) / "user";
            if (!IsDir(user)) throw Fail{"", "no extra data at " + U(user)};
            fs::path keep;
            for (const fs::path& f : files) {
                const fs::path old = user / f.filename();
                if (!IsFile(old)) continue;
                if (keep.empty()) keep = Backups() / (Stamp() + "-dlc") / t / "extdata" / "user";
                CopyChecked(old, keep / f.filename());
            }
            for (const fs::path& f : files) CopyChecked(f, user / f.filename()), copied++;
            Log("dlc import: " + std::to_string(files.size()) + " quest files into " + U(user) + (keep.empty() ? "" : ", the old ones in " + U(keep)));
        }
        if (copied == 0) throw Fail{"", "nothing staged"};
        DeleteTree(staged);
    } catch (const Fail& f) {
        Log("dlc import: " + f.detail);
    }
}

// ---- the game folder's mods (GameFolderActivity.syncMods)
std::string ModTitle() {
    uint64_t id = ProgramId() & ~0x0000000E00000000ull;
    if ((id >> 32) != 0x00040000ull) return GameProgram();
    char b[20];
    std::snprintf(b, sizeof b, "%016llX", static_cast<unsigned long long>(id));
    return b;
}
fs::path TitleIn(const fs::path& dir, const std::string& title) {
    std::string update = title;
    update[7] = 'E';
    fs::path base, upd;
    for (const fs::path& k : Kids(dir, true)) {
        const std::string n = Lower(Name(k));
        if (n == Lower(title)) base = k;
        else if (n == Lower(update)) upd = k;
    }
    return !base.empty() ? base : upd;
}
fs::path ModRootIn(const fs::path& d, int depth) {
    if (IsModRoot(d)) return d;
    if (depth >= 3) return {};
    for (const fs::path& k : Kids(d, true))
        if (fs::path r = ModRootIn(k, depth + 1); !r.empty()) return r;
    return {};
}
// A folder's signature: its files' count, size and latest date (copied again only when it changed)
std::string Signature(const fs::path& dir) {
    uint64_t files = 0, bytes = 0;
    long long latest = 0;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2)) continue;
        files++, bytes += it->file_size(e2);
        latest = std::max<long long>(latest, it->last_write_time(e2).time_since_epoch().count());
    }
    return std::to_string(files) + " " + std::to_string(bytes) + " " + std::to_string(latest);
}

}  // namespace

namespace {
void SyncMods(const std::string& game_folder) {
    const fs::path from = P(game_folder) / "mods", to = ModsDir(), mark = to / ".from_game_folder";
    std::map<std::string, std::string> before;
    if (IsFile(mark)) {
        bool any = false;
        for (const std::string& l : Lines(mark)) {
            if (l.empty()) continue;
            any = true;
            const size_t tab = l.find('\t');
            before[tab != std::string::npos ? l.substr(0, tab) : l] = tab != std::string::npos ? l.substr(tab + 1) : "";
        }
        if (!any)
            for (const fs::path& f : Kids(to, true))
                if (Name(f)[0] != '.') before[Name(f)] = "";
    }
    std::map<std::string, fs::path> now;
    std::set<std::string> bare;
    const std::string title = ModTitle();
    if (IsDir(from)) {
        if (fs::path t = TitleIn(from, title); !t.empty()) now[title] = t;
        for (const fs::path& k : Kids(from, true)) {
            const std::string name = Name(k);
            if (IsTitle(name) || name.empty() || name[0] == '.') continue;
            fs::path src = TitleIn(k, title);
            if (src.empty()) src = ModRootIn(k, 0);
            if (src.empty() && !(src = FindGameFolders(k, 0)).empty()) bare.insert(name);
            if (!src.empty()) now[name] = src;
        }
    }
    for (const auto& [name, sig] : before)  // (gone from there: gone from here)
        if (!now.count(name) && !name.empty() && name[0] != '.' && name.find('/') == std::string::npos) {
            DeleteTree(to / P(name));
            Log("mods: " + name + " is gone from the game folder: removed");
        }
    std::string list;
    for (const auto& [name, src] : now) {
        const std::string sig = Signature(src);
        const fs::path dest = to / P(name);
        if (!before.count(name) && IsDir(dest)) {  // (a mod of that name added in the settings: it stays)
            Log("mods: " + name + " is in the game folder and in the program: the program's is kept");
            continue;
        }
        if (!before.count(name) && ChangesCode(src)) KeepOff(to, name);  // (a code mod starts off: build the code with it)
        if (!before.count(name) || before[name] != sig || !IsDir(dest)) {
            const fs::path tmp = to / ".sync";
            DeleteTree(tmp);
            try {
                CopyTree(src, bare.count(name) ? tmp / "romfs" : tmp);
                DeleteTree(dest);
                std::error_code ec;
                fs::rename(tmp, dest, ec);
                Log("mods: " + name + (ec ? " not copied: " + ec.message() : " copied from the game folder"));
            } catch (const Fail& f) {
                Log("mods: " + name + " not copied: " + f.detail);
                DeleteTree(tmp);
            }
        }
        list += name + "\t" + sig + "\n";
    }
    std::error_code ec;
    if (list.empty()) {
        fs::remove(mark, ec);
        return;
    }
    WriteText(mark, list);
}

}  // namespace

namespace {
// Tests: MH4U_TEST_ACTIONS="<seconds>:<method>[;...]" calls the settings' actions as their rows do (pc_action, on the main
// thread), each that many seconds after the game's start (counted from the one before); verifyFiles is Verify game files,
// its findings into the log; quit closes the program (a test's end by time: uncapped, game frames come at any rate)
void SDLCALL ActionOnMain(void* ud) {
    std::unique_ptr<std::string> m(static_cast<std::string*>(ud));
    Log("MH4U_TEST_ACTIONS: " + *m);
    if (*m == "quit") {  // (the program closes as when the player closes it: a test's end by time, frame rates vary)
        SDL_Event e{};
        e.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&e);
        return;
    }
    if (*m != "verifyFiles") {
        pc_action(m->c_str());
        return;
    }
    verify_files_start();  // (Verify game files, as its row starts it: its report into the log once done)
    std::thread([] {
        for (VerifyState st = verify_files_state();; st = verify_files_state()) {
            if (st.stage == VerifyState::Done || st.stage == VerifyState::Cancelled) {
                Log("verify: " + std::to_string(st.problems) + " problems, " + std::to_string(st.done >> 20) + " MB read in " +
                    std::to_string(static_cast<int>(st.reading_s)) + " s");
                for (const VerifyLine& l : st.lines) Log("verify: " + l.en);
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }).detach();
}
void TestActions() {
    std::string list = TestEnv("MH4U_TEST_ACTIONS");
    if (list.empty()) return;
    std::vector<std::pair<int, std::string>> steps;
    for (size_t at = 0; at < list.size();) {
        size_t end = list.find(';', at);
        if (end == std::string::npos) end = list.size();
        const std::string one = list.substr(at, end - at);
        if (const size_t colon = one.find(':'); colon != std::string::npos)
            steps.push_back({std::atoi(one.c_str()), one.substr(colon + 1)});
        at = end + 1;
    }
    std::thread([steps] {
        for (const auto& [seconds, method] : steps) {
            std::this_thread::sleep_for(std::chrono::seconds(seconds));
            SDL_RunOnMainThread(ActionOnMain, new std::string(method), false);
        }
    }).detach();
}

// ---- Controls, Touch controls, Button images (and the layout editor's Add pictures): a picture of the player's own for
// the touch buttons, as Android's PicturesActivity: read by Windows (PNG, JPG, BMP, GIF, and WebP where Windows has its
// codec), made at most 256 pixels a side, written as PNG into the layout profiles' images folder (touch.cpp images_dir: in
// the save folder the player chose, else the home), where the editor lists it. What the player adds is their own.
template <class T>
struct Com {
    T* p = nullptr;
    ~Com() {
        if (p) p->Release();
    }
    T** operator&() { return &p; }
    T* operator->() { return p; }
};
fs::path ImagesDir() {
    std::string chosen = ReadText(Home() / "save_folder.txt");
    chosen = chosen.substr(0, chosen.find_first_of("\r\n"));
    while (!chosen.empty() && (chosen.back() == ' ' || chosen.back() == '/')) chosen.pop_back();
    std::string low = "/" + chosen + "/";  // (1.2: in khorne-ports the profiles stay on each device, touch.cpp profiles_dir)
    for (char& c : low) if (c == '\\') c = '/';
    if (low.find("/khorne-ports/") != std::string::npos || low.find("/khorne-ports-test/") != std::string::npos) chosen.clear();
    return (chosen.empty() ? Home() : P(chosen)) / "layout profiles" / "images";
}
std::string PictureName(std::string n) {  // (PicturesActivity's safeName)
    const std::string low = Lower(n);
    for (const char* e : {".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif"})
        if (low.size() > std::strlen(e) && low.compare(low.size() - std::strlen(e), std::string::npos, e) == 0) {
            n.resize(n.size() - std::strlen(e));
            break;
        }
    std::string out;
    for (unsigned char c : n) {
        const bool ok = std::isalnum(c) || c == '.' || c == '_' || c == '-';
        if (ok) out += static_cast<char>(c);
        else if (out.empty() || out.back() != '_') out += '_';
    }
    if (out.size() > 40) out.resize(40);
    return (out.empty() || out[0] == '.' ? "picture" + out : out) + ".png";
}
// The picture at `from` as a PNG at `to`, at most 256 a side; "" or what went wrong
std::string PictureToPng(const fs::path& from, const fs::path& to, bool es) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const fs::path tmp = fs::path(to) += L".part";
    std::string error;
    {
        Com<IWICImagingFactory> f;
        Com<IWICBitmapDecoder> dec;
        Com<IWICBitmapFrameDecode> frame;
        Com<IWICBitmapScaler> scaler;
        Com<IWICFormatConverter> conv;
        Com<IWICStream> stream;
        Com<IWICBitmapEncoder> enc;
        Com<IWICBitmapFrameEncode> out;
        Com<IPropertyBag2> props;
        UINT w = 0, h = 0;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f.p)))) {
            error = es ? "Windows no puede leer imágenes (WIC)" : "Windows can't read pictures (WIC)";
        } else if (FAILED(f->CreateDecoderFromFilename(from.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) ||
                   FAILED(dec->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || w == 0 || h == 0) {
            error = es ? "no es una imagen que Windows lea" : "it isn't a picture Windows can read";
        } else {
            const double k = std::min(1.0, 256.0 / std::max(w, h));
            const UINT nw = k < 1 ? std::max(1u, static_cast<UINT>(w * k + .5)) : w, nh = k < 1 ? std::max(1u, static_cast<UINT>(h * k + .5)) : h;
            IWICBitmapSource* src = frame.p;
            if (k < 1) {
                if (SUCCEEDED(f->CreateBitmapScaler(&scaler)) &&
                    SUCCEEDED(scaler->Initialize(frame.p, nw, nh, WICBitmapInterpolationModeFant)))
                    src = scaler.p;
                else
                    error = es ? "no se pudo achicar" : "it couldn't be made smaller";
            }
            WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
            if (error.empty() &&
                (FAILED(f->CreateFormatConverter(&conv)) ||
                 FAILED(conv->Initialize(src, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
                 FAILED(f->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(tmp.c_str(), GENERIC_WRITE)) ||
                 FAILED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) ||
                 FAILED(enc->Initialize(stream.p, WICBitmapEncoderNoCache)) || FAILED(enc->CreateNewFrame(&out, &props)) ||
                 FAILED(out->Initialize(props.p)) || FAILED(out->SetSize(nw, nh)) || FAILED(out->SetPixelFormat(&format)) ||
                 FAILED(out->WriteSource(conv.p, nullptr)) || FAILED(out->Commit()) || FAILED(enc->Commit())))
                error = (es ? "no se pudo escribir " : "can't write ") + U(to.filename());
        }
    }
    std::error_code ec;
    if (error.empty()) {
        fs::remove(to, ec);
        fs::rename(tmp, to, ec);
        if (ec) error = (es ? "no se pudo escribir " : "can't write ") + U(to.filename());
    }
    if (!error.empty()) fs::remove(tmp, ec);
    if (SUCCEEDED(init)) CoUninitialize();
    return error;
}
// One picture copied as PNG into the images folder; "" or why not. (1.1, A9) What was copied is listed in the folder's
// .batch: named after a button (attack.png, bow-fire.png), it goes on it by itself (touch.cpp pictures_batch_poll)
std::string CopyPicture(const std::string& picked, std::string* name_out) {
    const fs::path dir = ImagesDir();
    std::error_code ec;
    fs::create_directories(dir, ec);
    const std::string name = PictureName(Name(P(picked)));
    const std::string error = PictureToPng(P(picked), dir / P(name), Spanish());
    if (!error.empty()) return error;
    Log("picture: " + U(dir / P(name)));
    if (FILE* f = _wfopen((dir / L".batch").c_str(), L"ab")) std::fprintf(f, "%s\n", name.c_str()), std::fclose(f);
    if (name_out) *name_out = name;
    return "";
}
void ImportPicture(const std::string& picked) {
    std::string name;
    const std::string error = CopyPicture(picked, &name);
    if (error.empty())
        Notice("Done: " + name + ". Pick it in the layout editor with Picture.", "Listo: " + name + ". Elígela en el editor con Imagen.");
    else
        Notice("It couldn't be done: " + error, "No se pudo: " + error);
}
// (1.0.2) Controls > Control profiles > Export: the .zip touch.cpp made in profile_export/ (touch_profile_export_app: the
// profile, its pictures and its combined buttons) copied into the folder the player picks, as Android's ProfileZipActivity
void ExportProfile(const std::string& picked) {
    fs::path zip;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(Home() / "profile_export", ec))
        if (e.is_regular_file(ec) && Lower(U(e.path().extension())) == ".zip") zip = e.path();
    try {
        if (zip.empty()) throw Fail{"", Spanish() ? "no se encontró el .zip del perfil" : "the profile's .zip wasn't found"};
        CopyChecked(zip, P(picked) / zip.filename());
    } catch (const Fail& f) {
        Notice("It couldn't be done: " + f.detail, "No se pudo: " + f.detail);
        return;
    }
    Log("profile export: " + U(P(picked) / zip.filename()));
    Notice("Done: " + Name(zip) + " is in that folder.", "Listo: " + Name(zip) + " está en esa carpeta.");
}
// ...and Import: the .zip the player picks copied as profile_import.zip in the app's folder (beside it first, then
// renamed: never half of it), which touch.cpp puts in the slot (touch_profile_import_poll); the profile's page says how
// it went
void ImportProfile(const std::string& picked) {
    try {
        CopyChecked(P(picked), Home() / "profile_import.zip");
    } catch (const Fail& f) {
        Notice("It couldn't be done: " + f.detail, "No se pudo: " + f.detail);
        return;
    }
    Log("profile import: " + picked);
}
}  // namespace

std::vector<std::pair<std::string, std::string>> pc_files_before_game(const std::string& game_folder) {
    const bool es = Spanish();
    TestActions();
    std::vector<std::pair<std::string, std::string>> notices;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1 && !KhorneLegacy(es)) KhorneOffer(es);  // (1.2: 1.1's "<port> save" in khorne-ports moved up; khorne-ports made by another port: offered once, applied now on Yes)
        if (!IsFile(Home() / "save_folder_pending.txt")) continue;
        if (const std::string error = ApplySaveFolder(); !error.empty())
            notices.push_back({es ? "CARPETA DE PARTIDAS" : "SAVE FOLDER",
                               (es ? "No se pudo cambiar la carpeta de partidas: " : "The save folder couldn't be changed: ") + error});
        pc_paths_reload_saves();
        Log("saves in " + pc_paths().save_folder);
    }
    if (!StartGate(es)) {  // (1.2: the in-use mark, the sync app's copies, the save from another device)
        Log("the save is open on another device: the player left");
        SDL_Quit();
        std::exit(0);
    }
    if (auto n = ApplySaveImport(es); !n.first.empty()) notices.push_back(n);
    ApplyExtra();
    SyncMods(game_folder);
    return notices;
}

bool pc_files_action(const std::string& m) {
    if (m == "showBuilder") {  // (the game closes into the builder's page: asked first, as MHGU for PC does)
        std::thread([] {
            const bool es = Spanish();
            if (Ask(es ? "CREAR EL CÓDIGO DEL JUEGO" : "BUILD THE GAME CODE",
                    es ? "¿Cerrar el juego y crear el código del juego? Guarda la partida antes."
                       : "Close the game and build the game code? Save in the game first.",
                    {es ? "Cerrar y crear" : "Close and build", es ? "Cancelar" : "Cancel"}) == 0)
                SDL_RunOnMainThread([](void*) { pc_action("showBuilderNow"); }, nullptr, false);
        }).detach();
        return true;
    }
    if (m == "showShareLog") {  // (the log's folder, log.txt picked)
        Explore(Home() / "log.txt", true);
        return true;
    }
    if (m == "showLicenses") {
        const fs::path licenses = P(pc_paths().exe_dir) / "licenses";
        if (IsDir(licenses)) Explore(licenses, false);
        else Notice("The licenses are in the licenses folder of the " PC_GAME "-PC zip.", "Las licencias están en la carpeta licenses del zip " PC_GAME "-PC.");
        return true;
    }
    if (m == "showCheatImport") {
        static const SDL_DialogFileFilter txt[] = {{"Cheats (.txt)", "txt"}, {"All files", "*"}};
        PickFile(txt, 2, ImportCheats);
        return true;
    }
    if (m == "showModImport") {
        static const SDL_DialogFileFilter zip[] = {{"Mod (.zip)", "zip"}};
        PickFile(zip, 1, [](const std::string& p) { ImportMod(p, false); });
        return true;
    }
    if (m == "importPictures") {  // (Button images, the layout editor's Add pictures: one or many at once, 1.1 A9)
        static const SDL_DialogFileFilter pics[] = {{"Pictures", "png;jpg;jpeg;webp;bmp;gif"}, {"All files", "*"}};
        auto last = std::make_shared<std::string>(), why = std::make_shared<std::string>();
        PickFiles(pics, 2, [last, why](const std::string& p) {
            std::string name;
            const std::string error = CopyPicture(p, &name);
            if (error.empty()) *last = name;
            else *why = Name(P(p)) + ": " + error;
            return error.empty();
        }, [last, why](int ok, int all) {
            if (!why->empty()) Notice("It couldn't be done: " + *why, "No se pudo: " + *why);
            else if (all > 1) Notice("Done: " + std::to_string(ok) + " pictures. Those named after a button are already on it.",
                                     "Listo: " + std::to_string(ok) + " imágenes. Las que tienen el nombre de un botón ya están en él.");
            else Notice("Done: " + *last + ". Pick it in the layout editor with Picture.", "Listo: " + *last + ". Elígela en el editor con Imagen.");
        });
        return true;
    }
    if (m == "exportProfile") {  // (1.0.2: a control profile's .zip, into a folder the player picks)
        PickFolder(ExportProfile);
        return true;
    }
    if (m == "importProfile") {  // (1.0.2: a control profile from a .zip made with Export)
        static const SDL_DialogFileFilter zip[] = {{"Control profile (.zip)", "zip"}, {"All files", "*"}};
        PickFile(zip, 2, ImportProfile);
        return true;
    }
    if (m == "showModFolderImport") {
        PickFolder([](const std::string& p) { ImportMod(p, true); });
        return true;
    }
    if (m == "showSaveImport") {
        PickFolder(ImportSave);
        return true;
    }
    if (m == "showSaveExport") {
        bool any = false;
        for (const char* t : TITLES) any |= IsFile(DataDir(SaveRoot(), t) / "system");
        if (!any) Notice("There is no save to export yet.", "Todavía no hay una partida para exportar.");
        else PickFolder(ExportSave);
        return true;
    }
    if (m == "showGuImport") {  // (Save from the GU port: GuSaveActivity's import)
        PickFolder(ImportGuSave);
        return true;
    }
    if (m == "showGuExport") {  // (Save for the GU port)
        if (SizeOf(DataDir(SaveRoot(), kPcSaveGames[0].title) / "system") != gu::XX_SIZE)
            Notice("There is no XX save to convert yet.", "Todavía no hay una partida de XX para convertir.");
        else PickFolder(ExportGuSave);
        return true;
    }
    if (m == "showSaveFolder") {
        std::thread(SaveFolderAction).detach();
        return true;
    }
    if (m == "showExtraImport") {
        PickFolder(ImportExtra);
        return true;
    }
    if (m == "openTextures") {  // (Mods & Cheats, Texture packs: the game folder's textures in File Explorer)
        const std::string folder = pc_game_folder();
        if (!folder.empty()) {
            std::error_code ec;
            fs::create_directories(P(folder) / "textures", ec);
            Explore(P(folder) / "textures", false);
        }
        return true;
    }
    return false;
}
