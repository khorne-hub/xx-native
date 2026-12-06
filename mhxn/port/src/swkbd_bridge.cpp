#include "swkbd_bridge.h"

#include "game_addr.h"

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <string>
#include <fmt/format.h>

extern "C" {
#include "recomp.h"
}

namespace Port::Keyboard {

namespace {

// USA v1.3.0 (docs/research/keyboard.md); the addresses are GameAddrs (game_addr.h). The keyboard, sSoftwareKeyboard (DTI 0x010bd030), made on first use by
// sGameControl (0x002b5e28) and kept for good.
GameAddr SKBD_INSTANCE{0x0104deb4};   // sSoftwareKeyboard*
// its configuration, a copy of the 3DS's SwkbdConfig at +0x1c (the fields up to the hint where the 3DS has them)
constexpr u32 KBD_TYPE = 0x1c;              // u32: 0 normal, 1 QWERTY, 2 number pad, 3 western
constexpr u32 KBD_BUTTONS = 0x20;           // u32: buttons minus one (3 none)
constexpr u32 KBD_VALID_INPUT = 0x24;       // u32
constexpr u32 KBD_FILTERS = 0x34;           // u32
constexpr u32 KBD_MAX_LENGTH = 0x3c;        // u16
constexpr u32 KBD_MAX_DIGITS = 0x40;        // u16
constexpr u32 KBD_HINT = 0xac;              // u16[65]
constexpr u32 KBD_STATE = 0x520;            // u32: 4 idle, 0 ready, 1 open, 2 closing, 3 closed (the answer is in)
constexpr u32 KBD_TEXT_MANAGER = 0x518;     // nSwkbd::TextManager*
// nSwkbd::TextManager
constexpr u32 TM_LINES = 0x4;               // nSwkbd::LineManager*
constexpr u32 TM_LENGTH = 0x8;              // u32: characters in the text box
constexpr u32 TM_BUFFER = 0x10;             // u16*: the text (room for max_length + 0x38)
constexpr u32 TM_CURSOR = 0x14;             // u32
constexpr u32 LM_FONT = 0x24;               // nSwkbd::LineManager: the font that lays the lines out (set once the text
                                            // area is made, a frame or two after the keyboard opens)
// functions
GameAddr TM_SET_TEXT{0x00666d8c};     // TextManager::setText(this, const u16* text, int length): cursor at 0
GameAddr LM_FIND_LINE{0x006654b4};    // LineManager::findLine(this, int position): the cursor's line
GameAddr KBD_FINISH{0x003ae264};      // sSoftwareKeyboard::finish(this, bool decided, int button): what a
                                            // dialog button does (the return code, the text for the game, closing)
constexpr u32 KBD_SPARE = 0x38;             // the text box's room beyond max_length

// MHXX's and Generations' (SetGameKeyboard): the same keyboard at their own addresses, every offset above the same
std::mutex game_mutex;
GameKeyboard game;  // (all zero: MH4U's GameAddrs)
// The addresses Frame uses now: the game's own, else MH4U's when this library's version has them (none: false)
bool Where(GameKeyboard* at) {
    {
        std::lock_guard lock(game_mutex);
        if (game.instance) {
            *at = game;
            return true;
        }
    }
    if (!SKBD_INSTANCE.Known()) return false;  // (a game without MH4U's own keyboard: the applet's, AppletFrontend)
    *at = GameKeyboard{SKBD_INSTANCE, TM_SET_TEXT, LM_FIND_LINE, KBD_FINISH};
    return true;
}

// The keyboard's font (LineManager + LM_FONT), the one its text box lays the text out with: the game's glyph lookup
// (XX v1.4 0x00a5aff8, XX v1.0 0x00a4e4f8, Generations 0x00a7f080, the same code) reads +0x60 its data, there +0x1c
// the glyphs (0x14 bytes each, the character's code first, sorted by it) and +8 their count, and gives a character it
// has no glyph for the font's blank one. (docs/research/mhxx-keyboard.md)
constexpr u32 FONT_DATA = 0x60, FONT_GLYPHS = 0x1c, FONT_COUNT = 0x08, GLYPH_SIZE = 0x14;

/// Whether the font has a glyph for `c`, as the game's lookup finds it (no data: true, nothing to check against).
bool HasGlyph(RCtx* ctx, u32 font, char32_t c) {
    const u32 data = font ? rd32(ctx, font + FONT_DATA) : 0;
    const u32 glyphs = data ? rd32(ctx, data + FONT_GLYPHS) : 0;
    const u32 count = data ? rd32(ctx, data + FONT_COUNT) : 0;
    if (!glyphs || count == 0 || count > 0x10000) return true;
    u32 lo = 0, hi = count;
    while (lo < hi) {
        const u32 mid = lo + (hi - lo) / 2;
        const u32 code = rd32(ctx, glyphs + GLYPH_SIZE * mid);
        if (code == c) return true;
        if (code < c) lo = mid + 1;
        else hi = mid;
    }
    return false;
}

/// A Latin letter with its accent or tilde taken off (á a, Ñ N, ç c...), the inverted ¿ and ¡ as nothing (0), and the
/// typographic quotes and dashes as the plain ones; `c` itself for any other.
char16_t Plain(char16_t c) {
    static constexpr struct {
        char16_t from, to;
    } kPlain[] = {
        {u'À', 'A'}, {u'Á', 'A'}, {u'Â', 'A'}, {u'Ã', 'A'}, {u'Ä', 'A'}, {u'Å', 'A'}, {u'Ç', 'C'}, {u'È', 'E'},
        {u'É', 'E'}, {u'Ê', 'E'}, {u'Ë', 'E'}, {u'Ì', 'I'}, {u'Í', 'I'}, {u'Î', 'I'}, {u'Ï', 'I'}, {u'Ñ', 'N'},
        {u'Ò', 'O'}, {u'Ó', 'O'}, {u'Ô', 'O'}, {u'Õ', 'O'}, {u'Ö', 'O'}, {u'Ù', 'U'}, {u'Ú', 'U'}, {u'Û', 'U'},
        {u'Ü', 'U'}, {u'Ý', 'Y'}, {u'à', 'a'}, {u'á', 'a'}, {u'â', 'a'}, {u'ã', 'a'}, {u'ä', 'a'}, {u'å', 'a'},
        {u'ç', 'c'}, {u'è', 'e'}, {u'é', 'e'}, {u'ê', 'e'}, {u'ë', 'e'}, {u'ì', 'i'}, {u'í', 'i'}, {u'î', 'i'},
        {u'ï', 'i'}, {u'ñ', 'n'}, {u'ò', 'o'}, {u'ó', 'o'}, {u'ô', 'o'}, {u'õ', 'o'}, {u'ö', 'o'}, {u'ù', 'u'},
        {u'ú', 'u'}, {u'û', 'u'}, {u'ü', 'u'}, {u'ý', 'y'}, {u'ÿ', 'y'}, {u'¿', 0}, {u'¡', 0}, {u'‘', '\''},
        {u'’', '\''}, {u'“', '"'}, {u'”', '"'}, {u'–', '-'}, {u'—', '-'},
    };
    for (const auto& p : kPlain)
        if (p.from == c) return p.to;
    return c;
}

/// `text` as the keyboard's font can show it: a character it has no glyph for becomes its plain form when the font has
/// that (Plain), or is left out, as the game's own keys can't type it either. `changed`: how many were.
std::u16string Drawable(RCtx* ctx, u32 font, const std::u16string& text, u32* changed) {
    std::u16string out;
    for (size_t i = 0; i < text.size(); i++) {
        char32_t c = text[i];
        const bool pair = c >= 0xD800 && c < 0xDC00 && i + 1 < text.size();
        if (pair) c = 0x10000 + ((c - 0xD800) << 10) + (text[i + 1] - 0xDC00);
        if (c <= 0x20 || c == 0x3000 || HasGlyph(ctx, font, c)) {  // (the spaces: laid out without a glyph)
            out.push_back(text[i]);
            if (pair) out.push_back(text[++i]);
            continue;
        }
        if (pair) i++;
        ++*changed;
        const char16_t plain = c < 0x10000 ? Plain(static_cast<char16_t>(c)) : 0;
        if (plain != 0 && plain != c && HasGlyph(ctx, font, plain)) out.push_back(plain);
    }
    return out;
}

/// UTF-8 as the game's text has it (UTF-16; a character past the BMP as its two halves).
std::u16string Utf16(const std::string& s) {
    std::u16string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        if (i + n > s.size()) n = 1;
        char32_t cp = n == 1 ? (c < 0x80 ? c : 0xFFFD) : static_cast<char32_t>(c & (0x7F >> n));
        for (int k = 1; k < n; k++) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        i += n;
        if (cp > 0xFFFF) {
            cp -= 0x10000;
            out.push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
            out.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF)));
        } else {
            out.push_back(static_cast<char16_t>(cp));
        }
    }
    return out;
}

enum class Kind { SetText, Submit, Cancel };
struct Command {
    Kind kind;
    u32 serial;
    std::u16string text;
};

std::mutex mutex;
Request current;
u32 serials = 0;
std::optional<Command> pending;
u32 frames_open = 0;  // the game's frames since its keyboard opened
std::u16string test_text;  // MH4U_KEYBOARD_TEXT: every keyboard answered with it at once (tests)
bool test_read = false;
u32 drawable_logged = 0;  // the keyboard (serial) whose characters without a glyph were logged last
u32 open_kbd = 0;         // the keyboard open now (its address), while it decides on a button too

std::u16string ReadText(RCtx* ctx, u32 address, u32 count) {
    std::u16string text;
    for (u32 i = 0; i < count; i++) {
        const char16_t c = static_cast<char16_t>(rd16(ctx, address + 2 * i));
        if (c == 0) break;
        text.push_back(c);
    }
    return text;
}

/// Calls a recompiled game function with up to four arguments, the caller's registers kept.
void Call(RCtx* ctx, u32 function, std::initializer_list<u32> args, u32 sp = 0) {
    u32 regs[16];
    std::copy(std::begin(ctx->r), std::end(ctx->r), regs);
    const u32 flags[4] = {ctx->fn, ctx->fz, ctx->fc, ctx->fv};
    const u32 expect_next = ctx->expect_next;
    ctx->expect_next = 0;
    int i = 0;
    for (u32 a : args) ctx->r[i++] = a;
    if (sp) ctx->r[13] = sp;
    ctx->r[14] = function;  // (any address: the call ends when the function returns)
    rc_call(ctx, function);
    std::copy(std::begin(regs), std::end(regs), ctx->r);
    ctx->fn = flags[0];
    ctx->fz = flags[1];
    ctx->fc = flags[2];
    ctx->fv = flags[3];
    ctx->expect_next = expect_next;
}

/// The text box takes `text` as the game's own setText does (its lines laid out again), the cursor at its end.
void PutText(RCtx* ctx, const GameKeyboard& at_game, u32 tm, u32 max_length, std::u16string text) {
    const u32 room = std::min<u32>(max_length, 0x200);
    if (text.size() > room) text.resize(room);
    // the text below the game thread's stack, for setText to copy (the stack under sp is free)
    const u32 at = (ctx->r[13] - 2 * (static_cast<u32>(text.size()) + 1) - 0x40) & ~7u;
    for (size_t i = 0; i < text.size(); i++) wr16(ctx, at + 2 * static_cast<u32>(i), text[i]);
    wr16(ctx, at + 2 * static_cast<u32>(text.size()), 0);
    Call(ctx, at_game.set_text, {tm, at, static_cast<u32>(text.size())}, at - 0x40);
    const u32 length = rd32(ctx, tm + TM_LENGTH);
    if (at_game.set_cursor) {
        // (as the keyboard's open does after its setText: the cursor, its anchor and the conversion's state together;
        // the cursor's word alone left the game's own keys typing nothing after the text)
        Call(ctx, at_game.set_cursor, {tm, length, 1, 1});
        return;
    }
    wr32(ctx, tm + TM_CURSOR, length);
    if (const u32 lines = rd32(ctx, tm + TM_LINES)) Call(ctx, at_game.find_line, {lines, length});
}

/// The return code of the OK and the Cancel buttons for a layout (the 3DS's SwkbdResult: D0_CLICK, D1_CLICK0 and
/// D1_CLICK1, D2_CLICK0 and D2_CLICK2), -1 for none.
int OkCode(u32 buttons) {
    return buttons == 1 ? 2 : buttons == 2 ? 5 : 0;
}
int CancelCode(u32 buttons) {
    return buttons == 1 ? 1 : buttons == 2 ? 3 : -1;
}

// The system's keyboard applet (AppletFrontend): answered through the runtime, not the game's memory
bool AnswerApplet(std::uint32_t serial, const std::u16string& text, bool ok);

}  // namespace

Request Current() {
    std::lock_guard lock(mutex);
    return current;
}

void SetText(std::uint32_t serial, const std::u16string& text) {
    std::lock_guard lock(mutex);
    if (current.applet) {  // (no text box of the game's: the text goes with OK)
        if (current.open && serial == current.serial) current.text = text;
        return;
    }
    if (pending && pending->kind != Kind::SetText) return;  // (OK or Cancel already asked for)
    pending = Command{Kind::SetText, serial, text};
}

void Submit(std::uint32_t serial, const std::u16string& text) {
    if (AnswerApplet(serial, text, true)) return;
    std::lock_guard lock(mutex);
    pending = Command{Kind::Submit, serial, text};
}

void Cancel(std::uint32_t serial) {
    if (AnswerApplet(serial, {}, false)) return;
    std::lock_guard lock(mutex);
    pending = Command{Kind::Cancel, serial, {}};
}

std::string Frame(RCtx* ctx) {
    if (!test_read) {
        test_read = true;
        if (const char* t = std::getenv("MH4U_KEYBOARD_TEXT")) test_text = Utf16(t);
    }
    GameKeyboard at;
    if (!Where(&at)) return {};
    const u32 kbd = rd32(ctx, at.instance);
    const u32 tm = kbd ? rd32(ctx, kbd + KBD_TEXT_MANAGER) : 0;
    const u32 state = kbd && tm ? rd32(ctx, kbd + KBD_STATE) : 4;
    const bool open = state == 1;
    // a button pressed (the game's or the app's): the keyboard closes (3, then the game frees it), or a check of the
    // game's turns the text down and it is open again (1): the same keyboard for the app meanwhile, not a new one
    const bool deciding = state == 2 && kbd == open_kbd;
    std::string line;
    std::optional<Command> todo;
    Request now;
    {
        std::lock_guard lock(mutex);
        if (open && !current.open) {  // the game opened its keyboard
            open_kbd = kbd;
            current = Request{};
            current.open = true;
            current.serial = ++serials;
            current.numeric = rd32(ctx, kbd + KBD_TYPE) == 2;
            current.max_length = rd16(ctx, kbd + KBD_MAX_LENGTH);
            current.buttons = rd32(ctx, kbd + KBD_BUTTONS);
            current.accept = rd32(ctx, kbd + KBD_VALID_INPUT);
            current.filters = rd32(ctx, kbd + KBD_FILTERS) & 0xf;
            current.max_digits = rd16(ctx, kbd + KBD_MAX_DIGITS);
            current.hint = ReadText(ctx, kbd + KBD_HINT, 64);
            pending.reset();
            line = fmt::format("keyboard: the game asks for a text (up to {} characters{}, {} button(s), rule {})",
                               current.max_length, current.numeric ? ", numbers" : "",
                               current.buttons < 3 ? current.buttons + 1 : 0, current.accept);
            if (!test_text.empty()) pending = Command{Kind::Submit, current.serial, test_text};
        } else if (!open && !deciding && current.open) {
            current.open = false;
            open_kbd = 0;
            pending.reset();
            line = "keyboard: closed";
        }
        frames_open = open ? frames_open + 1 : 0;
        // (not before the text area is up: its lines need the font, and the game puts its first text in on the
        // second frame)
        const u32 lines = open ? rd32(ctx, tm + TM_LINES) : 0;
        const bool ready = frames_open >= 3 && lines && rd32(ctx, lines + LM_FONT);
        if (pending && ((!open && !deciding) || pending->serial != current.serial)) pending.reset();
        if (ready && pending) {
            todo = std::move(pending);
            pending.reset();
        }
        now = current;
    }
    if (!open) return line;
    // what the text box holds: a change since the last frame is the game's (its own keys, or its first text), and
    // text_serial tells the app; the texts put in below are the app's own and do not count
    auto box = [&] {
        const u32 length = std::min<u32>(rd32(ctx, tm + TM_LENGTH), now.max_length + KBD_SPARE);
        const u32 buffer = rd32(ctx, tm + TM_BUFFER);
        return buffer ? ReadText(ctx, buffer, length) : std::u16string();
    };
    {
        std::u16string text = box();
        std::lock_guard lock(mutex);
        if (current.serial == now.serial && current.text != text) {
            current.text = std::move(text);
            current.text_serial++;
        }
    }
    bool shown_otherwise = false;  // (the text went in as the font can show it, not as the app gave it)
    if (todo) {
        if (todo->kind != Kind::Cancel && at.drawable) {
            u32 changed = 0;
            const u32 lines = rd32(ctx, tm + TM_LINES);
            todo->text = Drawable(ctx, lines ? rd32(ctx, lines + LM_FONT) : 0, todo->text, &changed);
            shown_otherwise = changed > 0;
            if (changed > 0 && (todo->kind == Kind::Submit || drawable_logged != now.serial)) {
                drawable_logged = now.serial;
                line += fmt::format("{}keyboard: {} character(s) the game's font has no glyph for: their plain "
                                    "letter, or left out", line.empty() ? "" : "; ", changed);
            }
        }
        if (todo->kind != Kind::Cancel) PutText(ctx, at, tm, now.max_length, todo->text);
        const int code = todo->kind == Kind::Submit ? OkCode(now.buttons) : todo->kind == Kind::Cancel ? CancelCode(now.buttons) : -1;
        if (code >= 0) {
            Call(ctx, at.finish, {kbd, 1, static_cast<u32>(code)});
            line += std::string(line.empty() ? "" : "; ") +
                    (todo->kind == Kind::Submit ? "keyboard: OK pressed for the player" : "keyboard: Cancel pressed for the player");
        }
        std::u16string text = box();
        std::lock_guard lock(mutex);
        if (current.serial == now.serial) {
            current.text = std::move(text);
            if (shown_otherwise) current.text_serial++;  // (the app shows what the game's box got)
        }
    }
    return line;
}

void SetGameKeyboard(const GameKeyboard& keyboard) {
    std::lock_guard lock(game_mutex);
    game = keyboard.instance && keyboard.set_text && keyboard.find_line && keyboard.finish ? keyboard : GameKeyboard{};
}

bool SetOption(const std::string& key, const std::string& value) {
    if (key != "keyboard_type" && key != "keyboard_ok" && key != "keyboard_cancel") return false;
    const Request r = Current();
    if (!r.open) return true;  // (no keyboard open: nothing to do)
    if (key == "keyboard_type") SetText(r.serial, Utf16(value));
    else if (key == "keyboard_ok") Submit(r.serial, value.empty() ? r.text : Utf16(value));
    else Cancel(r.serial);
    return true;
}

namespace {

#if __has_include("mh4n/applet_frontend.h")
mh4n::Runtime* applet_runtime = nullptr;  // the runtime AppletFrontend answers (one game at a time)
mh4n::KeyboardRequest applet_request;     // the applet's request now open (its OK button)

class Applet final : public mh4n::KeyboardFrontend {
public:
    explicit Applet(mh4n::Runtime& runtime) : runtime_(runtime) {}
    ~Applet() override {
        std::lock_guard lock(mutex);
        if (applet_runtime == &runtime_) applet_runtime = nullptr;
        if (current.applet) current = Request{};
    }
    // (the scheduler's thread)
    void Execute(const mh4n::KeyboardRequest& request) override {
        std::lock_guard lock(mutex);
        applet_runtime = &runtime_;
        applet_request = request;
        current = Request{};
        current.open = true;
        current.applet = true;
        current.serial = ++serials;
        current.numeric = request.type == mh4n::KeyboardType::Numpad;
        current.max_length = request.max_text_length;
        current.buttons = static_cast<std::uint32_t>(request.buttons);
        current.accept = static_cast<std::uint32_t>(request.accept);
        current.filters = (request.filters.digits ? 1u : 0u) | (request.filters.at ? 2u : 0u) |
                          (request.filters.percent ? 4u : 0u) | (request.filters.backslash ? 8u : 0u);
        current.max_digits = request.max_digits;
        current.hint = request.hint;
        current.text = request.initial_text;
        current.text_serial = 1;
        pending.reset();
    }
    void ShowError(const std::u16string&) override {}  // (a new Execute follows if the game wants another text)

private:
    mh4n::Runtime& runtime_;
};

bool AnswerApplet(std::uint32_t serial, const std::u16string& text, bool ok) {
    mh4n::Runtime* runtime = nullptr;
    std::u16string answer = text;
    std::uint8_t button = 0;
    {
        std::lock_guard lock(mutex);
        if (!current.applet) return false;
        if (!current.open || serial != current.serial || applet_runtime == nullptr) return true;  // (another one's)
        if (!ok && applet_request.buttons != mh4n::KeyboardButtons::Dual &&
            applet_request.buttons != mh4n::KeyboardButtons::Triple)
            return true;  // (no Cancel button)
        if (!ok) answer.clear();
        button = ok ? applet_request.OkButton() : 0;  // (the left button is Cancel)
        if (applet_request.max_text_length > 0 && answer.size() > applet_request.max_text_length)
            answer.resize(applet_request.max_text_length);
        current.open = false;
        runtime = applet_runtime;
    }
    mh4n::FinishKeyboard(*runtime, std::move(answer), button);  // (posted: the applet takes it at its next update)
    return true;
}
#else
bool AnswerApplet(std::uint32_t, const std::u16string&, bool) {
    return false;
}
#endif

}  // namespace

#if __has_include("mh4n/applet_frontend.h")
std::shared_ptr<mh4n::KeyboardFrontend> AppletFrontend(mh4n::Runtime& runtime) {
    return std::make_shared<Applet>(runtime);
}
#endif

}  // namespace Port::Keyboard
