// libjim64 renderer: runs EWJ3D's own "draw Jim" function (func_80053D0C) into a private display
// list every tick, then interprets that F3DEX display list on the CPU into world-space triangles,
// like libsm64 hands out Mario's geometry. Textures go through an emulated 4 KB TMEM and are
// packed into one RGBA atlas.
#include "jim64_internal.h"
#include "jim64_addrs.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define DL_HEAD 0x80400100u
#define DL_BUF  0x80410000u
#define DL_CAP  0x00010000u

// ---- texture atlas ---------------------------------------------------------------------------------------
typedef struct { uint32_t hash; uint16_t x, y, w, h; uint8_t cms, cmt; } AtlasEntry;
static uint8_t* g_atlas;          // JIM64_TEXTURE_WIDTH * HEIGHT * 4
static uint8_t* g_atlas_out;      // host copy (may be NULL)
static AtlasEntry g_entries[256];
static int g_entry_count;
static int g_shelf_x, g_shelf_y, g_shelf_h;
static int g_atlas_gen;
#define WHITE_X 0
#define WHITE_Y 0

static void atlas_reset(void) {
    memset(g_atlas, 0, JIM64_TEXTURE_WIDTH * JIM64_TEXTURE_HEIGHT * 4);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) memset(g_atlas + (y * JIM64_TEXTURE_WIDTH + x) * 4, 0xFF, 4);
    g_entry_count = 0;
    g_shelf_x = 6; g_shelf_y = 0; g_shelf_h = 4;
}

static const AtlasEntry* atlas_add(uint32_t hash, int w, int h, const uint8_t* rgba) {
    for (int i = 0; i < g_entry_count; i++)
        if (g_entries[i].hash == hash && g_entries[i].w == w && g_entries[i].h == h) return &g_entries[i];
    if (g_entry_count >= 256) return NULL;
    int pw = w + 2, ph = h + 2;  // 1px clamp border
    if (g_shelf_x + pw > JIM64_TEXTURE_WIDTH) { g_shelf_x = 0; g_shelf_y += g_shelf_h; g_shelf_h = 0; }
    if (g_shelf_y + ph > JIM64_TEXTURE_HEIGHT) return NULL;
    AtlasEntry* e = &g_entries[g_entry_count++];
    e->hash = hash; e->w = (uint16_t)w; e->h = (uint16_t)h;
    e->x = (uint16_t)(g_shelf_x + 1); e->y = (uint16_t)(g_shelf_y + 1);
    for (int y = -1; y <= h; y++) for (int x = -1; x <= w; x++) {
        int sx = x < 0 ? 0 : x >= w ? w - 1 : x, sy = y < 0 ? 0 : y >= h ? h - 1 : y;
        memcpy(g_atlas + ((e->y + y) * JIM64_TEXTURE_WIDTH + e->x + x) * 4, rgba + (sy * w + sx) * 4, 4);
    }
    g_shelf_x += pw; if (ph > g_shelf_h) g_shelf_h = ph;
    g_atlas_gen++;
    if (g_atlas_out) memcpy(g_atlas_out, g_atlas, JIM64_TEXTURE_WIDTH * JIM64_TEXTURE_HEIGHT * 4);
    return e;
}

// ---- RDP state ---------------------------------------------------------------------------------------------
typedef struct { uint8_t fmt, siz, pal, cms, cmt, masks, maskt, shifts, shiftt; uint16_t line, tmem, uls, ult, lrs, lrt; } Tile;
static uint8_t g_tmem[4096];
static Tile g_tiles[8];
static uint32_t g_timg_addr; static uint8_t g_timg_siz; static uint16_t g_timg_w;
static uint32_t g_segments[16];

static uint32_t seg_addr(uint32_t a) {
    if (a >= 0x80000000u && a < 0x80800000u) return a;
    uint32_t s = (a >> 24) & 0x0F;
    return 0x80000000u | ((g_segments[s] + (a & 0x00FFFFFF)) & 0x007FFFFF);
}
static uint8_t rb(uint32_t a) { return jim64_r8(a); }

static void load_block(int tile, uint32_t lrs, uint32_t dxt) {
    Tile* t = &g_tiles[tile];
    uint32_t bytes = ((lrs + 1) << g_timg_siz) >> 1;
    if (g_timg_siz == 3) bytes = (lrs + 1) * 4;
    uint32_t dst = t->tmem * 8;
    for (uint32_t i = 0; i < bytes && dst + i < 4096; i++) {
        uint32_t word = i / 8, line = dxt ? (word * dxt) >> 11 : 0;
        uint32_t d = dst + i;
        if (line & 1) d ^= 4;  // odd lines are stored 32-bit swapped
        if (d < 4096) g_tmem[d] = rb(g_timg_addr + i);
    }
}
static void load_tile(int tile, uint32_t uls, uint32_t ult, uint32_t lrs, uint32_t lrt) {
    Tile* t = &g_tiles[tile];
    uint32_t x0 = uls >> 2, y0 = ult >> 2, x1 = lrs >> 2, y1 = lrt >> 2;
    uint32_t src_stride = (g_timg_w << g_timg_siz) >> 1, row_bytes = ((x1 - x0 + 1) << g_timg_siz) >> 1;
    for (uint32_t y = y0; y <= y1; y++)
        for (uint32_t i = 0; i < row_bytes; i++) {
            uint32_t d = t->tmem * 8 + (y - y0) * t->line * 8 + i;
            if ((y - y0) & 1) d ^= 4;
            if (d < 4096) g_tmem[d] = rb(g_timg_addr + y * src_stride + ((x0 << g_timg_siz) >> 1) + i);
        }
}
static void load_tlut(int tile, uint32_t count) {
    Tile* t = &g_tiles[tile];
    for (uint32_t i = 0; i < (count + 1) * 2; i++) {
        uint32_t d = t->tmem * 8 + i;
        if (d < 4096) g_tmem[d] = rb(g_timg_addr + i);
    }
}

static uint32_t c5to8(uint32_t v) { return (v << 3) | (v >> 2); }
static void rgba16(uint16_t c, uint8_t* o) { o[0] = c5to8(c >> 11); o[1] = c5to8((c >> 6) & 31); o[2] = c5to8((c >> 1) & 31); o[3] = (c & 1) ? 255 : 0; }

// Decode the texture a tile describes out of TMEM. Returns hash.
static uint32_t decode_tile(const Tile* t, int w, int h, uint8_t* out) {
    uint32_t hash = 2166136261u;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t rowb = t->tmem * 8 + y * t->line * 8;
        uint8_t* o = out + (y * w + x) * 4;
        uint32_t sw = (y & 1) ? 4 : 0;
        uint8_t px[4] = { 255, 255, 255, 255 };
        switch (t->siz) {
        case 0: { // 4-bit
            uint8_t b = g_tmem[((rowb + x / 2) ^ sw) & 4095];
            uint8_t v = (x & 1) ? (b & 15) : (b >> 4);
            if (t->fmt == 2) { // CI4
                uint32_t p = 0x800 + t->pal * 32 + v * 2;
                rgba16((uint16_t)((g_tmem[p & 4095] << 8) | g_tmem[(p + 1) & 4095]), px);
            } else if (t->fmt == 3) { uint8_t i = (v >> 1) * 255 / 7; px[0] = px[1] = px[2] = i; px[3] = (v & 1) ? 255 : 0; }
            else { uint8_t i = v * 17; px[0] = px[1] = px[2] = px[3] = i; }
            break; }
        case 1: { // 8-bit
            uint8_t v = g_tmem[((rowb + x) ^ sw) & 4095];
            if (t->fmt == 2) {
                uint32_t p = 0x800 + v * 2;
                rgba16((uint16_t)((g_tmem[p & 4095] << 8) | g_tmem[(p + 1) & 4095]), px);
            } else if (t->fmt == 3) { px[0] = px[1] = px[2] = (v >> 4) * 17; px[3] = (v & 15) * 17; }
            else { px[0] = px[1] = px[2] = px[3] = v; }
            break; }
        case 2: { // 16-bit
            uint32_t a = (rowb + x * 2) ^ sw;
            uint16_t v = (uint16_t)((g_tmem[a & 4095] << 8) | g_tmem[(a + 1) & 4095]);
            if (t->fmt == 3) { px[0] = px[1] = px[2] = v >> 8; px[3] = v & 255; }
            else rgba16(v, px);
            break; }
        default: { // 32-bit RGBA: RG in low TMEM half, BA in high half
            uint32_t a = (t->tmem * 8 + y * t->line * 8 / 2 + x * 2) ^ sw;
            px[0] = g_tmem[a & 2047]; px[1] = g_tmem[(a + 1) & 2047];
            px[2] = g_tmem[(a & 2047) + 2048]; px[3] = g_tmem[((a + 1) & 2047) + 2048];
            break; }
        }
        memcpy(o, px, 4);
        for (int k = 0; k < 4; k++) hash = (hash ^ px[k]) * 16777619u;
    }
    return hash;
}

// ---- RSP state ---------------------------------------------------------------------------------------------
typedef struct { float pos[3], nrm[3], col[4], s, t; } Vtx;
static float g_mtx_stack[10][16];
static int g_mtx_sp;
static float g_mv[16];
static Vtx g_vtx[64];
static uint32_t g_geom_mode;
static float g_tex_scale_s, g_tex_scale_t; static int g_tex_tile, g_tex_on;
static float g_prim[4], g_env[4];
static uint32_t g_jim_dl_end;
static int g_comb_prim, g_comb_tex = 1;
static const AtlasEntry* g_cur_tex; static int g_cur_tex_valid;
static int g_cur_w, g_cur_h; static float g_cur_uls, g_cur_ult;

static void mtx_read(uint32_t a, float* m) {
    for (int i = 0; i < 16; i++) {
        int16_t ip = (int16_t)jim64_r16(a + i * 2);
        uint16_t fp = jim64_r16(a + 32 + i * 2);
        m[i] = (float)ip + (float)fp / 65536.0f;
    }
}
static void mtx_mul(const float* a, const float* b, float* o) { // o = a * b (row vectors)
    float r[16];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
        float s = 0; for (int k = 0; k < 4; k++) s += a[i * 4 + k] * b[k * 4 + j];
        r[i * 4 + j] = s;
    }
    memcpy(o, r, sizeof r);
}

static Jim64GeometryBuffers* g_out;

static void update_texture(void) {
    g_cur_tex_valid = 0;
    if (!g_tex_on) return;
    Tile* t = &g_tiles[g_tex_tile];
    int w = ((t->lrs - t->uls) >> 2) + 1, h = ((t->lrt - t->ult) >> 2) + 1;
    if (t->masks && (1 << t->masks) < w) w = 1 << t->masks;
    if (t->maskt && (1 << t->maskt) < h) h = 1 << t->maskt;
    if (w <= 0 || h <= 0 || w > 256 || h > 256) return;
    static uint8_t buf[256 * 256 * 4];
    uint32_t hash = decode_tile(t, w, h, buf);
    hash ^= (uint32_t)(w * 131 + h);
    g_cur_tex = atlas_add(hash, w, h, buf);
    if (!g_cur_tex) return;
    ((AtlasEntry*)g_cur_tex)->cms = t->cms; ((AtlasEntry*)g_cur_tex)->cmt = t->cmt;
    g_cur_w = w; g_cur_h = h;
    g_cur_uls = t->uls / 4.0f; g_cur_ult = t->ult / 4.0f;
    g_cur_tex_valid = 1;
}

static void emit_tri(int a, int b, int c) {
    if (!g_out || g_out->num_triangles >= JIM64_GEO_MAX_TRIANGLES) return;
    const int saved_valid = g_cur_tex_valid;
    if (!g_comb_tex) g_cur_tex_valid = 0;
    int idx[3] = { a, b, c };
    int n = g_out->num_triangles;
    // texture coordinates in texels, then shifted so the triangle sits in the first tile repeat
    float u[3], v[3];
    for (int k = 0; k < 3; k++) {
        const Vtx* p = &g_vtx[idx[k]];
        u[k] = p->s * g_tex_scale_s / 32.0f - g_cur_uls;
        v[k] = p->t * g_tex_scale_t / 32.0f - g_cur_ult;
    }
    if (g_cur_tex_valid) {
        float mu = fminf(u[0], fminf(u[1], u[2])), mv = fminf(v[0], fminf(v[1], v[2]));
        float ou = floorf(mu / g_cur_w) * g_cur_w, ov = floorf(mv / g_cur_h) * g_cur_h;
        for (int k = 0; k < 3; k++) { u[k] -= ou; v[k] -= ov; }
    }
    if (g_out->tex_index) g_out->tex_index[n] = g_cur_tex_valid ? (int16_t)(g_cur_tex - g_entries) : -1;
    for (int k = 0; k < 3; k++) {
        const Vtx* p = &g_vtx[idx[k]];
        int o = (n * 3 + k) * 3;
        if (g_out->tex_st) { g_out->tex_st[(n * 3 + k) * 2] = g_cur_tex_valid ? u[k] : 0; g_out->tex_st[(n * 3 + k) * 2 + 1] = g_cur_tex_valid ? v[k] : 0; }
        memcpy(&g_out->position[o], p->pos, 12);
        memcpy(&g_out->normal[o], p->nrm, 12);
        float col[3];
        for (int i = 0; i < 3; i++) col[i] = p->col[i] * (g_comb_prim ? g_prim[i] : 1.0f);
        memcpy(&g_out->color[o], col, 12);
        int uo = (n * 3 + k) * 2;
        if (g_cur_tex_valid) {
            float uu = fminf(fmaxf(u[k], 0), (float)g_cur_w), vv = fminf(fmaxf(v[k], 0), (float)g_cur_h);
            g_out->uv[uo] = (g_cur_tex->x + uu) / JIM64_TEXTURE_WIDTH;
            g_out->uv[uo + 1] = (g_cur_tex->y + vv) / JIM64_TEXTURE_HEIGHT;
        } else {
            g_out->uv[uo] = (WHITE_X + 2.0f) / JIM64_TEXTURE_WIDTH;
            g_out->uv[uo + 1] = (WHITE_Y + 2.0f) / JIM64_TEXTURE_HEIGHT;
        }
    }
    g_out->num_triangles++;
    g_cur_tex_valid = saved_valid;
}

#define G_LIGHTING 0x00020000u
static int g_tex_dirty;

static void load_vertices(uint32_t addr, int v0, int n) {
    for (int i = 0; i < n && v0 + i < 64; i++) {
        uint32_t a = addr + i * 16;
        float x = (int16_t)jim64_r16(a), y = (int16_t)jim64_r16(a + 2), z = (int16_t)jim64_r16(a + 4);
        Vtx* o = &g_vtx[v0 + i];
        for (int j = 0; j < 3; j++) o->pos[j] = x * g_mv[j] + y * g_mv[4 + j] + z * g_mv[8 + j] + g_mv[12 + j];
        o->s = (int16_t)jim64_r16(a + 8); o->t = (int16_t)jim64_r16(a + 10);
        uint8_t r = rb(a + 12), g = rb(a + 13), b = rb(a + 14), al = rb(a + 15);
        if (g_geom_mode & G_LIGHTING) {
            float nx = (int8_t)r, ny = (int8_t)g, nz = (int8_t)b, w[3];
            for (int j = 0; j < 3; j++) w[j] = nx * g_mv[j] + ny * g_mv[4 + j] + nz * g_mv[8 + j];
            float l = sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]); if (l < 1e-6f) l = 1;
            for (int j = 0; j < 3; j++) o->nrm[j] = w[j] / l;
            for (int j = 0; j < 3; j++) o->col[j] = 1.0f;
        } else {
            o->nrm[0] = 0; o->nrm[1] = 1; o->nrm[2] = 0;
            o->col[0] = r / 255.0f; o->col[1] = g / 255.0f; o->col[2] = b / 255.0f;
        }
        o->col[3] = al / 255.0f;
    }
}

static int g_dl_cmds;
static void run_dl(uint32_t addr, int depth) {
    if (depth > 10) return;
    for (int guard = 0; guard < 20000; guard++, addr += 8) {
        if (++g_dl_cmds > 200000) return;
        uint32_t hi = jim64_r32(addr), lo = jim64_r32(addr + 4);
        uint8_t op = hi >> 24;
        switch (op) {
        case 0x01: { // G_MTX
            uint8_t p = (hi >> 16) & 0xFF;
            if (p & 1) break;  // projection: ignored
            float m[16]; mtx_read(seg_addr(lo), m);
            if ((p & 4) && g_mtx_sp < 9) memcpy(g_mtx_stack[g_mtx_sp++], g_mv, sizeof g_mv);
            if (p & 2) memcpy(g_mv, m, sizeof m); else mtx_mul(m, g_mv, g_mv);
            // The game multiplies the camera into Jim's matrices on the CPU. The first loaded matrix is
            // Jim's model*view; remember it so the camera can be taken back out.
            break; }
        case 0xBD: if (g_mtx_sp > 0) memcpy(g_mv, g_mtx_stack[--g_mtx_sp], sizeof g_mv); break; // G_POPMTX
        case 0x04: { int v0 = ((hi >> 16) & 0xFF) / 2, n = (hi & 0xFFFF) >> 10; load_vertices(seg_addr(lo), v0, n); break; }
        case 0xBF: // G_TRI1
            if (g_tex_dirty) { update_texture(); g_tex_dirty = 0; }
            emit_tri(((lo >> 16) & 0xFF) / 2, ((lo >> 8) & 0xFF) / 2, (lo & 0xFF) / 2); break;
        case 0xB1: // G_TRI2
            if (g_tex_dirty) { update_texture(); g_tex_dirty = 0; }
            emit_tri(((hi >> 16) & 0xFF) / 2, ((hi >> 8) & 0xFF) / 2, (hi & 0xFF) / 2);
            emit_tri(((lo >> 16) & 0xFF) / 2, ((lo >> 8) & 0xFF) / 2, (lo & 0xFF) / 2); break;
        case 0x06: { // G_DL
            run_dl(seg_addr(lo), depth + 1);
            if (((hi >> 16) & 0xFF) == 1) return;
            break; }
        case 0xB8: return; // G_ENDDL
        case 0xBC: if ((hi & 0xFF) == 6) g_segments[((hi >> 8) & 0xFFFF) / 4 & 15] = lo & 0x00FFFFFF; break; // G_MOVEWORD segment
        case 0xBB: // G_TEXTURE
            g_tex_scale_s = (lo >> 16) / 65536.0f; g_tex_scale_t = (lo & 0xFFFF) / 65536.0f;
            g_tex_tile = (hi >> 8) & 7; g_tex_on = hi & 0xFF; g_tex_dirty = 1; break;
        case 0xB7: g_geom_mode |= lo; break;   // G_SETGEOMETRYMODE
        case 0xB6: g_geom_mode &= ~lo; break;  // G_CLEARGEOMETRYMODE
        case 0xFA: for (int i = 0; i < 4; i++) g_prim[i] = ((lo >> (24 - 8 * i)) & 0xFF) / 255.0f; break;
        case 0xFB: for (int i = 0; i < 4; i++) g_env[i] = ((lo >> (24 - 8 * i)) & 0xFF) / 255.0f; break;
        case 0xFC: { // G_SETCOMBINE: does the colour cycle use PRIMITIVE (3) as input a/b/d or c (3)?
            uint32_t a0 = (hi >> 20) & 15, c0 = (hi >> 15) & 31, b0 = (lo >> 28) & 15, d0 = (lo >> 15) & 7;
            g_comb_prim = (a0 == 3 || c0 == 3 || b0 == 3 || d0 == 3);
            // Does the colour cycle sample the texture at all (TEXEL0/TEXEL1 or their alpha)? Jim's suit,
            // collar and gloves are drawn PRIMITIVE*SHADE with texturing still enabled; giving those
            // triangles the last loaded texture tinted the suit with Jim's skin.
            g_comb_tex = (a0 == 1 || a0 == 2 || b0 == 1 || b0 == 2 || c0 == 1 || c0 == 2 || c0 == 8 || c0 == 9 || d0 == 1 || d0 == 2);
            break; }
        case 0xFD: g_timg_addr = seg_addr(lo); g_timg_siz = (hi >> 19) & 3; g_timg_w = (hi & 0xFFF) + 1; break;
        case 0xF5: { Tile* t = &g_tiles[(lo >> 24) & 7];
            t->fmt = (hi >> 21) & 7; t->siz = (hi >> 19) & 3; t->line = (hi >> 9) & 0x1FF; t->tmem = hi & 0x1FF;
            t->pal = (lo >> 20) & 15; t->cmt = (lo >> 18) & 3; t->maskt = (lo >> 14) & 15; t->shiftt = (lo >> 10) & 15;
            t->cms = (lo >> 8) & 3; t->masks = (lo >> 4) & 15; t->shifts = lo & 15; g_tex_dirty = 1; break; }
        case 0xF2: { Tile* t = &g_tiles[(lo >> 24) & 7];
            t->uls = (hi >> 12) & 0xFFF; t->ult = hi & 0xFFF; t->lrs = (lo >> 12) & 0xFFF; t->lrt = lo & 0xFFF; g_tex_dirty = 1; break; }
        case 0xF3: load_block((lo >> 24) & 7, (lo >> 12) & 0xFFF, lo & 0xFFF); g_tex_dirty = 1; break;
        case 0xF4: load_tile((lo >> 24) & 7, (hi >> 12) & 0xFFF, hi & 0xFFF, (lo >> 12) & 0xFFF, lo & 0xFFF); g_tex_dirty = 1; break;
        case 0xF0: load_tlut((lo >> 24) & 7, (lo >> 14) & 0x3FF); g_tex_dirty = 1; break;
        default: break; // syncs, othermode, scissor, fog...: not needed for geometry
        }
    }
}

void jim64_render_init(uint8_t* texture_out) {
    if (!g_atlas) g_atlas = (uint8_t*)malloc(JIM64_TEXTURE_WIDTH * JIM64_TEXTURE_HEIGHT * 4);
    g_atlas_out = texture_out;
    atlas_reset();
    if (g_atlas_out) memcpy(g_atlas_out, g_atlas, JIM64_TEXTURE_WIDTH * JIM64_TEXTURE_HEIGHT * 4);
}

void jim64_render(Jim64GeometryBuffers* out) {
    out->num_triangles = 0;
    uint32_t jim = jim64_jim_ptr();
    if (!jim) return;
    // run the game's draw function for Jim into libjim64's private display list
    for (uint32_t a = DL_BUF; a < DL_BUF + 0x40; a += 4) jim64_w32(a, 0xB8000000u);
    jim64_w32(DL_HEAD, DL_BUF);
    recomp_context* ctx = &g_jim64.ctx;
    // EWJ3D animates Jim by vertex animation: each frame the main loop (func_8003A7F8) DMAs the current
    // animation frame's vertex positions from ROM with func_80012800(anim = Jim+0xC8, frame = Jim+0xCA, 1)
    // before drawing. Without this the mesh stays frozen in whatever pose the state image held.
    // The game shows those frames as-is (20 per second). libjim64 also loads the next frame and blends
    // toward it by the frame timer (Jim+0x2C4 of Jim+0x2CC) so the motion is smooth at the host's rate.
    {
        const uint32_t anim = jim64_r16(jim + 0xC8), frame = jim64_r16(jim + 0xCA);
        const uint32_t length = jim64_r8(0x800BCDF1u + anim * 24);
        const float span = jim64_rf(jim + 0x2CC);
        float t = span > 0 ? jim64_rf(jim + 0x2C4) / span : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        static uint8_t next[3 * 4096];
        uint32_t n = 0;
        if (t > 0.02f && frame + 1 < length) {
            ctx->r4 = (gpr)(int32_t)anim; ctx->r5 = (gpr)(int32_t)(frame + 1); ctx->r6 = 1;
            jim64_call(JIM64_FN_ANIM_LOAD);
            const uint32_t model = jim64_r32(0x800C5B80u), src = jim64_r32(0x800C5B84u);
            n = model ? jim64_r16(model + 0xC) * 3u : 0;
            if (n > sizeof next) n = 0;
            for (uint32_t i = 0; i < n; i++) next[i] = jim64_r8(src + i);
        }
        ctx->r4 = (gpr)(int32_t)anim; ctx->r5 = (gpr)(int32_t)frame; ctx->r6 = 1;
        jim64_call(JIM64_FN_ANIM_LOAD);
        if (n) {
            const uint32_t model = jim64_r32(0x800C5B80u), src = jim64_r32(0x800C5B84u);
            if (model && jim64_r16(model + 0xC) * 3u == n)
                for (uint32_t i = 0; i < n; i++) {
                    const float a = jim64_r8(src + i), b = next[i];
                    jim64_w8(src + i, (uint8_t)(a + (b - a) * t + 0.5f));
                }
        }
    }
    ctx->r4 = (gpr)(int32_t)DL_HEAD; ctx->r5 = (gpr)(int32_t)jim; ctx->r6 = 0;
    jim64_call(JIM64_FN_DRAW);
    g_jim_dl_end = jim64_r32(DL_HEAD);
    // Jim's shots, muzzle flashes and other effects live in the game's particle pool (world+0xC0);
    // the game draws them with func_8007C724(gfx head, world). Append them to the same list.
    if (jim64_r32(jim64_r32(JIM64_ADDR_WORLD_PTR) + 0xC0)) {
        // It frustum-culls each particle against the game camera's view-projection (D_800E9CFC) and
        // latches the result in entry+0x56. libjim64 has no EWJ camera (the host draws the view), so
        // zero that matrix for the call (w = 0 means "on screen") and clear the latches.
        uint32_t pool = jim64_r32(jim64_r32(JIM64_ADDR_WORLD_PTR) + 0xC0);
        uint32_t cnt = jim64_r16(pool + 0xC80);
        for (uint32_t i = 0; i < cnt && i < 50; i++) jim64_w8(pool + 0xC84 + i * 0xA8 + 0x56, 0);
        uint32_t saved[16];
        for (int k = 0; k < 16; k++) { saved[k] = jim64_r32(0x800E9CFCu + 4 * k); jim64_w32(0x800E9CFCu + 4 * k, 0); }
        ctx->r4 = (gpr)(int32_t)DL_HEAD; ctx->r5 = (gpr)(int32_t)jim64_r32(JIM64_ADDR_WORLD_PTR);
        jim64_w16(0x800C51F0u, 0); // deferred (alpha-sorted) draw list: shots/sparks are queued here
        jim64_call(0x8007C724u);
        for (int k = 0; k < 16; k++) jim64_w32(0x800E9CFCu + 4 * k, saved[k]);
        // Flush the deferred list like the main loop does (func_80005A28). It depth-sorts with the
        // camera matrix D_FLT_800E9B50: use identity so every entry is kept.
        if (jim64_r16(0x800C51F0u)) {
            uint32_t cam[16];
            for (int k = 0; k < 16; k++) { cam[k] = jim64_r32(0x800E9B50u + 4 * k); jim64_wf(0x800E9B50u + 4 * k, (k % 5) == 0 ? 1.0f : 0.0f); }
            ctx->r4 = (gpr)(int32_t)DL_HEAD;
            jim64_call(0x80005A28u);
            for (int k = 0; k < 16; k++) jim64_w32(0x800E9B50u + 4 * k, cam[k]);
            jim64_w16(0x800C51F0u, 0);
        }
    }
    uint32_t end = jim64_r32(DL_HEAD);
    if (end < DL_BUF || end > DL_BUF + DL_CAP - 8) return;
    jim64_w32(end, 0xB8000000u); jim64_w32(end + 4, 0);

    g_out = out;
    memset(g_segments, 0, sizeof g_segments);
    memset(g_mv, 0, sizeof g_mv); g_mv[0] = g_mv[5] = g_mv[10] = g_mv[15] = 1;
    g_mtx_sp = 0; g_geom_mode = G_LIGHTING; // the game enables lighting before drawing Jim
    g_tex_on = 0; g_tex_dirty = 1; g_comb_prim = 0; g_comb_tex = 1;
    for (int i = 0; i < 4; i++) g_prim[i] = g_env[i] = 1;
    g_dl_cmds = 0;
    run_dl(DL_BUF, 0);
    g_out = NULL;
    // Jim's matrices are built as (model matrix * 8) + a world-origin shift that the game keeps in
    // three s15.16 globals (func_80053D0C, D_800A6F08/0C/10). Undo both to get world space.
    float off[3];
    for (int k = 0; k < 3; k++) off[k] = (int32_t)jim64_r32(JIM64_ADDR_ORIGIN_SHIFT + 4 * k) / 65536.0f;
    for (int i = 0; i < out->num_triangles * 3; i++) {
        float* p = &out->position[i * 3];
        for (int j = 0; j < 3; j++) p[j] = (p[j] - off[j]) / 8.0f;
    }
}

const uint8_t* jim64_texture_atlas(int* generation) {
    if (generation) *generation = g_atlas_gen;
    return g_atlas;
}

int jim64_texture_count(void) { return g_entry_count; }

int jim64_texture_info(int index, Jim64TextureInfo* info) {
    if (index < 0 || index >= g_entry_count || !info) return 0;
    const AtlasEntry* e = &g_entries[index];
    info->atlas_x = e->x; info->atlas_y = e->y; info->width = e->w; info->height = e->h;
    info->wrap_s = e->cms; info->wrap_t = e->cmt; info->hash = e->hash;
    return 1;
}
