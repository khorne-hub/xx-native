// MHXX crossplay (docs/research/crossplay.md): MH4N_XPLAY=1 (server MH4N_XPLAY_SERVER, default 127.0.0.1:39510;
// key MH4N_XPLAY_KEY) makes the game's local hubs crossplay hubs, with the players of this port and of the MHGU port:
// the engine's P2P-library wrapper (a command queue run by its own thread) gets the commands of a hub answered here,
// over the hub server's link 0x3800 (xplink.c, the same file as the MHGU port's).
//
// Replaced, at the "xt:" hook points of XX 1.4 (config/xx/hooks.txt): the executors of create (0x28), search (0x29)
// and join (0x2a); leave's request (0x2b, run inline by the worker: answered at once); the two data calls; the station
// events after the worker's own step (0x0b / 0x19). Start and stop (0x26, 0x27) stay the library's. The fields are the
// ones the library's code leaves (traced in the port's crossplay research).
#include "xx_xplay.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <ctime>
#include <cstdint>
#include <iterator>
#include <string_view>

#include <fmt/format.h>

extern "C" {
#include "recomp.h"
#include "xplink.h"
}

namespace XxXplay {
namespace {

constexpr u32 W_CMD = 0x9c, W_SUB = 0xa4, W_RES = 0xb0;
constexpr u32 W_SR_N = 0xb34c, W_SR = 0xb350, SR_SIZE = 0x31c;  // search results: count, entries
constexpr u32 W_A50 = 0xeb48, W_APP = 0xeb98, W_COUNT = 0xec9c, W_MAXP = 0xeca0;
constexpr u32 W_CHOICE = 0xedc8, W_INSESS = 0xedd5, W_TIME = 0xf320;
constexpr u32 W_MYST = 0x2ad8c, W_STTAB = 0x2ad90, W_INFO2 = 0x2b4b0, W_PIARES = 0x2b750;
constexpr u32 W_LEFT = 0x30851, W_QN = 0x30868, W_Q = 0x3086c;
constexpr u32 FN_TICKS = 0x00afc3e4, TICKS_ARG = 0x00dba248;
constexpr u32 RES_NOTHING = 0x2c09, RES_FAIL = 0x2c26;
constexpr int MAX_STATIONS = 12;
// the messages MHGU writes another way (nFestaNetwork::netPlayerSystemInfoRequestData: the platform's fields;
// netDLCQuestImage: bigger here, and the DLC is not the other game's), by their vtables
constexpr u32 VT_SYSINFO = 0x00d02510, VT_DLCIMG = 0x00cffa68;

bool on = false;
u64 my_uid = 0;
volatile int sess = 0;  // 0 none, 1 making / joining, 2 in a session
int pending = 0;
u64 found_id[XPL_MAX_HUBS];
int found_n = 0;
u8 listed_app[0x104];
std::function<void(const std::string&)> logger;
// (the app's) the hub server as set, and the key: a hub or a search uses the server only once the notice about
// playing online was let go (online: -1 nobody said, the test runner; 0 not yet; 1 yes), else the local network alone
std::string cfg_server, cfg_key;
std::atomic<int> online{-1};
std::atomic<bool> online_wish{false};
std::atomic<int> notice{0};       // (for the app to show over the game, once: 1 the server doesn't take the link)
std::atomic<bool> ended{false};   // (the link to the hub's host is gone: what the game sends goes nowhere)

u8* M(RCtx* ctx, u32 a) { return ctx->mem + a; }
u32 R32(RCtx* ctx, u32 a) { u32 v; std::memcpy(&v, M(ctx, a), 4); return v; }
u16 R16(RCtx* ctx, u32 a) { u16 v; std::memcpy(&v, M(ctx, a), 2); return v; }
void W8(RCtx* ctx, u32 a, u32 v) { *M(ctx, a) = static_cast<u8>(v); }
void W32(RCtx* ctx, u32 a, u32 v) { std::memcpy(M(ctx, a), &v, 4); }
void W64(RCtx* ctx, u32 a, u64 v) { std::memcpy(M(ctx, a), &v, 8); }
u64 R64(RCtx* ctx, u32 a) { u64 v; std::memcpy(&v, M(ctx, a), 8); return v; }

void Log(const char* fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    size_t n = std::strlen(b);
    while (n && b[n - 1] == '\n') b[--n] = 0;
    if (logger) logger(b);
}

/// A game function's u64 result (r0:r1), the caller's registers kept.
u64 Call64(RCtx* ctx, u32 function, u32 arg) {
    u32 regs[16];
    std::memcpy(regs, ctx->r, sizeof regs);
    const u32 flags[4] = {ctx->fn, ctx->fz, ctx->fc, ctx->fv};
    const u32 expect_next = ctx->expect_next;
    ctx->expect_next = 0;
    ctx->r[0] = arg;
    ctx->r[14] = function;
    rc_call(ctx, function);
    const u64 v = static_cast<u64>(ctx->r[1]) << 32 | ctx->r[0];
    std::memcpy(ctx->r, regs, sizeof regs);
    ctx->fn = flags[0], ctx->fz = flags[1], ctx->fc = flags[2], ctx->fv = flags[3];
    ctx->expect_next = expect_next;
    return v;
}

/// The command done: its result, the queue free (the worker holds the wrapper's lock around its executors).
void Finish(RCtx* ctx, u32 w, u32 res) {
    W32(ctx, w + W_RES, res);
    W32(ctx, w + W_SUB, 0);
    W32(ctx, w + W_CMD, 0);
}

void QueueEvent(RCtx* ctx, u32 w, int station, int ev) {
    const u32 n = R32(ctx, w + W_QN);
    if (n < 16) {
        W8(ctx, w + W_Q + 8 * n, station);
        W32(ctx, w + W_Q + 8 * n + 4, ev);
    }
    W32(ctx, w + W_QN, n + 1);
}

// (1.2) UTF-8 text into the game's UTF-16 (max_chars and its final 0), each character as MHXX's font can show it
// (xpl_xx_fold: no Latin-1 in it; kana and kanji are)
void PutUtf16(RCtx* ctx, u32 at, const char* s, int max_chars) {
    char t[256];
    xpl_xx_fold_utf8(s, t, sizeof t);
    xpl_utf8_to_utf16(t, M(ctx, at), max_chars + 1);
}
// (1.2) UTF-8 text as MHXX's font can show it, still UTF-8 (xpl_xx_fold)
void FoldUtf8(const char* s, char* out, size_t cap) { xpl_xx_fold_utf8(s, out, cap); }
// The game's UTF-16 to UTF-8, whole (1.2: past U+07FF each character was a '?' - Japanese names among them)
void Utf16ToUtf8(RCtx* ctx, u32 at, int max_chars, char* out, size_t cap) { xpl_utf16_to_utf8(M(ctx, at), max_chars, out, cap); }
// (tests, 1.2) MH4U_TEST_XPLAY_HUB=<UTF-8>: the hub's message as listed (the game's own left as it is): a hub's name in a
// script the game can't type here, for the crossplay's names
void TestHubName(u8* app) {
#ifdef _WIN32  // (the environment's UTF-16: getenv's is the ANSI page's, where Japanese is '?')
    const wchar_t* w = _wgetenv(L"MH4U_TEST_XPLAY_HUB");
    if (w == nullptr || *w == 0) return;
    char t[200];
    xpl_utf16_to_utf8(reinterpret_cast<const uint8_t*>(w), static_cast<int>(std::wcslen(w)), t, sizeof t);
#else
    const char* t = std::getenv("MH4U_TEST_XPLAY_HUB");
    if (t == nullptr || *t == 0) return;
#endif
    xpl_utf8_to_utf16(t, app + 0x18, 0x1c / 2);
}

/// What the library's station callback (0x377bxx) leaves for a station that joined / left (local mode).
void StationJoin(RCtx* ctx, u32 w, const XplPeer& p) {
    const int st = p.station;
    if (st >= MAX_STATIONS) return;
    const u64 cid = static_cast<u64>(0x893a8600u + st + 1) << 32 | static_cast<u32>(p.uid ^ (p.uid >> 32)) | 1;
    W64(ctx, w + W_STTAB + 8 * st, cid);
    const u32 in = w + W_INFO2 + 0x38 * st;
    std::memset(M(ctx, in), 0, 0x38);
    W32(ctx, in + 4, static_cast<u32>(st + 1) | static_cast<u32>(p.uid & 0xffff0000u));
    W32(ctx, in + 8, static_cast<u32>(p.uid));
    W32(ctx, in + 0xc, static_cast<u32>(p.uid >> 32));
    PutUtf16(ctx, in + 0x14, p.nick[0] ? p.nick : p.name, 10);
    W64(ctx, in + 0x30, cid);
    W32(ctx, w + W_COUNT, R32(ctx, w + W_COUNT) + 1);
    W64(ctx, w + W_TIME, Call64(ctx, FN_TICKS, TICKS_ARG));
    QueueEvent(ctx, w, st, 0);
    Log("[xplay] station %d: %s joined (%s)", st, p.name, p.game == XPL_GAME_XX ? "MHXX" : "MHGU");
}
void StationLeave(RCtx* ctx, u32 w, int st) {
    if (st < 0 || st >= MAX_STATIONS || !R64(ctx, w + W_STTAB + 8 * st)) return;
    W64(ctx, w + W_STTAB + 8 * st, 0);
    if (R32(ctx, w + W_COUNT)) W32(ctx, w + W_COUNT, R32(ctx, w + W_COUNT) - 1);
    QueueEvent(ctx, w, st, 1);
    Log("[xplay] station %d left", st);
}
void DrainEvents(RCtx* ctx, u32 w) {
    int kind = 0, st = 0;
    while (xpl_event(&kind, &st)) {
        XplPeer p;
        if (kind == XPL_EV_JOIN && xpl_peer(st, &p)) StationJoin(ctx, w, p);
        else if (kind == XPL_EV_LEAVE) StationLeave(ctx, w, st);
        else if (kind == XPL_EV_ENDED && !ended.exchange(true))  // (the host's stations left above: the game says so)
            Log("[xplay] the link to the hub's host is gone: the hub ended");
    }
}

void MePeer(RCtx* ctx, u32 w, XplPeer& p, bool host) {
    std::memset(&p, 0, sizeof p);
    p.game = XPL_GAME_XX;
    p.uid = my_uid;
    if (host) Utf16ToUtf8(ctx, w + W_APP + 0x4c, 10, p.name, sizeof p.name);
    if (!p.name[0]) std::snprintf(p.name, sizeof p.name, "Hunter");
    std::snprintf(p.nick, sizeof p.nick, "%s", p.name);
}

// (the app's 1.0.0) A hub server that answers but doesn't take the crossplay link (its ERROR "version": an older server
// that only lists MHGU's own hubs), told apart from one that doesn't answer: ServerRefused() for the app's settings
std::atomic<bool> refused{false};
void ServerRefusal() {
    const bool now = xpl_server_error() == XPL_ERR_VERSION;
    if (now && !refused.load()) {
        Log("[xplay] the hub server %s doesn't take the crossplay link (it answered: another version)", xpl_server());
        notice = 1;  // (over the game, as MHGU's port shows it)
    }
    if (xpl_server_error() >= 0) refused = now;  // (no answer: as it was)
}

// The server for a hub or a search now: the one set, once the notice about playing online was let go; until then the
// local network alone (it doesn't reach the internet), and the app is asked to show the notice
bool IsOff(const std::string& v) {  // ("off" in any case: no hub server, as xplink.c reads it)
    return v.size() == 3 && (v[0] | 0x20) == 'o' && (v[1] | 0x20) == 'f' && (v[2] | 0x20) == 'f';
}
void ApplyServer() {
    const bool lan_only = online.load() == 0 && !cfg_server.empty() && !IsOff(cfg_server);
    xpl_config(lan_only ? "off" : cfg_server.c_str(), cfg_key.c_str(), nullptr);
    if (lan_only) {
        online_wish = true;
        Log("[xplay] hub server %s: not asked until the notice about playing online is closed: the local network only for now",
            cfg_server.c_str());
    }
}

// ---- the executors (r0: the wrapper; the worker runs one again each pass until the command is cleared)
void ExeHost(RCtx* ctx, RFunc) {
    const u32 w = ctx->r[0];
    if (pending != 0x28) {
        XplListing l;
        std::memset(&l, 0, sizeof l);
        l.game = XPL_GAME_XX;
        l.max = static_cast<u8>(R32(ctx, w + W_MAXP) ? R32(ctx, w + W_MAXP) : 4);
        l.count = 1;
        l.uid = my_uid;
        XplPeer me;
        MePeer(ctx, w, me, true);
        std::memcpy(l.name, me.name, sizeof l.name);
        std::memcpy(l.nick, me.nick, sizeof l.nick);
        std::memcpy(l.a50, M(ctx, w + W_A50), 0x50);
        std::memcpy(l.app, M(ctx, w + W_APP), 0x104);
        std::memcpy(listed_app, l.app, sizeof listed_app);
        TestHubName(l.app);
        W8(ctx, w + W_LEFT, 0);
        pending = 0x28;
        sess = 1;
        ended = false;
        ApplyServer();
        xpl_host(&l, &me);
        Log("[xplay] creating a crossplay hub on %s (up to %u)", xpl_server(), l.max);
        rc_hook_return(ctx);
        return;
    }
    const int s = xpl_state();
    if (s == XPL_CONNECTING) {
        rc_hook_return(ctx);
        return;
    }
    pending = 0;
    if (s != XPL_UP) {
        sess = 0;
        ServerRefusal();
        xpl_leave();
        Log("[xplay] the hub could not be created");
        Finish(ctx, w, RES_FAIL);
        rc_hook_return(ctx);
        return;
    }
    DrainEvents(ctx, w);  // (station 0: me)
    W8(ctx, w + W_MYST, 0);
    W8(ctx, w + W_MYST + 1, 0);
    W8(ctx, w + W_INSESS, 1);
    sess = 2;
    Finish(ctx, w, 0);
    rc_hook_return(ctx);
}

void ExeSearch(RCtx* ctx, RFunc) {
    const u32 w = ctx->r[0];
    static XplHub hubs[XPL_MAX_HUBS];
    ApplyServer();
    int n = xpl_list(hubs, XPL_MAX_HUBS);
    ServerRefusal();
    if (n < 0) n = 0;
    const u32 max = R32(ctx, w + 0xb2ac);  // (req29's r1: the most it shows)
    if (max && static_cast<u32>(n) > max) n = static_cast<int>(max);
    for (int i = 0; i < n; ++i) {
        const XplListing& l = hubs[i].l;
        const u32 e = w + W_SR + SR_SIZE * i;
        std::memset(M(ctx, e), 0, SR_SIZE);
        W32(ctx, e + 0xc, 1);
        W32(ctx, e + 0x10, 1);
        u8 app[0x104];
        xpl_app_convert(l.game, XPL_GAME_XX, l.app, app);
        std::memcpy(M(ctx, e + 0x50), app, 0x104);
        const u32 cnt = l.count ? l.count : 1, mx = l.max ? l.max : 4;
        W32(ctx, e + 0x154, cnt);
        W32(ctx, e + 0x158, mx);
        W32(ctx, e + 0x164, cnt);
        W32(ctx, e + 0x168, mx);
        W32(ctx, e + 0x280, w + W_PIARES + 0x480 * i);  // (the choice: the library's result object of this place)
        char nick[sizeof l.nick];  // (1.2: as MHXX's font can show it)
        FoldUtf8(l.nick, nick, sizeof nick);
        for (int k = 0; k < 0x1f && nick[k]; ++k) W8(ctx, e + 0x28c + k, static_cast<u8>(nick[k]));
        W32(ctx, e + 0x2ac + 0x2c, 0x40);
        W32(ctx, e + 0x2ac + 0x30, 0x13);
        W32(ctx, e + 0x2ac + 0x38, 0xfd000000);
        found_id[i] = hubs[i].id;
        Log("[xplay] found hub %llx: %s's (%s, %u of %u)", static_cast<unsigned long long>(hubs[i].id), l.name,
            l.game == XPL_GAME_XX ? "MHXX" : "MHGU", cnt, mx);
    }
    found_n = n;
    W32(ctx, w + W_SR_N, static_cast<u32>(n));
    Finish(ctx, w, 0);
    rc_hook_return(ctx);
}

void ExeJoin(RCtx* ctx, RFunc) {
    const u32 w = ctx->r[0];
    if (pending != 0x2a) {
        const u32 ch = R32(ctx, w + W_CHOICE);
        int idx = -1;
        for (int i = 0; i < found_n; ++i)
            if (ch == w + W_PIARES + 0x480 * i) idx = i;
        if (idx < 0) {
            Log("[xplay] join: not a hub of the last search (%x)", ch);
            Finish(ctx, w, RES_FAIL);
            rc_hook_return(ctx);
            return;
        }
        XplPeer me;
        MePeer(ctx, w, me, false);
        W8(ctx, w + W_LEFT, 0);
        pending = 0x2a;
        sess = 1;
        ended = false;
        xpl_join(found_id[idx], &me);
        Log("[xplay] joining hub %llx", static_cast<unsigned long long>(found_id[idx]));
        rc_hook_return(ctx);
        return;
    }
    const int s = xpl_state();
    if (s == XPL_CONNECTING) {
        rc_hook_return(ctx);
        return;
    }
    pending = 0;
    if (s != XPL_UP) {
        sess = 0;
        xpl_leave();
        Finish(ctx, w, RES_FAIL);
        rc_hook_return(ctx);
        return;
    }
    DrainEvents(ctx, w);  // (me first, then the host and the others)
    W8(ctx, w + W_MYST, static_cast<u32>(xpl_station()));
    W8(ctx, w + W_MYST + 1, 0);
    W8(ctx, w + W_INSESS, 1);
    sess = 2;
    Finish(ctx, w, 0);
    rc_hook_return(ctx);
}

/// Leave's request (r0 the wrapper): the library's worker would run it inline; here it is done at once.
void ReqLeave(RCtx* ctx, RFunc original) {
    if (sess == 0 && pending == 0) {
        original(ctx);
        return;
    }
    const u32 w = ctx->r[0];
    if (R32(ctx, w + W_CMD) != 0) {  // (the queue is busy: the caller asks again)
        ctx->r[0] = 0;
        rc_hook_return(ctx);
        return;
    }
    const int mine = *M(ctx, w + W_MYST);
    sess = 0;
    pending = 0;
    ended = false;
    xpl_leave();
    W8(ctx, w + W_MYST, 0xfd);
    W8(ctx, w + W_INSESS, 0);
    for (int st = 0; st < MAX_STATIONS; ++st)
        if (st != mine) StationLeave(ctx, w, st);
    StationLeave(ctx, w, mine);
    W8(ctx, w + W_LEFT, 1);
    W32(ctx, w + W_RES, 0);
    ctx->r[0] = 1;
    rc_hook_return(ctx);
}

/// The worker's own step: the library's, then the link's station events, and the hub's data listed again when the
/// game changed it (the players' names).
void Step(RCtx* ctx, RFunc original) {
    const u32 w = ctx->r[0];
    original(ctx);
    if (sess != 2) return;
    // (a hub open on the local network is up before the server answers its listing: a refusal that comes later)
    if (xpl_server_error() == XPL_ERR_VERSION && !refused.load()) ServerRefusal();
    u32 regs[16];
    std::memcpy(regs, ctx->r, sizeof regs);
    DrainEvents(ctx, w);
    if (xpl_station() == 0 && std::memcmp(listed_app, M(ctx, w + W_APP), 0x104) != 0) {
        XplListing l;
        std::memset(&l, 0, sizeof l);
        l.game = XPL_GAME_XX;
        l.max = static_cast<u8>(R32(ctx, w + W_MAXP) ? R32(ctx, w + W_MAXP) : 4);
        l.uid = my_uid;
        XplPeer me;
        MePeer(ctx, w, me, true);
        std::memcpy(l.name, me.name, sizeof l.name);
        std::memcpy(l.nick, me.nick, sizeof l.nick);
        std::memcpy(l.a50, M(ctx, w + W_A50), 0x50);
        std::memcpy(l.app, M(ctx, w + W_APP), 0x104);
        std::memcpy(listed_app, l.app, sizeof listed_app);
        TestHubName(l.app);
        xpl_update(&l);
    }
    std::memcpy(ctx->r, regs, sizeof regs);
}

void Send(RCtx* ctx, RFunc original) {
    if (sess != 2) {
        original(ctx);
        return;
    }
    const u32 res = ctx->r[1], buf = ctx->r[2], len = ctx->r[3];
    const int to = static_cast<int>(R32(ctx, ctx->r[13]) & 0xff);
    const bool ok = !ended.load() && xpl_send(to, M(ctx, buf), len);  // (after the host is gone: not sent, until the game leaves)
    if (!ok && !ended.load()) {  // (research: what the link did not take, by destination)
        static int said = 0;
        if (said++ < 60) Log("[xplay] a send to station 0x%x (%u bytes) not taken", to, len);
    }
    if (res) W32(ctx, res, ok ? 0 : RES_FAIL);
    rc_hook_return(ctx);
}

void Recv(RCtx* ctx, RFunc original) {
    if (sess != 2) {
        original(ctx);
        return;
    }
    const u32 res = ctx->r[1], buf = ctx->r[2], cap = ctx->r[3];
    const u32 plen = R32(ctx, ctx->r[13]), pst = R32(ctx, ctx->r[13] + 4);
    int from = 0;
    const int n = xpl_recv(&from, M(ctx, buf), cap);
    if (n < 0) {
        if (res) W32(ctx, res, RES_NOTHING);
        if (plen) W32(ctx, plen, 0);
    } else {
        if (plen) W32(ctx, plen, static_cast<u32>(n));
        if (pst) W8(ctx, pst, static_cast<u32>(from));
        if (res) W32(ctx, res, 0);
    }
    rc_hook_return(ctx);
}

bool GuInHub() {
    XplPeer ps[XPL_MAX_PEERS];
    const int n = xpl_peers(ps, XPL_MAX_PEERS);
    for (int i = 0; i < n; ++i)
        if (ps[i].game == XPL_GAME_GU) return true;
    return false;
}

/// sRemoteProcedure's send: the messages MHGU writes another way are not sent to a hub with MHGU players (MHGU's port
/// does the same the other way): netDLCQuestImage, and the kinds of netPlayerSystemInfoRequestData whose fields differ
/// (its reader picks the fields by the kind, +8: 0 the approach context, 512 bytes here and 2 there; 3 the room
/// settings, 46 / 54; 4 the screen name, 24 / 12; 1 and 2, the kind alone or with the UGC id, are the same in both).
void RpcSend(RCtx* ctx, RFunc original) {
    const u32 m = ctx->r[1];
    static const bool rpclog = [] { const char* e = std::getenv("MH4N_XPLAY_RPCLOG"); return e && *e == '1'; }();
    if (rpclog && sess == 2 && m) {  // MH4N_XPLAY_RPCLOG=1: every message sent in a session (but the hub's positions)
        static u32 last_vt = 0, said = 0;
        const u32 vt = R32(ctx, m);
        // (not the positions: netPlPositionLobby/Quest/QuestBlend/QuestBubble/QuestHang, netOtPosition; the first
        // fields as words, +8 on)
        const bool pos = vt == 0x00d00090 || vt == 0x00d000cc || vt == 0x00d00f3c || vt == 0x00d0133c ||
                         vt == 0x00d00cd0 || vt == 0x00cff410;
        if (!pos && said++ < 4000)
            Log("[xplay] rpc out vt %08x to %x flags %x hdr %x: %08x %08x %08x %08x %08x %08x", vt, ctx->r[2], ctx->r[3],
                R32(ctx, ctx->r[13]), R32(ctx, m + 8), R32(ctx, m + 12), R32(ctx, m + 16), R32(ctx, m + 20),
                R32(ctx, m + 24), R32(ctx, m + 28));
        last_vt = vt;
    }
    if (sess == 2 && m) {
        const u32 vt = R32(ctx, m);
        if (vt == VT_SYSINFO || vt == VT_DLCIMG) {
            const int kind = vt == VT_SYSINFO ? *M(ctx, m + 8) : -1;
            const bool drop = (vt == VT_DLCIMG || (kind != 1 && kind != 2)) && GuInHub();
            static int said = 0;
            if (said++ < 40)
                Log("[xplay] %s kind %d to %x flags %x%s", vt == VT_SYSINFO ? "netPlayerSystemInfoRequestData" : "netDLCQuestImage",
                    kind, ctx->r[2], ctx->r[3], drop ? ": not sent (MHGU players in the hub)" : "");
            if (drop) {
                rc_hook_return(ctx);
                return;
            }
        }
    }
    original(ctx);
}

}  // namespace

bool ServerRefused() { return refused.load(); }
void SetOnlineAllowed(bool yes) { online = yes ? 1 : 0; }
bool TakeOnlineNoticeWish() { return online_wish.exchange(false); }
int TakeNotice() { return notice.exchange(0); }

bool Enabled() {
    static int v = -1;
    if (v < 0) {
        const char* e = std::getenv("MH4N_XPLAY");
        v = e != nullptr && *e && *e != '0';
    }
    return v != 0;
}

int Install(const RCodeInfo& info, std::vector<std::string>& log, std::function<void(const std::string&)> lg) {
    if (!Enabled()) return 0;
    logger = std::move(lg);
    const char* srv = std::getenv("MH4N_XPLAY_SERVER");
    const char* key = std::getenv("MH4N_XPLAY_KEY");
    cfg_server = srv && *srv ? srv : "127.0.0.1:39510";
    cfg_key = key ? key : "";
    xpl_config(cfg_server.c_str(), cfg_key.c_str(), Log);
    u64 t = static_cast<u64>(std::time(nullptr)) * 0x9e3779b97f4a7c15ull ^
            reinterpret_cast<uintptr_t>(&on) * 0xbf58476d1ce4e5b9ull;
    t ^= t >> 31;
    my_uid = (t & 0x00ffffffffffffffull) | 0x5800000000000000ull;  // (high byte 0x58: a player of this port)
    struct H { const char* name; RHookFn fn; };
    const H hooks[] = {{"xt:exe28", ExeHost}, {"xt:exe29", ExeSearch}, {"xt:exe2a", ExeJoin}, {"xt:req2b", ReqLeave},
                       {"xt:req0b19", Step},  {"xt:psend", Send},     {"xt:precv", Recv}};
    // (newer libraries only: without it, a mixed hub still works, the platform's message read as it comes)
    const H extra[] = {{"xt:rpcsend", RpcSend}};
    auto set_all = [&](const H* hs, size_t n) {
        int set = 0;
        for (size_t k = 0; k < n; ++k)
            for (u32 i = 0; info.hook_names && i < info.hook_count; ++i)
                if (info.hook_names[i] && std::string_view(info.hook_names[i]) == hs[k].name &&
                    info.set_hook(info.hook_addrs[i], hs[k].fn))
                    ++set;
        return set;
    };
    const int set = set_all(hooks, std::size(hooks));
    const int more = set_all(extra, std::size(extra));
    on = set == static_cast<int>(std::size(hooks));
    log.push_back(fmt::format("MHXX crossplay hubs: {} of {} hook points set (+{} of {} filters), hub server {}, link {:#x}, "
                              "player id {:016x}",
                              set, std::size(hooks), more, std::size(extra), xpl_server(), XPL_LINK_PROTO, my_uid));
    return set;
}

}  // namespace XxXplay
