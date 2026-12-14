#include "build_r6e_card.h"
#include "footage_dsp.h"
#include "footage_shape.h"
#include "../knob.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_footage OP1F_NAMED("op1f_card_footage");

enum { ASK = 0, KNOBS = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, Q = 1024, QUIET = 64 };
enum { CELLS = 3, SPECKS = 10, UNHEARD = -1000, TEXT = 48 };

static const char KEY[] = "footage_shift";

static_assert(sizeof(VhState) == 2104, "recipe.json's state_bytes is the state's size");

extern "C" void footage_process(const Op1fEffectBlock* now) OP1F_NAMED("footage_process");
extern "C" void footage_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)VH_FRAMES) return;
    unsigned more_count = 0;
    const int* more = op1f_more_of_effect(now, &more_count);
    if (more && more_count >= (u32)KNOBS && now->place < (u32)OP1F_PLACE_HOSTED)
        for (int k = 0; k < KNOBS; ++k) vh_extra[now->place][k] = more[k] + 1;
    vh_process(now->place, (VhState*)now->state, now->values, now->period, now->playing, now->fresh, now->left, now->right);
}

// How far each mode's delay swings (16ths of a sample) as a fraction's inverse; the rate words' widths and the text's
// space and digit cell (Q10 px); bigfoot's hips and shoulders on the screen at home (Q10).
static const int SWING[VH_MODES] = {2541, 2258, 1306, 1835, 247}, SWING_INVERSE[VH_MODES] = {105642, 118878, 205605, 146287, 1086783};
static const int RATE_W[VH_RATES] = {39813, 39813, 39813, 21135, 21135, 21135};
enum { FREE_W = 51118, SPACE_W = 5652, CELL_W = 8110, GAP_W = 1966, HIP_X = 245760, HIP_Y = 144179, SHOULDER_X = 253624, SHOULDER_Y = 78643 };
// WALK: his step a frame, about 33 s across the screen at 60 frames a second; STRIDES: his steps a crossing at rate 0,
// and rate 100 adds about 24 more. LOOK: the mix from which he looks round.
enum { MOONS = 5, CLOCK = 5, WALK = 2147484, STRIDES = 12, LOOK = 85, AGAIN = 2, RECTS = 64 };
enum { LEG_N, LEG_F, ARM_N, ARM_F, EYES, EYE_SIDE, LIMBS };

static volatile u32 shown_where, shown_how, loaded[3];
static volatile int knob_ticks[KNOBS], shift_ticks[KNOBS];
static u32 turned_ms[KNOBS];
static struct {
    u32 stood, refusal_said, asked, up, whole, tick, walk, stride, band, band_on, heard, read_all, frames;
    int cell[KNOBS], clock[CLOCK];
    void* document;
} page;
static struct Part { void* node; short x0, y0, x1, y1; unsigned char on; int m[6]; } part[FT_PARTS];
static struct Rect { short x0, y0, x1, y1, life; } rects[RECTS];
static u32 rect_count;
// Bigfoot's limbs and eyes sit inside him: a change to one draws his box again.
static struct Limb { void* node; int m[6], on; } limb[LIMBS];
static int idx_moon[MOONS], idx_fig, idx_band, idx_off, idx_dot, idx_rate_hz, idx_speck[SPECKS], idx_name[KNOBS][2];
static int idx_num[KNOBS][CELLS][10], idx_mode[VH_MODES], idx_rate[VH_RATES], idx_tc[CLOCK][10], idx_rnum[3][10];

extern "C" void footage_shown(unsigned where, unsigned how) OP1F_NAMED("footage_shown");
extern "C" void footage_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static int place_of(u32 where, u32 which) {
    if (where == (u32)OP1F_KEEP_SYNTH && which < 8u) return (int)which;
    if (where == (u32)OP1F_KEEP_DRUM && which < 8u) return (int)which + OP1F_PLACE_DRUM;
    if (where == (u32)OP1F_KEEP_MASTER) return OP1F_PLACE_MASTER;
    if (where == (u32)OP1F_KEEP_HOSTED && which < 64u) return (int)which + OP1F_PLACE_HOSTED;
    return -1;
}

static int keep_of(u32 place, u32* which) {
    if (place < 8u) { *which = place; return OP1F_KEEP_SYNTH; }
    if (place < 16u) { *which = place - 8u; return OP1F_KEEP_DRUM; }
    if (place == (u32)OP1F_PLACE_MASTER) { *which = 0; return OP1F_KEEP_MASTER; }
    if (place >= (u32)OP1F_PLACE_HOSTED && place < (u32)VH_PLACES) { *which = place - (u32)OP1F_PLACE_HOSTED; return OP1F_KEEP_HOSTED; }
    return 0;
}

extern "C" void footage_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("footage_changed");
extern "C" void footage_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    int place = place_of(where, which);
    if (place >= 0) loaded[place >> 5] = loaded[place >> 5] | (1u << (place & 31));
}

static void read_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    int got = op1f_value_get(&op1f_card_footage, (u32)where, which, KEY, text, TEXT);
    int found[KNOBS] = {0, 0, 0, 0}, k = 0, n = 0, in = 0, minus = 0;
    for (int i = 0; got > 0 && i < got && k < KNOBS; ++i) {
        char c = text[i];
        if (c >= '0' && c <= '9') { n = n * 10 + (c - '0'); in = 1; }
        else if (c == '-') minus = 1;
        else if (in) { found[k++] = minus ? 0 : n + 1; n = in = minus = 0; }
    }
    for (int j = 0; j < KNOBS; ++j) vh_extra[place][j] = k == KNOBS ? (found[j] > 101 ? 101 : found[j]) : 0;
    if (place >= (u32)OP1F_PLACE_HOSTED) return;
    int moved = k == KNOBS;
    for (int j = 0; j < KNOBS; ++j)
        if (moved && op1f_more_set(&op1f_card_footage, ASK, place, (u32)j, vh_extra_of(place, j)) != 0) moved = 0;
    if (moved) op1f_value_set(&op1f_card_footage, (u32)where, which, KEY, 0);
    for (int j = 0; j < KNOBS; ++j) {
        int v = 0;
        if (op1f_more_get(&op1f_card_footage, ASK, place, (u32)j, &v) == 0) vh_extra[place][j] = v + 1;
    }
}

static void put_number(char* out, int n) {
    u32 at = 0, hundreds = 0, tens = 0, u = (u32)(n < 0 ? 0 : n);
    while (u >= 100u) { u -= 100u; ++hundreds; }
    while (u >= 10u) { u -= 10u; ++tens; }
    if (hundreds) out[at++] = (char)('0' + hundreds);
    if (hundreds || tens) out[at++] = (char)('0' + tens);
    out[at++] = (char)('0' + u);
    out[at] = 0;
}

static void write_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    u32 at = 0;
    text[at++] = '[';
    for (int k = 0; k < KNOBS; ++k) {
        char digits[4];
        put_number(digits, vh_extra_of(place, k));
        for (u32 i = 0; digits[i]; ++i) text[at++] = digits[i];
        text[at++] = k + 1 < KNOBS ? ',' : ']';
    }
    text[at] = 0;
    op1f_value_set(&op1f_card_footage, (u32)where, which, KEY, text);
}

static void dirty(int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 480) x1 = 480;
    if (y1 > 224) y1 = 224;
    if (x1 <= x0 || y1 <= y0) return;
    for (u32 i = 0; i < rect_count; ++i) {
        const Rect& k = rects[i];
        if (k.life == AGAIN && k.x0 <= x0 && k.y0 <= y0 && k.x1 >= x1 && k.y1 >= y1) return;
    }
    Rect* r;
    if (rect_count < (u32)RECTS) r = &rects[rect_count++];
    else {
        r = &rects[RECTS - 1];
        x0 = x0 < r->x0 ? x0 : r->x0; y0 = y0 < r->y0 ? y0 : r->y0; x1 = x1 > r->x1 ? x1 : r->x1; y1 = y1 > r->y1 ? y1 : r->y1;
    }
    r->x0 = (short)x0; r->y0 = (short)y0; r->x1 = (short)x1; r->y1 = (short)y1; r->life = AGAIN;
}

static void dirty_part(int i) { if (i >= 0) dirty(part[i].x0, part[i].y0, part[i].x1, part[i].y1); }

static void show(int i, int on) {
    if (i < 0 || !part[i].node || part[i].on == (on != 0)) return;
    part[i].on = on != 0;
    op1f_show(part[i].node, on);
    dirty_part(i);
}

// Moves part i by a Q10 matrix (x' = (a x + c y + e) / 1024, y' = (b x + d y + f) / 1024, x and y in px).
static void move(int i, int a, int b, int c, int d, int e, int f) {
    if (i < 0 || !part[i].node) return;
    Part* p = &part[i];
    if (p->m[0] == a && p->m[1] == b && p->m[2] == c && p->m[3] == d && p->m[4] == e && p->m[5] == f) return;
    if (p->on) dirty_part(i);
    p->m[0] = a; p->m[1] = b; p->m[2] = c; p->m[3] = d; p->m[4] = e; p->m[5] = f;
    int m[9] = {a, b, 0, c, d, 0, e, f, 1024};
    op1f_move(p->node, m);
    const FtPart& r = FT_PART[i];
    int xs[4] = {r.x0, r.x1, r.x0, r.x1}, ys[4] = {r.y0, r.y0, r.y1, r.y1}, lx = 0x7fffffff, ly = 0x7fffffff, hx = -0x7fffffff, hy = -0x7fffffff;
    for (int k = 0; k < 4; ++k) {
        int x = (a * xs[k] + c * ys[k] + e) >> 10, y = (b * xs[k] + d * ys[k] + f) >> 10;
        lx = x < lx ? x : lx; hx = x > hx ? x : hx; ly = y < ly ? y : ly; hy = y > hy ? y : hy;
    }
    p->x0 = (short)(lx - 1); p->y0 = (short)(ly - 1); p->x1 = (short)(hx + 2); p->y1 = (short)(hy + 2);
    if (p->on) dirty_part(i);
}

static void moved(int i, int dx, int dy) { move(i, Q, 0, 0, Q, dx, dy); }

static void limb_move(int k, int a, int b, int c, int d, int e, int f) {
    Limb* l = &limb[k];
    if (!l->node || (l->m[0] == a && l->m[1] == b && l->m[2] == c && l->m[3] == d && l->m[4] == e && l->m[5] == f)) return;
    l->m[0] = a; l->m[1] = b; l->m[2] = c; l->m[3] = d; l->m[4] = e; l->m[5] = f;
    int m[9] = {a, b, 0, c, d, 0, e, f, 1024};
    op1f_move(l->node, m);
    dirty_part(idx_fig);
}

static void limb_show(int k, int on) {
    Limb* l = &limb[k];
    if (!l->node || l->on == (on != 0)) return;
    l->on = on != 0;
    op1f_show(l->node, on);
    dirty_part(idx_fig);
}

// sin of a phase (a whole turn is 2^32) in 1024ths
static int sine1024(u32 phase) { return vh_sin(phase) >> 5; }

static u32 hash12(u32 k, u32 c) { return ((k + 1u) * 2654435761u ^ (c + 7u) * 40503u) >> 20; }

static int find(const char* name) {
    for (int i = 0; i < FT_PARTS; ++i) {
        const char *a = FT_PART[i].name, *b = name;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == *b) return i;
    }
    return -1;
}

static int find_of(const char* stem, int a, int b) {
    char s[16];
    u32 at = 0;
    while (stem[at] && at < 10u) { s[at] = stem[at]; ++at; }
    if (a >= 0) s[at++] = (char)('0' + a);
    if (b >= 0) { s[at++] = '_'; s[at++] = (char)('0' + b); }
    s[at] = 0;
    return find(s);
}

static void find_parts() {
    for (int i = 0; i < FT_PARTS; ++i) {
        part[i].node = op1f_node(page.document, FT_PART[i].name);
        part[i].x0 = FT_PART[i].x0; part[i].y0 = FT_PART[i].y0; part[i].x1 = FT_PART[i].x1; part[i].y1 = FT_PART[i].y1;
        part[i].m[0] = Q; part[i].m[3] = Q;
    }
    static const char* LIMB_NAMES[LIMBS] = {"leg_n_w", "leg_f_w", "arm_n_w", "arm_f_w", "eyes", "eye_side"};
    for (int k = 0; k < LIMBS; ++k) {
        limb[k].node = op1f_node(page.document, LIMB_NAMES[k]);
        limb[k].m[0] = limb[k].m[3] = Q;
    }
    idx_fig = find("fig_w");
    idx_band = find("band");
    idx_off = find("status_off");
    idx_dot = find("dot");
    idx_rate_hz = find("rate_hz");
    for (int k = 0; k < SPECKS; ++k) idx_speck[k] = find_of("speck_", k, -1);
    for (int k = 0; k < MOONS; ++k) idx_moon[k] = find_of("moon_", k, -1);
    for (int i = 0; i < KNOBS; ++i) {
        for (int layer = 0; layer < 2; ++layer) idx_name[i][layer] = find_of("name_", i, layer);
        for (int c = 0; c < CELLS; ++c)
            for (int d = 0; d < 10; ++d) {
                char s[10] = {'n', 'u', 'm', '_', (char)('0' + i), '_', (char)('0' + c), '_', (char)('0' + d), 0};
                idx_num[i][c][d] = find(s);
            }
    }
    for (int c = 0; c < CLOCK; ++c)
        for (int d = 0; d < 10; ++d) idx_tc[c][d] = find_of("tc_", c, d);
    for (int k = 0; k < VH_MODES; ++k) idx_mode[k] = find_of("mode_", k, -1);
    for (int k = 0; k < VH_RATES; ++k) idx_rate[k] = find_of("rate_", k, -1);
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d) idx_rnum[c][d] = find_of("rnum_", c, d);
    static const int START[CLOCK] = {3, 0, 4, 0, 0};
    for (int c = 0; c < CLOCK; ++c) page.clock[c] = START[c];
    if (!op1f_parts_1) op1f_log(2, "../src/main/footage.cpp", 1, "footage: the base cannot redraw parts of a page");
}

// Each time the page comes up every part is told again whether it shows, and the page is drawn whole.
static void fresh_page() {
    for (int i = 0; i < FT_PARTS; ++i) {
        part[i].on = !FT_PART[i].hidden;
        if (part[i].node) op1f_show(part[i].node, part[i].on);
    }
    for (int k = 0; k < LIMBS; ++k) {
        limb[k].on = k != EYES;
        if (limb[k].node) op1f_show(limb[k].node, limb[k].on);
    }
    for (int i = 0; i < KNOBS; ++i) page.cell[i] = 0x7fffffff;
    page.whole = AGAIN;
    rect_count = 0;
}

// One knob's text: its name for the layer, and the value as digits or as the mode's or the rate's word. The right-hand
// values end at the screen's edge, so their names move left by the value's width.
static void put_cell(int i, int layer, int got) {
    int key = (layer << 12) | (got & 0xfff);
    if (page.cell[i] == key) return;
    page.cell[i] = key;
    int which = i + layer * KNOBS, heard = got != UNHEARD, right = i & 1, wide = 0;
    int sync = which == 1 && heard ? vh_synced(vh_pick(got, 0, 100)) : -1, free = which == 1 && heard && sync < 0;
    int word = heard && (which == 0 || (which == 1 && sync >= 0));
    if (i == 0)
        for (int k = 0; k < VH_MODES; ++k) show(idx_mode[k], word && which == 0 && k == vh_pick(got, 0, VH_MODES - 1));
    if (i == 1)
        for (int k = 0; k < VH_RATES; ++k) show(idx_rate[k], word && which == 1 && k == sync);
    if (word && which == 1) wide = RATE_W[sync];
    if (i == 1) {
        int centi = free ? VH_FREE_CENTI[vh_pick(got, 0, VH_FREE - 1)] : -1, want[3] = {-1, -1, -1};
        if (free) {
            want[0] = want[1] = want[2] = 0;
            while (centi >= 100) { centi -= 100; ++want[0]; }
            while (centi >= 10) { centi -= 10; ++want[1]; }
            want[2] = centi;
            wide = FREE_W;
        }
        show(idx_rate_hz, free);
        for (int c = 0; c < 3; ++c)
            for (int d = 0; d < 10; ++d) show(idx_rnum[c][d], d == want[c]);
    }
    char digits[4] = {0};
    u32 n = 0;
    if (!word && !free && heard) {
        put_number(digits, vh_pick(got, 0, 100));
        while (digits[n]) ++n;
        wide = (int)n * CELL_W - GAP_W;
    }
    for (u32 c = 0; c < (u32)CELLS; ++c) {
        int want = c >= n ? -1 : right ? digits[n - 1 - c] - '0' : digits[c] - '0';
        for (int d = 0; d < 10; ++d) show(idx_num[i][c][d], d == want);
    }
    for (int l = 0; l < 2; ++l) {
        if (right) moved(idx_name[i][l], wide ? -(wide + SPACE_W) : 0, 0);
        show(idx_name[i][l], l == layer);
    }
}

// A turn of `turn` (a whole turn is 2^32) about (px, py), for a part drawn 0.8 as wide as it is tall: S R S^-1.
static void turn_about(int k, u32 turn, int px, int py) {
    int c = sine1024(turn + 0x40000000u), s = sine1024(turn);
    int b = (s * 1280) >> 10, cc = -((s * 819) >> 10);
    limb_move(k, c, b, cc, c, px - ((c * (px >> 10)) + cc * (py >> 10)), py - ((b * (px >> 10)) + c * (py >> 10)));
}

static void tick_clock() {
    static const int TOP[CLOCK] = {9, 5, 9, 5, 9};
    for (int c = CLOCK - 1; c >= 0; --c) {
        if (page.clock[c] < TOP[c]) { ++page.clock[c]; return; }
        page.clock[c] = c ? 0 : 1;
    }
}

static void paint(u32 where, u32 how, u32 layer) {
    int v[VH_VALUES];
    for (int i = 0; i < KNOBS; ++i) {
        int got = 0;
        if (op1f_param_heard(&op1f_card_footage, ASK, where, (u32)i, &got) != 0) got = UNHEARD;
        v[i] = got;
        v[i + KNOBS] = vh_extra_of(where, i);
    }
    for (int i = 0; i < KNOBS; ++i) put_cell(i, (int)layer, v[i + (int)layer * KNOBS]);
    ++page.tick;

    int mode = v[VH_MODE] == UNHEARD ? VH_VHS : vh_pick(v[VH_MODE], 0, VH_MODES - 1);
    int depth = v[VH_DEPTH] == UNHEARD ? 0 : vh_pick(v[VH_DEPTH], 0, 100), mix = v[VH_MIX] == UNHEARD ? 0 : vh_pick(v[VH_MIX], 0, 100);
    int rate = v[VH_RATE] == UNHEARD ? 20 : vh_pick(v[VH_RATE], 0, 100), hiss = v[VH_HISS], track = v[VH_TRACK];
    int width = v[VH_WIDTH] == UNHEARD ? 100 : vh_pick(v[VH_WIDTH], 0, 100), tone = vh_pick(v[VH_TONE], 0, 100);
    int loud = where < (u32)VH_PLACES && vh_loud[where] > (u32)QUIET;
    u32 seen = where < (u32)VH_PLACES ? vh_seen[where] : 0;
    int ol = loud ? (short)(seen >> 16) : 0;
    ol = (vh_pick(ol, -2 * SWING[mode], 2 * SWING[mode]) * SWING_INVERSE[mode]) >> 16;

    show(idx_off, (how & (u32)OP1F_SHOWN_OFF) != 0);
    // tone: the moon from new (dark) to full (bright), half at 50
    for (int k = 0; k < MOONS; ++k) show(idx_moon[k], k == (tone * 41) >> 10);
    if (++page.frames >= 60u) { page.frames = 0; tick_clock(); }

    // depth: his pace wavers with the wobble (ol grows with depth); rate: how quick his steps are
    u32 step = (u32)(WALK + ((ol * (WALK >> 12)) >> 1));
    page.walk += step;
    page.stride += step * (u32)(STRIDES + ((rate * 245) >> 10));
    u32 off_middle = page.walk >= 0x80000000u ? page.walk - 0x80000000u : 0x80000000u - page.walk;
    // from LOOK he looks round as he passes the middle, and at 100 the whole way across
    int look = mix >= LOOK && off_middle < (u32)(mix - LOOK + 1) * (0x80000000u / (u32)(101 - LOOK));
    int stride = sine1024(page.stride), half = look ? 1 : 0;
    int bob = ((stride < 0 ? -stride : stride) * 2621) >> 10;
    int x = (int)(((page.walk >> 12) * 592u) >> 10) - 304 * Q, y = -bob;
    // width: his arms swing from close in (30%) at 0 to their widest at 100
    u32 leg = (u32)((stride * 186413) >> half), arm = (u32)((stride * (62915 + width * 1468)) >> half);
    moved(idx_fig, x, y);
    turn_about(LEG_N, leg, HIP_X, HIP_Y);
    turn_about(LEG_F, 0u - leg, HIP_X, HIP_Y);
    turn_about(ARM_N, 0u - arm, SHOULDER_X, SHOULDER_Y);
    turn_about(ARM_F, arm, SHOULDER_X, SHOULDER_Y);
    limb_show(EYES, look);
    limb_show(EYE_SIDE, !look);
    show(idx_dot, !((page.tick >> 7) & 1u));
    for (int c = 0; c < CLOCK; ++c)
        for (int d = 0; d < 10; ++d) show(idx_tc[c][d], d == page.clock[c]);

    int lit = loud ? (hiss * SPECKS * 655) >> 16 : 0;
    for (int k = 0; k < SPECKS; ++k) {
        if (k < lit)
            moved(idx_speck[k], (int)((hash12((u32)k, page.tick >> 2) * 480u) >> 12) * Q, (int)((hash12((u32)k + 99u, page.tick >> 2) * 224u) >> 12) * Q);
        show(idx_speck[k], k < lit);
    }

    // Tracking glitches: the band sits still at a random height for a moment, then waits: about 7 s at low track, about
    // 1 s at 100. Still, it costs a redraw only as it comes and goes. It holds through half a second of quiet so gaps
    // between notes don't blink it.
    page.heard = loud ? 30u : page.heard ? page.heard - 1u : 0u;
    int glitching = page.heard && track > 5;
    if (glitching) {
        if (page.band) --page.band;
        else if (page.band_on) {
            page.band_on = 0;
            page.band = 30u + ((hash12(page.tick, 3u) * (u32)(60 + (100 - track) * 8)) >> 12);
        } else {
            page.band_on = 1;
            page.band = 6u + ((hash12(page.tick, 5u) * 16u) >> 12);
            moved(idx_band, 0, (int)(8u + ((hash12(page.tick, 9u) * 208u) >> 12)) * Q);
        }
    }
    show(idx_band, glitching && page.band_on);
}

// Every knob moves by its speed (../knob.h) but mode, one a detent: mode, rate, depth and mix, and with shift tone, hiss, track and width, which the pack keeps.
extern "C" int footage_input(const Op1fInput* e) OP1F_NAMED("footage_input");
extern "C" int footage_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= (u32)KNOBS) return 0;
    int steps = e->shift || e->key != 0u ? knob_steps(e->turn, &turned_ms[e->key]) : e->turn >> 10;
    volatile int* ticks = e->shift ? shift_ticks : knob_ticks;
    ticks[e->key] = ticks[e->key] + steps;
    return 1;
}

static void step_knobs(u32 where) {
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = knob_ticks[k], now = 0;
        if (!ticks) continue;
        knob_ticks[k] = knob_ticks[k] - ticks;
        if (op1f_param_get(&op1f_card_footage, ASK, where, (u32)k, &now) == 0)
            op1f_param_set(&op1f_card_footage, ASK, where, (u32)k, vh_pick(now + ticks, 0, k == 0 ? VH_MODES - 1 : 100));
    }
    int changed = 0;
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = shift_ticks[k];
        if (!ticks || where >= (u32)VH_PLACES) continue;
        shift_ticks[k] = shift_ticks[k] - ticks;
        int was = vh_extra_of(where, k);
        if (where < (u32)OP1F_PLACE_HOSTED) op1f_more_get(&op1f_card_footage, ASK, where, (u32)k, &was);
        vh_extra[where][k] = vh_pick(was + ticks, 0, 100) + 1;
        if (where < (u32)OP1F_PLACE_HOSTED) op1f_more_set(&op1f_card_footage, ASK, where, (u32)k, vh_extra[where][k] - 1);
        else changed = 1;
    }
    if (changed) write_kept(where);
}

static void read_dirty() {
    if (!page.read_all) {
        page.read_all = 1;
        loaded[0] = loaded[0] | 0x1ffffu;
    }
    for (u32 w = 0; w < 3u; ++w) {
        u32 bits = loaded[w];
        if (!bits) continue;
        loaded[w] = loaded[w] & ~bits;
        for (u32 b = 0; b < 32u; ++b)
            if (bits & (1u << b)) read_kept(w * 32u + b);
    }
}

// The area of a and b joined.
static int area_of(const Rect& a, const Rect& b) {
    return ((a.x1 > b.x1 ? a.x1 : b.x1) - (a.x0 < b.x0 ? a.x0 : b.x0)) * ((a.y1 > b.y1 ? a.y1 : b.y1) - (a.y0 < b.y0 ? a.y0 : b.y0));
}

// Joins overlapping rectangles whose union is no bigger than the two apart (so the thin tracking band never swallows
// bigfoot's box and the scene behind him), then the closest pairs until they fit the base's limit.
static int gather(Rect* out, int most) {
    int n = 0;
    for (u32 i = 0; i < rect_count; ++i) out[n++] = rects[i];
    for (int changed = 1; changed;) {
        changed = 0;
        for (int i = 0; i < n && !changed; ++i)
            for (int j = i + 1; j < n; ++j)
                if (out[i].x0 <= out[j].x1 && out[j].x0 <= out[i].x1 && out[i].y0 <= out[j].y1 && out[j].y0 <= out[i].y1 &&
                    area_of(out[i], out[j]) <= area_of(out[i], out[i]) + area_of(out[j], out[j])) {
                    out[i].x0 = out[i].x0 < out[j].x0 ? out[i].x0 : out[j].x0; out[i].y0 = out[i].y0 < out[j].y0 ? out[i].y0 : out[j].y0;
                    out[i].x1 = out[i].x1 > out[j].x1 ? out[i].x1 : out[j].x1; out[i].y1 = out[i].y1 > out[j].y1 ? out[i].y1 : out[j].y1;
                    out[j] = out[--n];
                    changed = 1;
                    break;
                }
    }
    while (n > most) {
        int bi = 0, bj = 1, best = 0x7fffffff;
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j) {
                int area = area_of(out[i], out[j]);
                if (area < best) { best = area; bi = i; bj = j; }
            }
        Rect& a = out[bi];
        const Rect& b = out[bj];
        a.x0 = a.x0 < b.x0 ? a.x0 : b.x0; a.y0 = a.y0 < b.y0 ? a.y0 : b.y0; a.x1 = a.x1 > b.x1 ? a.x1 : b.x1; a.y1 = a.y1 > b.y1 ? a.y1 : b.y1;
        out[bj] = out[--n];
    }
    return n;
}

// Names each rectangle with every shown part that reaches into it, in the document's order, from the black ground.
// When they name more parts than the base takes, the rectangles are joined into fewer until they fit. 0 when the base
// refuses one.
static Rect out[RECTS];
static int redraw() {
    void* names[FT_PARTS];
    int n = 0;
    for (int most = OP1F_REDRAWS_MOST; most >= 1; --most) {
        n = gather(out, most);
        int total = 0;
        for (int r = 0; r < n; ++r)
            for (int i = 0; i < FT_PARTS; ++i) {
                const Part& p = part[i];
                total += p.on && p.node && p.x1 > out[r].x0 && p.x0 < out[r].x1 && p.y1 > out[r].y0 && p.y0 < out[r].y1;
            }
        if (total <= OP1F_REDRAW_PARTS_MOST) break;
    }
    for (int r = 0; r < n; ++r) {
        u32 count = 0;
        for (int i = 0; i < FT_PARTS; ++i) {
            const Part& p = part[i];
            if (!p.on || !p.node || p.x1 <= out[r].x0 || p.x0 >= out[r].x1 || p.y1 <= out[r].y0 || p.y0 >= out[r].y1) continue;
            names[count++] = p.node;
        }
        if (!op1f_page_redraw(&op1f_card_footage, out[r].x0, out[r].y0, out[r].x1 - out[r].x0, out[r].y1 - out[r].y0, names, count)) return 0;
    }
    return 1;
}

static void age_rects() {
    u32 kept = 0;
    for (u32 i = 0; i < rect_count; ++i)
        if (--rects[i].life > 0) rects[kept++] = rects[i];
    rect_count = kept;
}

extern "C" void footage_frame(const Op1fFrame* now) OP1F_NAMED("footage_frame");
extern "C" void footage_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    read_dirty();
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_footage, "footage.svg");
        if (page.document) find_parts();
        else op1f_log(2, "../src/main/footage.cpp", 1, "footage: its picture was not made; T3 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_footage, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/footage.cpp", 1, "footage: the base did not take its page; T3 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_footage || !(how & (u32)OP1F_SHOWN_UP)) {
        for (int k = 0; k < KNOBS; ++k) knob_ticks[k] = shift_ticks[k] = 0;
        page.up = 0;
        rect_count = 0;
        return;
    }
    if (!page.up) fresh_page();
    page.up = 1;
    step_knobs(where);
    paint(where, how, now->shift ? 1u : 0u);
    // A whole frame draws only one of the two pictures the screen swaps between, so its changes are kept for the next.
    if (page.whole) {
        --page.whole;
        age_rects();
        return;
    }
    if (!op1f_page_parts(&op1f_card_footage)) { page.whole = AGAIN; age_rects(); return; }
    if (rect_count && !redraw()) page.whole = AGAIN;
    age_rects();
}
