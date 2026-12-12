// ---- MHXX and Generations: the picture's shape (included by hooks.cpp in its MHXX section, inside its anonymous
// namespace) ------------------------------------------------------------------------------------------------------
// Widescreen (the 3D view widened, and the top screen rendered wider) and the field of view, with MH4U's and MH3U's
// options (Options above: widescreen, wide_render, wide_rows_max, fov; the app's rows and mh4u.ini keys), on these
// games' own objects. The engine is the same MT Framework: MH4U's functions (docs/research/widescreen.md) have twins
// here, found from the classes' vtables (config/<version>/mt_vtables.tsv) and by reading the code beside MH4U's
// (docs/research/mhxx-widescreen.md). sCamera, sCamera::Viewport, sLtRender and nDraw::Scene have the same sizes in XX
// and Generations, and the same fields: only the globals' and the functions' addresses differ by version.

// The addresses that are not hook points, by version: its code's size tells them apart (XX v1.0 and v1.4 share a
// program id; RCodeInfo::text_size, config/versions.json's text segment)
struct MhxxWideVersion {
    const char* name;
    u64 title;
    u32 text_size;
    u32 sltrender;          // [ ]: sLtRender* (its constructor stores it, then makes the scene target)
    u32 scamera;            // [ ]: sCamera* (sFestaCamera; sCamera::update and updateRegion read it)
    u32 scene_ctor_return;  // sLtRender's constructor, after its call of nDraw::Scene::Scene (the main scene target's)
    u32 scene_remake_return;  // the same after sLtRender's remake of the target (its render settings changed: the
                              // anti-aliasing, say), which frees it and makes it again with the same 240 x 400
    u32 rgui_vtable;          // rGUI's (mt_vtables.tsv): the resource a GUI unit draws, to tell its full-screen pictures
};
constexpr MhxxWideVersion MHXX_WIDE_VERSIONS[] = {
    {"XX v1.4", MHXX_PROGRAM, 0x00AF2438, 0x00d4bf48, 0x00d4bf1c, 0x00a18fa8, 0x00a12bc4, 0x00cf6e24},
    // (XX v1.4 with the Spanish patch: v1.4's addresses; its library's text runs on to the end of the patch's own code
    // past .text, config/versions.json "code_past_text", so its code size is another)
    {"XX v1.4 (Spanish patch)", MHXX_PROGRAM, 0x00AF3000, 0x00d4bf48, 0x00d4bf1c, 0x00a18fa8, 0x00a12bc4, 0x00cf6e24},
    {"XX v1.0", MHXX_PROGRAM, 0x00AE5700, 0x00d3efd0, 0x00d3efa4, 0x00a0c624, 0x00a06240, 0x00ce99ec},
    {"Generations v1.0", MHGEN_PROGRAM, 0x00B1EC0C, 0x00db7e44, 0x00db7e18, 0x00a3b5d0, 0x00a351ec, 0x00d6d414},
};
const MhxxWideVersion* mhxx_wide = nullptr;  // (this library's version, InstallMhxx; null: none of the above)

// sLtRender (0x8b80 bytes in all three): MH4U's fields 0x88 earlier (MH4U's sLtRender is 0x8ab8)
constexpr u32 MHXX_SLTRENDER_SCENE = 0x6ba0;           // nDraw::Scene*: the main render target (MH4U +0x6c28)
constexpr u32 MHXX_SLTRENDER_TOP_TRANSFER_Y = 0x6d94;  // u32: first row of the top screen in the target (112)
constexpr u32 MHXX_SLTRENDER_BOTTOM_TRANSFER_Y = 0x6d9c;  // u32: the bottom screen's (112)
// sCamera (0xe18): 8 viewports of 0x1a8 bytes at +0x18 (sCamera::update), each with its camera at +0x04, the texture of
// a sub-scene at +0x0c (the region is then that texture's), mVisible +0x10, mMode +0x15, mDisplay +0x16 (0 top, 1
// bottom) and its region {x0, y0, x1, y1} at +0x28 (updateRegion; MH4U's +0x24, a word further on)
constexpr u32 MHXX_SCAMERA_VIEWPORTS = 0x18, MHXX_VIEWPORT_SIZE = 0x1a8;
constexpr u32 MHXX_VIEWPORT_CAMERA = 0x04, MHXX_VIEWPORT_SCENE_TEXTURE = 0x0c, MHXX_VIEWPORT_MODE = 0x15,
              MHXX_VIEWPORT_DISPLAY = 0x16, MHXX_VIEWPORT_Y0 = 0x2c, MHXX_VIEWPORT_Y1 = 0x34;
// cDraw (the draw context): its viewport {x0, y0, x1, y1} (cDraw::setViewport writes it and sets bit 3 of +0x128: the
// GPU's viewport is written again before the next draw), as MH4U's
constexpr u32 MHXX_CDRAW_DIRTY = 0x128, MHXX_CDRAW_VIEWPORT = 0x12c;
constexpr u32 MHXX_CDRAW_VIEWPORT_DIRTY = 0x8;

u32 MhxxRender(RCtx* ctx) {
    return mhxx_wide ? rd32(ctx, mhxx_wide->sltrender) : 0;
}

// sLtRender's render settings word, the one its properties' setters write (MH4U's SLTRENDER_RENDER_FLAGS, 0x88 earlier
// as the fields above), the same in the three versions: mULCDEnableEdit's setter sets and clears bit 0x40 of +0x6b20 (XX
// v1.4 0x00a1342c, XX v1.0 0x00a06aa8, Generations 0x00a35a54), mDitherDisplay0's bit 0x100000 (0x00a15e40, 0x00a094bc,
// 0x00a38468) and mDitherDisplay1's bit 0x200000 (0x00a15e5c, 0x00a094d8, 0x00a38484). sLtRender's frame (XX v1.4
// 0x00a1647c) copies the word into the current one (+0x6b1c); a change of bit 0x40 also sets the display mode
// (nngxSetDisplayMode 0x700 / 0x702) and waits, the dither bits are only copied.
constexpr u32 MHXX_SLTRENDER_RENDER_FLAGS = 0x6b20;
u32 mhxx_render_flags_seen = ~0u;  // (the word as the game had it, logged once)
bool mhxx_stereo_cleared = false;  // bit 0x40 was the game's and is cleared by MhxxRenderFlags (given back out of the world)

/// As MH4U's Frame, every frame: the render settings word's bits the options clear and set. Without dither (the app's
/// dither switch, `dither = off`) the two dither bits are cleared, from the first frame, as MH4U's and MH3U's: no dither
/// pattern on either screen. These games draw the top screen once per eye while mULCDEnableEdit is set, even with the 3D
/// slider at 0 (a second pass of ~110 draws into the scene target, then a copy of it into the other eye's buffer, which no
/// transfer shows): without stereo_3d (the default, as MH4U's and MH3U's) the bit is cleared and the top screen drawn
/// once, the eye that is shown. That bit (from stereo_3d or render_flags_clear) only while the hunter is in a town or a
/// quest (GameState's place), a rule found by trying: cleared from the first frame, the game stayed in its first logos
/// for most of a minute on the PC, its cause not looked into. Out of a town or a quest (back to the title, say) the bit
/// is given back as the game had it, so the front end always runs as the game set it up. MH4N_XX_STEREO=1 leaves the
/// bit as the game has it (an A/B aid, as stereo_3d = on).
void MhxxRenderFlags(RCtx* ctx) {
    static const bool keep = [] {
        const char* v = std::getenv("MH4N_XX_STEREO");
        return v != nullptr && *v == '1';
    }();
    const int place = Xx::State().place;
    const bool in_world = place == GameState::PLACE_TOWN || place == GameState::PLACE_QUEST;
    u32 clear = options.render_clear | (options.dither ? 0 : RENDER_DITHER) | (options.stereo_3d || keep ? 0 : RENDER_STEREO);
    if (!in_world || keep) {
        clear &= ~RENDER_STEREO;
    }
    const u32 render = MhxxRender(ctx);
    if (render == 0) {
        return;
    }
    const u32 flags = rd32(ctx, render + MHXX_SLTRENDER_RENDER_FLAGS);
    if (mhxx_render_flags_seen == ~0u) {
        mhxx_render_flags_seen = flags;
        LogInfo("MHXX: the game's render settings {:08X} (stereo {}, dither {})", flags,
                (flags & RENDER_STEREO) != 0 ? "on" : "off", (flags & RENDER_DITHER) != 0 ? "on" : "off");
    }
    u32 want = (flags & ~clear) | options.render_set;
    if ((clear & RENDER_STEREO) != 0 && (flags & RENDER_STEREO) != 0) {
        mhxx_stereo_cleared = true;
    } else if (!in_world && mhxx_stereo_cleared) {
        want |= RENDER_STEREO;  // (the game's own value back, out of the world)
        mhxx_stereo_cleared = false;
    }
    if (want != flags) {
        wr32(ctx, render + MHXX_SLTRENDER_RENDER_FLAGS, want);
    }
}

/// Whether `camera` draws somewhere else than the top screen's picture: a viewport of the bottom screen, or one that
/// draws into a texture of its own (a sub-scene: the equipment's preview, say). Those keep their projection; a camera
/// in no viewport (the GUI's own, to place its marks over the world) gets the top screen's, as MH4U's.
bool MhxxElsewhere(RCtx* ctx, u32 camera) {
    const u32 scamera = mhxx_wide ? rd32(ctx, mhxx_wide->scamera) : 0;
    if (scamera == 0) {
        return false;
    }
    for (u32 i = 0; i < 8; ++i) {
        const u32 vp = scamera + MHXX_SCAMERA_VIEWPORTS + i * MHXX_VIEWPORT_SIZE;
        if (rd32(ctx, vp + MHXX_VIEWPORT_CAMERA) == camera &&
            (rd8(ctx, vp + MHXX_VIEWPORT_DISPLAY) != 0 || rd32(ctx, vp + MHXX_VIEWPORT_SCENE_TEXTURE) != 0)) {
            return true;
        }
    }
    return false;
}

/// Whether `camera` is a viewport's of the top screen's picture itself (the top screen, no sub-scene of its own).
bool MhxxTopViewCamera(RCtx* ctx, u32 camera) {
    const u32 scamera = mhxx_wide ? rd32(ctx, mhxx_wide->scamera) : 0;
    for (u32 i = 0; scamera != 0 && i < 8; ++i) {
        const u32 vp = scamera + MHXX_SCAMERA_VIEWPORTS + i * MHXX_VIEWPORT_SIZE;
        if (rd32(ctx, vp + MHXX_VIEWPORT_CAMERA) == camera && rd8(ctx, vp + MHXX_VIEWPORT_DISPLAY) == 0 &&
            rd32(ctx, vp + MHXX_VIEWPORT_SCENE_TEXTURE) == 0) {
            return true;
        }
    }
    return false;
}

// (1.1) What the port's own changes to the top screen's 3D (the widening past the picture rendered, and fov) did to it,
// as the last projection of the top screen's camera had them: x and y on the picture move toward its middle by these
// (clip x and y scaled, a perspective's: the same on the screen). The marks the game places over the world without a
// camera of their own (MHXX_OVER_WORLD) are worked out from the camera's view without them: MhxxOverWorldDraw.
std::atomic<float> mhxx_view_kx{1.0f}, mhxx_view_ky{1.0f};

std::vector<u32> mhxx_cameras_traced;  // (trace_layout: the cameras whose projection was logged, by vtable)

/// The cameras' getProjMatrix(out, camera) (vtable slot 20): uFestaCamera's (the hunt's uQuestCamera, the village's
/// uVillageCamera and uSubSceneCamera don't override it), uFreeCamera's and uMotionCamera's (the cutscenes'). Each ends
/// in MtMatrix::perspective (row vectors: clip x from column 0, the -1 at m23). As MH3U's: widescreen widens or narrows
/// clip x by what wide_render's wider picture doesn't already give (an aspect ratio past the widest render, or narrower
/// than the console's: the frontend stretches or squeezes the picture to it), fov scales clip x and y alike
/// (perspective matrices only). Whole columns, as MH3U's, in case a camera multiplies a lens matrix of its own.
void MhxxProjMatrix(RCtx* ctx, RFunc original) {
    const u32 out = ctx->r[0];
    const u32 camera = ctx->r[1];
    original(ctx);
    const bool elsewhere = MhxxElsewhere(ctx, camera);
    // (the damage numbers' place: the projection a camera of the top screen's picture draws with, as it is left here,
    // after the port's own changes below: hunt_aids.cpp)
    struct TellHuntAids {
        RCtx* ctx;
        u32 camera, out;
        bool on;
        ~TellHuntAids() {
            if (on) HuntAids::Projection(ctx, camera, out);
        }
    } tell{ctx, camera, out, !elsewhere && HuntAids::DamageNumbersOn()};
    if ((options.widescreen <= 0.0f && options.fov == 1.0f) || elsewhere) {
        return;
    }
    const auto scale_column = [ctx, out](u32 column, float k) {
        for (u32 row = 0; row < 4; ++row) {
            const u32 at = out + (row * 4 + column) * 4;
            WriteF32(ctx, at, ReadF32(ctx, at) * k);
        }
    };
    if (options.trace_layout) {  // (research: the cameras this sees, once each)
        const u32 vt = rd32(ctx, camera);
        if (mhxx_cameras_traced.size() < 32 &&
            std::find(mhxx_cameras_traced.begin(), mhxx_cameras_traced.end(), vt) == mhxx_cameras_traced.end()) {
            mhxx_cameras_traced.push_back(vt);
            std::string m;
            for (int i = 0; i < 16; ++i) m += fmt::format(" {:.3f}", ReadF32(ctx, out + 4 * i));
            LogInfo("picture: projection of camera {:08x} (vtable {:08x}):{}", camera, vt, m);
        }
    }
    const float rendered = WideRows() ? WideRows() / static_cast<float>(LCD_COLUMNS) : NATIVE_ASPECT;
    float kx = 1.0f, ky = 1.0f;
    if (options.widescreen > 0.0f && std::fabs(options.widescreen - rendered) > 0.001f) {
        scale_column(0, rendered / options.widescreen);
        kx = rendered / options.widescreen;
    }
    if (options.fov != 1.0f && ReadF32(ctx, out + 60) == 0.0f) {
        const float m11 = ReadF32(ctx, out + 20);
        if (m11 > 0.0f) {
            const float fovy = 2.0f * std::atan(1.0f / m11);
            const float want = std::clamp(fovy * options.fov, 0.05f, 3.0f);
            const float k = std::tan(fovy * 0.5f) / std::tan(want * 0.5f);
            scale_column(0, k);
            scale_column(1, k);
            kx *= k, ky *= k;
        }
    }
    if (MhxxTopViewCamera(ctx, camera)) {
        mhxx_view_kx.store(kx, std::memory_order_relaxed), mhxx_view_ky.store(ky, std::memory_order_relaxed);
    }
}

/// nDraw::Scene::Scene(this, params {columns, rows, ...}): sLtRender's constructor makes the main scene target 240 x
/// 400 (its params on the stack), as MH4U's; the texture's rows are the next power of two (512), and both screens are
/// transferred from its last rows (MhxxWideTransfer). A wider top screen gets W rows: 512 of texture up to W = 512.
/// Only sLtRender's calls (their return addresses: its constructor's and its remake's): the DTI's create path makes
/// scenes too.
bool MhxxMainScene(u32 ret) {
    return mhxx_wide && (ret == mhxx_wide->scene_ctor_return || ret == mhxx_wide->scene_remake_return);
}
void MhxxSceneCtor(RCtx* ctx, RFunc original) {
    const u32 rows = WideRows();
    const u32 params = ctx->r[1];
    const u32 ret = ctx->r[14];
    if (rows && MhxxMainScene(ret) && rd32(ctx, params) == LCD_COLUMNS && rd32(ctx, params + 4) == TOP_ROWS) {
        wr32(ctx, params + 4, rows);
        LogInfo("wide render: scene target {}x{}", LCD_COLUMNS, rows);
    }
    const u32 scene = ctx->r[0];
    original(ctx);
    if (options.trace_layout && MhxxMainScene(ret)) {
        // (research: where the target's colour buffer is, beside the display buffers' addresses below)
        const u32 target = rd32(ctx, scene + SCENE_TARGET);
        const u32 textures = target ? rd32(ctx, target + TARGET_TEXTURES) : 0;
        const u32 texture = textures ? rd32(ctx, textures) : 0;
        std::string words;
        for (u32 i = 0; texture && i < 0x40; i += 4) words += fmt::format(" {:08x}", rd32(ctx, texture + i));
        LogInfo("picture: scene {:08x}, colour texture {:08x}:{}", scene, texture, words);
    }
}

/// nDraw::DisplayBuffer::init(this, columns, rows, format, ...): sLtRender::initGraphics makes the top screen's 240 x
/// 400 for each eye (the bottom screen's 240 x 320): W rows, and the frontend shows that many (as MH4U's).
void MhxxDisplayBufferInit(RCtx* ctx, RFunc original) {
    const u32 rows = WideRows();
    if (rows && ctx->r[1] == LCD_COLUMNS && ctx->r[2] == TOP_ROWS) {
        ctx->r[2] = rows;
        P().SetTopScreenRows(rows);
    }
    const u32 buffer = ctx->r[0];
    original(ctx);
    if (options.trace_layout) {  // (research: the display buffers' places and sizes)
        LogInfo("picture: display buffer {:08x} at {:08x}, {}x{} format {:x}", buffer, rd32(ctx, buffer + 0x18),
                rd32(ctx, buffer + 0x24), rd32(ctx, buffer + 0x28), rd32(ctx, buffer + 0x2c));
    }
}

/// As WideTransfer for MH4U: the display transfer copies the top screen from row `height - 400` of the scene target
/// (sLtRender's constructor writes 112, for 512 rows), so W rows start at `height - W`; the bottom screen, drawn in rows
/// 80..400 of the same target, from `height - 400`.
void MhxxWideTransfer(RCtx* ctx) {
    const u32 rows = WideRows();
    const u32 render = rows ? MhxxRender(ctx) : 0;
    const u32 scene = render ? rd32(ctx, render + MHXX_SLTRENDER_SCENE) : 0;
    const u32 target = scene ? rd32(ctx, scene + SCENE_TARGET) : 0;
    const u32 textures = target ? rd32(ctx, target + TARGET_TEXTURES) : 0;
    const u32 texture = textures ? rd32(ctx, textures) : 0;
    if (texture == 0) {
        return;
    }
    const u32 height = (rd32(ctx, texture + TEXTURE_SIZE) >> 16) & 0x7FFF;
    if (height >= rows && rd32(ctx, render + MHXX_SLTRENDER_TOP_TRANSFER_Y) != height - rows) {
        wr32(ctx, render + MHXX_SLTRENDER_TOP_TRANSFER_Y, height - rows);
        LogInfo("wide render: top screen transferred from row {} of {}", height - rows, height);
    }
    if (height >= TOP_ROWS && rd32(ctx, render + MHXX_SLTRENDER_BOTTOM_TRANSFER_Y) != height - TOP_ROWS) {
        wr32(ctx, render + MHXX_SLTRENDER_BOTTOM_TRANSFER_Y, height - TOP_ROWS);
        LogInfo("wide render: bottom screen transferred from row {} of {}", height - TOP_ROWS, height);
    }
}

// (mhxx_hud.inc: the HUD's parts, placed in MhxxGuiDraw; its research trace, once a frame)
constexpr int MHXX_HUD_PASSES_MAX = 4;  // (a unit's draws at most: hud0's four parts)
int MhxxHudDraws(RCtx* ctx, u32 unit, const std::string& path, const s32 (&v)[4], u32 rows, const s32 (&base)[4],
                 s32 (&physical)[MHXX_HUD_PASSES_MAX][4], u32 (&hide)[MHXX_HUD_PASSES_MAX]);
void MhxxHudHideGroups(RCtx* ctx, u32 hide, u32 (&was)[32]);
void MhxxHudShowGroups(RCtx* ctx, u32 hide, const u32 (&was)[32]);
void MhxxHudFrame();
void MhxxHudTreeTrace(RCtx* ctx, u32 unit, const std::string& path);
bool MhxxScopeView(RCtx* ctx, u32 unit, const std::string& path);
void MhxxOverWorldDraw(RCtx* ctx, RFunc original, u32 unit, const s32 (&v)[4], const std::string& path);

std::vector<OwnerRegion> mhxx_owner_regions;  // (as owner_regions, these games' viewports)

/// sCamera::Viewport::updateRegion(this): as UpdateRegion for MH4U, on these games' viewport fields. The regions of the
/// 400 rows (modes 0 and 2..9) are scaled to the wider picture; a region its owner set is moved by half the extra rows,
/// once; mode 0xa's rectangle is setupDraw's (a top_rows tunable). Also the frame's work that has no hook of its own:
/// the layout worked out again once the renderer is up, and the transfer rows.
void MhxxUpdateRegion(RCtx* ctx, RFunc original) {
    const u32 viewport = ctx->r[0];
    original(ctx);
    MhxxOneTick(ctx, viewport);  // (the single screen's step, once a frame: mhxx_single.inc)
    if (viewport == mhxx_one_first_viewport) MhxxHudFrame();  // (research: the HUD's trace, mhxx_hud.inc)
    if (relayout_for_overlay) {  // (as Frame: the layout worked out again on the first frame, renderer up)
        relayout_for_overlay = false;
        P().RefreshScreenLayoutFor(relayout_portrait);
    }
    const u32 rows = WideRows();
    if (!rows) {
        return;
    }
    MhxxWideTransfer(ctx);
    if (rd8(ctx, viewport + MHXX_VIEWPORT_DISPLAY) != 0 || rd32(ctx, viewport + MHXX_VIEWPORT_SCENE_TEXTURE) != 0) {
        return;
    }
    const u32 render = MhxxRender(ctx);
    if (render == 0 || rd32(ctx, render + MHXX_SLTRENDER_SCENE) == 0) {
        return;
    }
    const u8 mode = rd8(ctx, viewport + MHXX_VIEWPORT_MODE);
    if (mode == 0 || (mode >= 2 && mode <= 9)) {
        for (const u32 field : {MHXX_VIEWPORT_Y0, MHXX_VIEWPORT_Y1}) {
            const u32 y = rd32(ctx, viewport + field);
            if (y <= TOP_ROWS) {
                wr32(ctx, viewport + field, y * rows / TOP_ROWS);
            }
        }
        return;
    }
    if (mode == 0xa) {
        return;
    }
    const u32 y0 = rd32(ctx, viewport + MHXX_VIEWPORT_Y0);
    const u32 y1 = rd32(ctx, viewport + MHXX_VIEWPORT_Y1);
    auto it = std::find_if(mhxx_owner_regions.begin(), mhxx_owner_regions.end(),
                           [viewport](const OwnerRegion& r) { return r.viewport == viewport; });
    if (it != mhxx_owner_regions.end() && it->y0 == y0 && it->y1 == y1) {
        return;
    }
    if (y0 > y1 || y1 > TOP_ROWS) {
        return;
    }
    const bool whole = y0 == 0 && y1 == TOP_ROWS;
    const u32 shift = (rows - TOP_ROWS) / 2;
    const u32 new_y0 = whole ? 0 : y0 + shift;
    const u32 new_y1 = whole ? rows : y1 + shift;
    wr32(ctx, viewport + MHXX_VIEWPORT_Y0, new_y0);
    wr32(ctx, viewport + MHXX_VIEWPORT_Y1, new_y1);
    if (it == mhxx_owner_regions.end()) {
        mhxx_owner_regions.push_back({viewport, new_y0, new_y1});
    } else {
        it->y0 = new_y0;
        it->y1 = new_y1;
    }
}

// The 2D picture (rGUI: uGUI's units, uFestaGUI's, which draw these games' menus, talk windows and HUD; rLayout is only
// the system keyboard's here). uGUI's draw (slot 12) lays the unit out in the size of the cDraw's viewport (the origin
// is a global's), then nGUI::Draw's begin starts its pass, and the instance's draw (slot 23) works out the GUI's own
// projection from the cDraw's viewport as it is then and uCoord's scale (+0x60), one GUI pixel to one of the picture's
// from the viewport's corner (the GPU's viewport follows the cDraw's, bit 3 of its dirty word). So the unit is laid out
// in the console's 240 x 400 (the logical viewport: its 400 rows in the middle of the picture) and drawn in the physical
// one, where those 240 x 400 are to go, uCoord's scale making them its size: the same 400 rows while the frontend shows
// the picture at the shape it is rendered, which centres every 2D unit at its own size, as MH4U's rLayout is. When the
// frontend squeezes or widens the picture to the screen's shape (narrower than the console's 5:3, a 4:3 screen; wider
// than wide_render's widest, 20:9 and 21:9; or no wide render), the physical viewport is lower or narrower by as much,
// so the 2D comes out at its own shape, whole (smaller on a screen narrower than 5:3). The wide one is put back after.
// (Begin's own blocks, [+0x400] {2 / columns, 2 / rows} and [+0x404] {columns, rows, ...}, changed after it, move
// nothing: tried.)
// A unit placed over the world by a camera of its own (+0x160: the marks over the monsters and the hunters) keeps the
// wide viewport, which its camera's projection already fills.
constexpr u32 MHXX_GUI_CAMERA = 0x160;
constexpr u32 MHXX_GUI_SCALE = 0x60;  // (uCoord's scale, x and y)
// (where begin keeps the viewport size it wrote, above, and the pass's colour, a global's bytes / 255: research only)
constexpr u32 MHXX_CDRAW_GUI_PROJECTION = 0x400, MHXX_CDRAW_GUI_COLOUR = 0x7d8;
std::vector<u32> mhxx_gui_traced;  // (trace_layout: the GUI units logged)

/// A 2D unit's draw on the top screen: the viewport its layout takes and the one the GPU draws it in.
struct MhxxGuiPass {
    u32 cdraw = 0;  // (0: no unit placed)
    s32 logical[4] = {};
    s32 physical[4] = {};
};
MhxxGuiPass mhxx_gui_pass;

void MhxxSetViewport(RCtx* ctx, u32 cdraw, const s32 (&v)[4]) {
    for (u32 i = 0; i < 4; ++i) {
        wr32(ctx, cdraw + MHXX_CDRAW_VIEWPORT + 4 * i, static_cast<u32>(v[i]));
    }
    wr32(ctx, cdraw + MHXX_CDRAW_DIRTY, rd32(ctx, cdraw + MHXX_CDRAW_DIRTY) | MHXX_CDRAW_VIEWPORT_DIRTY);
}

/// Where the console's 240 x 400 of 2D is drawn in the top screen's picture `v` ({x0, y0, x1, y1}, `rows` wide) to come
/// out at its own shape once the frontend shows the picture at the screen's aspect ratio, as large as fits: its 400
/// rows in the middle while the picture is shown as rendered; narrower than the console's 5:3 the frontend squeezes the
/// picture (4:3: 400 rows shown 320 wide), so the 2D gets fewer columns (192 at 4:3: 0.8 of its size, whole); wider
/// than the picture rendered (past wide_render's widest, or without it) the frontend widens it, so the 2D gets fewer
/// rows (21:9 at 520 rows: 371).
void MhxxGuiPhysical(const s32 (&v)[4], u32 rows, s32 (&out)[4]) {
    const float rendered = static_cast<float>(rows) / LCD_COLUMNS;
    const float shown = options.widescreen > 0.0f ? options.widescreen : rendered;
    const float widened = shown / rendered;                     // (the frontend's)
    const float size = std::min(1.0f, shown / NATIVE_ASPECT);  // (the 2D's on the screen)
    const s32 columns = static_cast<s32>(std::lround(LCD_COLUMNS * size));
    const s32 across = static_cast<s32>(std::lround(TOP_ROWS * size / widened));
    out[0] = v[0] + (static_cast<s32>(LCD_COLUMNS) - columns) / 2;
    out[2] = out[0] + columns;
    out[1] = v[1] + (static_cast<s32>(rows) - across) / 2;
    out[3] = out[1] + across;
}

/// Where a full-screen picture is drawn to cover the top screen's picture `v` (below): its 400 x 240 as large as it
/// takes, at its own shape once the frontend has shown the picture, centred (beyond the picture where it is cut).
void MhxxGuiCovering(const s32 (&v)[4], u32 rows, s32 (&out)[4]) {
    const float rendered = static_cast<float>(rows) / LCD_COLUMNS;
    const float shown = options.widescreen > 0.0f ? options.widescreen : rendered;
    const float widened = shown / rendered;
    const float size = std::max(1.0f, shown / NATIVE_ASPECT);
    const s32 columns = static_cast<s32>(std::lround(LCD_COLUMNS * size));
    const s32 across = static_cast<s32>(std::lround(TOP_ROWS * size / widened));
    out[0] = v[0] + (static_cast<s32>(LCD_COLUMNS) - columns) / 2;
    out[2] = out[0] + columns;
    out[1] = v[1] + (static_cast<s32>(rows) - across) / 2;
    out[3] = out[1] + across;
}

// Full-screen 2D pictures (the save select's background, the loading picture): the console's 400 x 240 of picture,
// with no text near their edges. Centred at their size, as the rest, their sides were black on a wider screen, or showed
// the 3D a loading picture still hides on the console (its last frames), and on a 4:3 screen bars were left above and
// below. Such a unit is drawn to cover the top screen instead, at its own shape: as large as it takes to fill it
// (MhxxGuiCovering), its own edges cut (at 19.5:9 36 of its 240 rows above and below, at 4:3 40 of its 400 at each side).
// (Drawn twice, widened across the whole picture and then at its size over it, the features near its edges showed twice:
// the loading picture's airship; a darker first pass is not to be had, the colour begin writes at [+0x7d8] does not reach
// these pictures.) They are told by the path of the rGUI they draw (uGUI +0xf0: an rGUI, by its vtable; the paths are
// XX's and Generations' own, from their .arc files). Not the title (GUI\03_title\menu: its credit and copyright lines are
// at its edges) nor the warnings on black (title_flow).
constexpr u32 MHXX_GUI_RGUI = 0xf0;
constexpr const char* MHXX_COVERS[] = {
    "GUI\\03_title\\menu_bg",     // (the save select's and the title menu's stone)
    "GUI\\03_title\\loading",     // (the title's loading)
    "GUI\\02_common\\load\\load",  // (the loading picture)
};

/// The rGUI a unit draws, or 0.
u32 MhxxGuiResource(RCtx* ctx, u32 unit) {
    const u32 vt = mhxx_wide ? mhxx_wide->rgui_vtable : 0;
    const u32 p = vt && DataPointer(unit) ? rd32(ctx, unit + MHXX_GUI_RGUI) : 0;
    return DataPointer(p) && rd32(ctx, p) == vt ? p : 0;
}

/// A resource's path (cResource's: the printable run in its first 0x80 bytes), or "".
std::string MhxxResourcePath(RCtx* ctx, u32 resource) {
    std::string best, run;
    for (u32 i = 4; resource && i < 0x80; ++i) {
        const char c = static_cast<char>(rd8(ctx, resource + i));
        if (c >= 0x20 && c < 0x7f) {
            run += c;
        } else {
            if (run.size() > best.size()) best = run;
            run.clear();
        }
    }
    return run.size() > best.size() ? run : best;
}

/// Whether a unit is a full-screen picture, drawn to cover the top screen (above): its path one of those, or one of
/// them after a folder (Generations' have their language's first, "eng\GUI\03_title\menu_bg"). `MHXX_GUI_COVER`
/// (research): more paths, ';' between them.
bool MhxxGuiCover(const std::string& path) {
    static const std::vector<std::string> covers = [] {
        std::vector<std::string> v(std::begin(MHXX_COVERS), std::end(MHXX_COVERS));
        const char* e = std::getenv("MHXX_GUI_COVER");
        const std::string s = e ? e : "";
        for (size_t at = 0; at < s.size();) {
            const size_t end = std::min(s.find(';', at), s.size());
            if (end > at) v.push_back(s.substr(at, end - at));
            at = end + 1;
        }
        return v;
    }();
    for (const std::string& c : covers) {
        if (path.size() >= c.size() && path.compare(path.size() - c.size(), c.size(), c) == 0 &&
            (path.size() == c.size() || path[path.size() - c.size() - 1] == '\\')) {
            return true;
        }
    }
    return false;
}

// (fix1208) The loading picture (GUI\02_common\load\load) on the screen: the game draws the stage's map on its parchment
// then, with the quest HUD's own map unit, and the HUD's placing of the map (mhxx_hud.inc: the edge, the player's offset
// and size) put it where the HUD's map goes, off the parchment (3-4 players' reports). The frame it was last drawn (+1)
u64 mhxx_loading_at = 0;

bool MhxxGuiLoading(const std::string& path) {
    static constexpr std::string_view load = "GUI\\02_common\\load\\load";
    return path.size() >= load.size() && std::string_view(path).substr(path.size() - load.size()) == load;
}

/// (research) MHXX_FIX1208=off: the loading's map and the marks over the world placed as before these changes, to compare
bool MhxxFix1208Off() {
    static const bool off = [] {
        const char* e = std::getenv("MHXX_FIX1208");
        return e != nullptr && std::string_view(e) == "off";
    }();
    return off;
}

/// Whether the loading picture is up: drawn this frame or the one before (whichever of it and the map comes first)
bool MhxxLoadingUp() {
    return !MhxxFix1208Off() && mhxx_loading_at != 0 && frames + 1 - mhxx_loading_at <= 1;
}

// (fix1208) 2D units the game places over the world by the top screen's camera with no camera of their own (+0x160): the
// marks over people's heads (the talk's bubble, a quest's mark), the names over the hunters and the Palicoes. The game
// works their places out from the camera's projection (the wide one; not the port's fov nor its widening past the
// picture rendered, which mhxx_hud.inc's MhxxOverWorldDraw adds) in the pixels of the viewport's region, the wide
// picture's: laid out in the console's 400 and moved into the middle with the rest of the 2D,
// they came out beside the person, by the picture's extra width at each side (a player's 20:9: about 60 pixels right,
// 4-5 players' reports and two threads). Such a unit is drawn in the wide picture, where the game puts it, as the units
// with a camera of their own. Told by their rGUI's path, the same in the three versions (Generations' with its
// language's folder first); `MHXX_GUI_OVER_WORLD` (research): more, ';' between them
constexpr const char* MHXX_OVER_WORLD[] = {
    "GUI\\04_lobby\\common\\pl_name",      // (the hunters' names over their heads in the towns and the Hub)
    "GUI\\04_lobby\\common\\notice_icon",  // (the talk's and the quests' marks over the people in the towns)
    "GUI\\04_lobby\\common\\destination",  // (a way out's name over it)
    "GUI\\01_quest\\hud\\hud15_name",      // (the hunters' and the Palicoes' names over them in a quest)
    // (fix1208, Discord 1580091450060705863: a bowgun's aim, R held: the game puts its crosshair at the middle of the
    // viewport's region, the wide picture's, so in the console's 400 it came out right of the middle by half the extra
    // width, 63 of the console's pixels at 20:9; on the PC, the LBG save at 2000x900: 236 pixels right, in the middle here)
    "GUI\\01_quest\\hud\\hud6_scope",      // (a bowgun's crosshair while it aims; not its scope view, MhxxScopeView)
};

bool MhxxGuiOverWorld(const std::string& path) {
    static const std::vector<std::string> over = [] {
        std::vector<std::string> v(std::begin(MHXX_OVER_WORLD), std::end(MHXX_OVER_WORLD));
        if (MhxxFix1208Off()) v.clear();  // (research: as before, to compare)
        const char* e = std::getenv("MHXX_GUI_OVER_WORLD");
        const std::string s = e ? e : "";
        for (size_t at = 0; at < s.size();) {
            const size_t end = std::min(s.find(';', at), s.size());
            if (end > at) v.push_back(s.substr(at, end - at));
            at = end + 1;
        }
        return v;
    }();
    for (const std::string& c : over) {
        if (path.size() >= c.size() && path.compare(path.size() - c.size(), c.size(), c) == 0 &&
            (path.size() == c.size() || path[path.size() - c.size() - 1] == '\\')) {
            return true;
        }
    }
    return false;
}

void MhxxGuiDraw(RCtx* ctx, RFunc original) {
    MhxxOneGuiDraw(ctx);  // (the single screen notes the touch screen's units: mhxx_single.inc)
    const u32 unit = ctx->r[0];
    const u32 cdraw = ctx->r[1];
    if (cdraw == 0 || mhxx_wide == nullptr) {
        original(ctx);
        return;
    }
    // (widescreen off: the console's 400 x 240, where the HUD's parts are still placed: mhxx_hud.inc)
    const bool wide = options.widescreen > 0.0f;
    const u32 rows = wide && WideRows() ? WideRows() : TOP_ROWS;  // (the top screen's picture)
    const u32 vp = cdraw + MHXX_CDRAW_VIEWPORT;
    s32 v[4];
    for (u32 i = 0; i < 4; ++i) v[i] = static_cast<s32>(rd32(ctx, vp + 4 * i));
    const bool top = v[3] - v[1] == static_cast<s32>(rows) && v[2] - v[0] == static_cast<s32>(LCD_COLUMNS);
    const bool over_world = rd32(ctx, unit + MHXX_GUI_CAMERA) != 0;
    const std::string path = top && !over_world ? MhxxResourcePath(ctx, MhxxGuiResource(ctx, unit)) : "";
    if (!path.empty() && MhxxGuiLoading(path)) mhxx_loading_at = frames + 1;
    if (options.trace_layout && mhxx_gui_traced.size() < 400 &&
        std::find(mhxx_gui_traced.begin(), mhxx_gui_traced.end(), unit) == mhxx_gui_traced.end()) {
        mhxx_gui_traced.push_back(unit);
        LogInfo("picture: GUI unit {:08x} (vtable {:08x}) in the viewport {},{} - {},{}{}{} {}", unit, rd32(ctx, unit),
                v[0], v[1], v[2], v[3], top ? " (the top screen)" : "", over_world ? " (over the world)" : "", path);
    }
    if (!path.empty()) MhxxHudTreeTrace(ctx, unit, path);  // (research: mhxx_hud = tree)
    static const bool keep_wide = std::getenv("MHXX_GUI_WIDE") != nullptr;  // (research: the GUI as the game draws it)
    // (fix1208: the marks and names the game places over the world by the top screen's camera, as the units with a camera;
    // 1.1: not a bowgun's scope view, MhxxScopeView, which is laid out in the console's 400 as the rest of the 2D)
    if (!top || over_world || keep_wide) {
        original(ctx);
        return;
    }
    if (!path.empty() && MhxxGuiOverWorld(path) && !MhxxScopeView(ctx, unit, path)) {
        MhxxOverWorldDraw(ctx, original, unit, v, path);  // (1.1: with the port's widening and fov, mhxx_hud.inc)
        return;
    }
    MhxxGuiPass pass;
    pass.cdraw = cdraw;
    const s32 shift = (static_cast<s32>(rows) - static_cast<s32>(TOP_ROWS)) / 2;
    pass.logical[0] = v[0], pass.logical[1] = v[1] + shift;
    pass.logical[2] = v[2], pass.logical[3] = v[1] + shift + static_cast<s32>(TOP_ROWS);
    if (wide) {
        MhxxGuiPhysical(v, rows, pass.physical);
    } else {
        std::copy(std::begin(v), std::end(v), pass.physical);
    }
    // (the quest HUD's parts: each unit where its part goes, hud0 once per place of its parts, a hidden part not drawn:
    // mhxx_hud.inc)
    s32 places[MHXX_HUD_PASSES_MAX][4];
    u32 hide[MHXX_HUD_PASSES_MAX] = {};
    int draws = 1;
    if (wide && !path.empty() && MhxxGuiCover(path)) {
        MhxxGuiCovering(v, rows, pass.physical);
        std::copy(std::begin(pass.physical), std::end(pass.physical), places[0]);
    } else {
        draws = MhxxHudDraws(ctx, unit, path, v, rows, pass.physical, places, hide);
    }
    if (draws == 0) {
        return;  // (a part of the quest's HUD the player hid: not drawn)
    }
    if (!wide && draws == 1 && hide[0] == 0 && std::equal(std::begin(v), std::end(v), places[0])) {
        original(ctx);  // (the console's picture, the unit where the game puts it)
        return;
    }
    u32 args[4];
    const u32 lr = ctx->r[14];
    std::copy(ctx->r, ctx->r + 4, args);
    const u32 sx = rd32(ctx, unit + MHXX_GUI_SCALE), sy = rd32(ctx, unit + MHXX_GUI_SCALE + 4);
    for (int d = 0; d < draws; ++d) {
        std::copy(std::begin(places[d]), std::end(places[d]), pass.physical);
        if (d > 0) {
            std::copy(args, args + 4, ctx->r);
            ctx->r[14] = lr;
        }
        // its layout in the logical viewport, its draw in the physical one (begin), and uCoord's scale (+0x60: the GUI's
        // x across the screen, the rows; +0x64: its y, the columns), which the instance's draw (uGUI slot 23) multiplies
        // into the GUI's own projection, times the physical one's size over the console's
        const float kx = static_cast<float>(pass.physical[3] - pass.physical[1]) / static_cast<float>(TOP_ROWS);
        const float ky = static_cast<float>(pass.physical[2] - pass.physical[0]) / static_cast<float>(LCD_COLUMNS);
        const bool scaled = kx != 1.0f || ky != 1.0f;
        if (scaled) {
            WriteF32(ctx, unit + MHXX_GUI_SCALE, ReadF32(ctx, unit + MHXX_GUI_SCALE) * kx);
            WriteF32(ctx, unit + MHXX_GUI_SCALE + 4, ReadF32(ctx, unit + MHXX_GUI_SCALE + 4) * ky);
        }
        u32 was[32];
        if (hide[d]) MhxxHudHideGroups(ctx, hide[d], was);
        const MhxxGuiPass outer = mhxx_gui_pass;
        mhxx_gui_pass = pass;
        MhxxSetViewport(ctx, cdraw, pass.logical);
        original(ctx);
        mhxx_gui_pass = outer;
        if (hide[d]) MhxxHudShowGroups(ctx, hide[d], was);
        if (scaled) {
            wr32(ctx, unit + MHXX_GUI_SCALE, sx);
            wr32(ctx, unit + MHXX_GUI_SCALE + 4, sy);
        }
        MhxxSetViewport(ctx, cdraw, v);
    }
}

/// nGUI::Draw's begin(this, cDraw, ...): the 2D pass, from the cDraw's viewport. For a unit placed above, begun in the
/// physical viewport (its layout, in uGUI's draw before it, took the logical one).
std::vector<std::pair<u32, u32>> mhxx_begins_traced;
void MhxxGuiBegin(RCtx* ctx, RFunc original) {
    const u32 cdraw = ctx->r[1];
    const bool placed = cdraw != 0 && cdraw == mhxx_gui_pass.cdraw;
    if (placed) {
        MhxxSetViewport(ctx, cdraw, mhxx_gui_pass.physical);
    }
    const u32 ret = ctx->r[14];
    original(ctx);
    if (options.trace_layout && cdraw) {
        const u32 vp = cdraw + MHXX_CDRAW_VIEWPORT;
        const u32 key = rd32(ctx, vp + 12) - rd32(ctx, vp + 4);
        const std::pair<u32, u32> seen{ret, key + (placed ? 0x10000 : 0)};
        if (mhxx_begins_traced.size() < 64 &&
            std::find(mhxx_begins_traced.begin(), mhxx_begins_traced.end(), seen) == mhxx_begins_traced.end()) {
            mhxx_begins_traced.push_back(seen);
            const u32 projection = rd32(ctx, cdraw + MHXX_CDRAW_GUI_PROJECTION);
            const u32 pass_colour = rd32(ctx, cdraw + MHXX_CDRAW_GUI_COLOUR);
            std::string c;
            for (u32 i = 0; DataPointer(projection) && i < 4; ++i) {
                c += fmt::format(" {:.5f}", ReadF32(ctx, projection + 4 * i));
            }
            c += " / colour";
            for (u32 i = 0; DataPointer(pass_colour) && i < 4; ++i) {
                c += fmt::format(" {:.3f}", ReadF32(ctx, pass_colour + 4 * i));
            }
            LogInfo("picture: 2D begun from {:08x} in the viewport {},{} - {},{}{}; constants{}", ret, rd32(ctx, vp),
                    rd32(ctx, vp + 4), rd32(ctx, vp + 8), rd32(ctx, vp + 12), placed ? " (placed)" : "", c);
        }
    }
}

// The picture's hook points (config/<version>/hooks.txt, by name; XX v1.4's addresses here)
constexpr MhxxHook MHXX_WIDE_HOOKS[] = {
    {0x002d5094, "uFestaCamera::getProjMatrix", MhxxProjMatrix},
    {0x00254bdc, "uFreeCamera::getProjMatrix", MhxxProjMatrix},
    {0x00402470, "uMotionCamera::getProjMatrix", MhxxProjMatrix},
    {0x0087f670, "nDraw::Scene::Scene", MhxxSceneCtor},
    {0x0087a5ac, "nDraw::DisplayBuffer::init", MhxxDisplayBufferInit},
    {0x00984af4, "sCamera::Viewport::updateRegion", MhxxUpdateRegion},
    {0x0084b0c8, "uGUI::draw", MhxxGuiDraw},
    {0x00837838, "nGUI::Draw::begin", MhxxGuiBegin},
};

/// InstallMhxx's part for the picture: this library's version, its hook points, the widescreen's shape and the code's
/// 400s. With no addresses for this version (a library of another one), nothing of it is set.
void MhxxWideInstall(const RCodeInfo& info, std::vector<std::string>& log) {
    mhxx_wide = nullptr;
    for (const MhxxWideVersion& v : MHXX_WIDE_VERSIONS) {
        if (v.title == info.title_id && v.text_size == info.text_size) {
            mhxx_wide = &v;
        }
    }
    mhxx_owner_regions.clear();
    mhxx_render_flags_seen = ~0u;
    mhxx_stereo_cleared = false;
    mhxx_cameras_traced.clear();
    mhxx_gui_traced.clear();
    mhxx_begins_traced.clear();
    mhxx_gui_pass = MhxxGuiPass{};
    mhxx_loading_at = 0;
    if (mhxx_wide == nullptr) {
        log.push_back(fmt::format("picture: no addresses for this version (code size {:08X}): widescreen and the field "
                                  "of view off", info.text_size));
        options.widescreen = 0.0f;
        options.wide_render = false;
        return;
    }
    // (the render settings word, MhxxRenderFlags: as MH4U's log says them)
    if (!options.dither) {
        log.push_back("dithering off");
    }
    if (const char* keep = std::getenv("MH4N_XX_STEREO"); !options.stereo_3d && (keep == nullptr || *keep != '1')) {
        log.push_back("stereoscopic 3D off: the top screen drawn once (from the first town or quest)");
    }
    int set = 0, listed = 0;
    for (const MhxxHook& hook : MHXX_WIDE_HOOKS) {
        u32 addr = 0;
        for (u32 i = 0; info.hook_names && i < info.hook_count; ++i) {
            if (info.hook_names[i] && std::string_view(info.hook_names[i]) == hook.name) {
                addr = info.hook_addrs[i];
            }
        }
        if (addr == 0) {
            continue;  // (a library from before the picture's hook points: nothing to widen with)
        }
        ++listed;
        if (info.set_hook(addr, hook.fn)) {
            ++set;
        } else {
            log.push_back(fmt::format("no hook point for {} at {:08X} (rebuild the code library)", hook.name, addr));
            ++missing_hook_points;
        }
    }
    log.push_back(fmt::format("picture ({}): {} of {} hook points set", mhxx_wide->name, set, std::size(MHXX_WIDE_HOOKS)));
    if (set < static_cast<int>(std::size(MHXX_WIDE_HOOKS))) {
        options.widescreen = 0.0f;  // (all of them or none: a wider picture half made is worse than none)
        options.wide_render = false;
        if (listed) log.push_back("picture: widescreen off (a hook point is missing)");
        return;
    }
    if (options.widescreen > 0) {
        log.push_back(WideRows() ? fmt::format("widescreen: top screen rendered {}x{}", WideRows(), LCD_COLUMNS)
                                 : fmt::format("widescreen: 3D view {} to aspect ratio {:.4f}",
                                               options.widescreen > NATIVE_ASPECT ? "widened" : "narrowed",
                                               options.widescreen));
        SetScreenAspect(options.widescreen, log);
        {
            const u32 rows = WideRows() ? WideRows() : TOP_ROWS;
            const s32 whole[4] = {0, 0, static_cast<s32>(LCD_COLUMNS), static_cast<s32>(rows)};
            s32 place[4];
            MhxxGuiPhysical(whole, rows, place);
            log.push_back(fmt::format("widescreen: the 2D drawn in {}x{} of the {}x{} picture (on the screen at {:.0f}% "
                                      "of its size, its own shape)", place[3] - place[1], place[2] - place[0], rows,
                                      LCD_COLUMNS, 100.0f * (place[2] - place[0]) / LCD_COLUMNS));
        }
        if (WideRows()) {
            const u32 set = SetTunables(info, "top_rows", WideRows());
            log.push_back(fmt::format("widescreen: {} of the code's top-screen sizes set to {}", set, WideRows()));
        }
        relayout_for_overlay = true;  // (as Install: the layout worked out again on the first frame)
        relayout_portrait = P().IsPortrait();
    }
    if (options.fov != 1.0f) {
        log.push_back(fmt::format("field of view x{:.2f}", options.fov));
    }
}
