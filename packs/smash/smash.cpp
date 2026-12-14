#include "build_r6e_card.h"
#include "smash_dsp.h"
#include "smash_shape.h"
#include "../knob.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_smash OP1F_NAMED("op1f_card_smash");

enum { ASK = 0, KNOBS = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, Q = 1024 };
enum { TEXT = 48, CELLS = 3, QUIET_FRAMES = 6, WISPS = 3 };
// A band's gain to its pose: 9 poses for -9 dB to +9 dB (4 poses a 383, which is 9 dB in 256ths of a doubling, in Q18).
enum { POSE_MID = SM_POSES / 2, POSE_PER_GAIN = 2737 };

static_assert(sizeof(SmState) == 72, "the recipe's state_bytes");

static const char KEY[] = "smash_shift";

static volatile u32 blocks;

extern "C" void smash_process(const Op1fEffectBlock* now) OP1F_NAMED("smash_process");
extern "C" void smash_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)SM_FRAMES) return;
    unsigned more_count = 0;
    const int* more = op1f_more_of_effect(now, &more_count);
    if (more && more_count >= (u32)KNOBS && now->place < (u32)OP1F_PLACE_HOSTED)
        for (int k = 0; k < KNOBS; ++k) sm_extra[now->place][k] = more[k] + 1;
    u32 at = blocks + 1;
    blocks = at;
    sm_process(now->place, (SmState*)now->state, now->values, now->fresh, at, now->left, now->right);
}


enum { AGAIN = 2, RECTS = 64, SWAY_REST = 27, SWAY_PRESS = 80 };

static volatile u32 shown_where, shown_how, dirty_places[3];
static volatile int knob_ticks[KNOBS], shift_ticks[KNOBS];
static u32 turned_ms[KNOBS];

// Every top-level part of the page: where it is now (whole px), whether it shows, and the matrix it was last given.
static struct Part { void* node; short x0, y0, x1, y1; unsigned char on; int m[6]; } part[SM_PARTS];

// A rectangle to draw again and for how many more frames: the picture is held in two, so a change is drawn in both.
static struct Rect { short x0, y0, x1, y1, life; } rects[RECTS];
static u32 rect_count;

static struct {
    u32 stood, refusal_said, asked, off, up, read_all, heard, quiet, whole, tick;
    void* document;
    int pose[4], shown_q8[KNOBS], layer, drum[KNOBS][CELLS][2], rise[WISPS], wisp_on[WISPS], sway[SM_TICKETS], swing, press;
} page;
static void *pose_node[4][SM_POSES], *digit_node[KNOBS][CELLS][10];
static int idx_layer[4], idx_lettuce, idx_cook, idx_off, idx_steam[WISPS], idx_ticket[SM_TICKETS];
static int idx_ptr[KNOBS], idx_drum[KNOBS], idx_name[KNOBS][2];

extern "C" void smash_shown(unsigned where, unsigned how) OP1F_NAMED("smash_shown");
extern "C" void smash_shown(unsigned where, unsigned how) {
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
    if (place >= (u32)OP1F_PLACE_HOSTED && place < (u32)SM_PLACES) { *which = place - (u32)OP1F_PLACE_HOSTED; return OP1F_KEEP_HOSTED; }
    return 0;
}

extern "C" void smash_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("smash_changed");
extern "C" void smash_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    int place = place_of(where, which);
    if (place >= 0) dirty_places[place >> 5] = dirty_places[place >> 5] | (1u << (place & 31));
}

static void read_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    int got = op1f_value_get(&op1f_card_smash, (u32)where, which, KEY, text, TEXT);
    int found[KNOBS] = {0, 0, 0, 0}, k = 0, n = 0, in = 0, minus = 0;
    for (int i = 0; got > 0 && i < got && k < KNOBS; ++i) {
        char c = text[i];
        if (c >= '0' && c <= '9') { n = n * 10 + (c - '0'); in = 1; }
        else if (c == '-') minus = 1;
        else if (in) { found[k++] = minus ? 0 : n + 1; n = in = minus = 0; }
    }
    for (int j = 0; j < KNOBS; ++j) sm_extra[place][j] = k == KNOBS ? (found[j] > 101 ? 101 : found[j]) : 0;
    if (place >= (u32)OP1F_PLACE_HOSTED) return;
    int moved = k == KNOBS;
    for (int j = 0; j < KNOBS; ++j)
        if (moved && op1f_more_set(&op1f_card_smash, ASK, place, (u32)j, sm_extra_of(place, j)) != 0) moved = 0;
    if (moved) op1f_value_set(&op1f_card_smash, (u32)where, which, KEY, 0);
    for (int j = 0; j < KNOBS; ++j) {
        int v = 0;
        if (op1f_more_get(&op1f_card_smash, ASK, place, (u32)j, &v) == 0) sm_extra[place][j] = v + 1;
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
        put_number(digits, sm_extra_of(place, k));
        for (u32 i = 0; digits[i]; ++i) text[at++] = digits[i];
        text[at++] = k + 1 < KNOBS ? ',' : ']';
    }
    text[at] = 0;
    op1f_value_set(&op1f_card_smash, (u32)where, which, KEY, text);
}

static int same(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

static int find(const char* name) {
    for (int i = 0; i < SM_PARTS; ++i)
        if (same(SM_PART[i].name, name)) return i;
    return -1;
}

// A part's name: the stem, then up to three numbers joined by '_' (each below 20).
static void name_of(char* s, const char* stem, int a, int b, int c) {
    u32 at = 0;
    while (stem[at] && at < 12u) { s[at] = stem[at]; ++at; }
    const int nums[3] = {a, b, c};
    for (int i = 0; i < 3 && nums[i] >= 0; ++i) {
        int v = nums[i];
        if (i) s[at++] = '_';
        if (v >= 10) { s[at++] = '1'; v -= 10; }
        s[at++] = (char)('0' + v);
    }
    s[at] = 0;
}

static int find_of(const char* stem, int a, int b, int c) {
    char s[24];
    name_of(s, stem, a, b, c);
    return find(s);
}

static void* node_of(const char* stem, int a, int b, int c) {
    char s[24];
    name_of(s, stem, a, b, c);
    return op1f_node(page.document, s);
}

static void dirty(int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 480) x1 = 480;
    if (y1 > 224) y1 = 224;
    if (x1 <= x0 || y1 <= y0) return;
    if (rect_count >= (u32)RECTS) { page.whole = AGAIN; return; }
    Rect* r = &rects[rect_count++];
    r->x0 = (short)x0; r->y0 = (short)y0; r->x1 = (short)x1; r->y1 = (short)y1; r->life = AGAIN;
}

static void dirty_part(int i) { if (i >= 0) dirty(part[i].x0, part[i].y0, part[i].x1, part[i].y1); }

static void show(int i, int on) {
    if (i < 0 || !part[i].node || part[i].on == (on != 0)) return;
    part[i].on = on != 0;
    op1f_show(part[i].node, on);
    dirty_part(i);
}

// A part inside a top-level one (a pose, a digit): its parent's box is drawn again.
static void show_in(void* p, int on, int parent) {
    if (!p) return;
    op1f_show(p, on);
    dirty_part(parent);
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
    const SmPart& r = SM_PART[i];
    int xs[4] = {r.x0, r.x1, r.x0, r.x1}, ys[4] = {r.y0, r.y0, r.y1, r.y1}, lx = 0x7fffffff, ly = 0x7fffffff, hx = -0x7fffffff, hy = -0x7fffffff;
    for (int k = 0; k < 4; ++k) {
        int x = (a * xs[k] + c * ys[k] + e) >> 10, y = (b * xs[k] + d * ys[k] + f) >> 10;
        lx = x < lx ? x : lx; hx = x > hx ? x : hx; ly = y < ly ? y : ly; hy = y > hy ? y : hy;
    }
    p->x0 = (short)(lx - 1); p->y0 = (short)(ly - 1); p->x1 = (short)(hx + 2); p->y1 = (short)(hy + 2);
    if (p->on) dirty_part(i);
}

static void moved(int i, int dy) { move(i, Q, 0, 0, Q, 0, dy); }

static const char* const LAYERS[4] = {"patty", "cheese", "tomato", "bun"};

static void find_parts() {
    for (int i = 0; i < SM_PARTS; ++i) {
        part[i].node = op1f_node(page.document, SM_PART[i].name);
        part[i].x0 = SM_PART[i].x0; part[i].y0 = SM_PART[i].y0; part[i].x1 = SM_PART[i].x1; part[i].y1 = SM_PART[i].y1;
        part[i].on = !SM_PART[i].hidden;
        part[i].m[0] = Q; part[i].m[3] = Q;
    }
    idx_lettuce = find("lettuce");
    idx_cook = find("cook");
    idx_off = find("status_off");
    for (int k = 0; k < WISPS; ++k) {
        idx_steam[k] = find_of("steam_", k, -1, -1);
        page.rise[k] = k * 21845;
    }
    for (int k = 0; k < SM_TICKETS; ++k) {
        idx_ticket[k] = find_of("ticket_", k, -1, -1);
        page.sway[k] = k * 23000;
    }
    for (int l = 0; l < 4; ++l) {
        idx_layer[l] = find(LAYERS[l]);
        char stem[12];
        u32 at = 0;
        while (LAYERS[l][at]) { stem[at] = LAYERS[l][at]; ++at; }
        stem[at++] = '_';
        stem[at] = 0;
        for (int k = 0; k < SM_POSES; ++k) pose_node[l][k] = node_of(stem, k, -1, -1);
    }
    for (int i = 0; i < KNOBS; ++i) {
        idx_ptr[i] = find_of("ptr_", i, -1, -1);
        idx_drum[i] = find_of("drum_", i, -1, -1);
        for (int layer = 0; layer < 2; ++layer) idx_name[i][layer] = find_of("name_", i, layer, -1);
        for (int c = 0; c < CELLS; ++c)
            for (int d = 0; d < 10; ++d) digit_node[i][c][d] = node_of("dg_", i, c, d);
    }
    if (!op1f_parts_1) op1f_log(2, "../src/main/smash.cpp", 1, "smash: the base cannot redraw parts of a page");
}

// Each time the page comes up the unit has forgotten what was hidden, so every part is told again, and what the page
// last sent is forgotten, so the next paint shows just what belongs. The page is then drawn whole.
static void fresh_page() {
    for (int i = 0; i < SM_PARTS; ++i) {
        part[i].on = !SM_PART[i].hidden;
        if (part[i].node) op1f_show(part[i].node, part[i].on);
    }
    for (int l = 0; l < 4; ++l) {
        for (int k = 0; k < SM_POSES; ++k) if (pose_node[l][k]) op1f_show(pose_node[l][k], 0);
        page.pose[l] = -1;
    }
    for (int i = 0; i < KNOBS; ++i) {
        for (int c = 0; c < CELLS; ++c) {
            for (int d = 0; d < 10; ++d) if (digit_node[i][c][d]) op1f_show(digit_node[i][c][d], 0);
            page.drum[i][c][0] = page.drum[i][c][1] = -1;
        }
        show(idx_name[i][0], 0);
        show(idx_name[i][1], 0);
        page.shown_q8[i] = -1;
    }
    for (int k = 0; k < WISPS; ++k) page.wisp_on[k] = -1;
    page.layer = -1;
    page.off = 2;
    page.whole = AGAIN;
    rect_count = 0;
}

static int pose_of(int gain) { return sm_pick(POSE_MID + ((gain * POSE_PER_GAIN + (1 << 17)) >> 18), 0, SM_POSES - 1); }

static void set_pose(int layer, int k) {
    if (page.pose[layer] == k) return;
    if (page.pose[layer] >= 0) show_in(pose_node[layer][page.pose[layer]], 0, idx_layer[layer]);
    show_in(pose_node[layer][k], 1, idx_layer[layer]);
    page.pose[layer] = k;
}

// The burger: each part in its band's pose, stacked on the part below; the spatula comes down as any band is pushed.
static void stack(const int* gain) {
    int low = pose_of(gain[0]), mid = pose_of(gain[1]), high = pose_of(gain[2]);
    set_pose(0, low);
    set_pose(1, mid);
    set_pose(2, mid);
    set_pose(3, high);
    int cheese = SM_REST_PATTY - SM_PATTY_H[low], tomato = cheese - SM_CHEESE_H[mid];
    int lettuce = tomato - SM_TOMATO_H[mid] + SM_LETTUCE_UP, bun = lettuce - SM_LETTUCE_H, top = bun - SM_BUN_H[high];
    moved(idx_layer[1], cheese - SM_REST_CHEESE);
    moved(idx_layer[2], tomato - SM_REST_TOMATO);
    moved(idx_lettuce, lettuce - SM_REST_LETTUCE);
    moved(idx_layer[3], bun - SM_REST_BUN);
    int least = low < mid ? low : mid;
    least = least < high ? least : high;
    page.press = sm_pick(POSE_MID - least, 0, POSE_MID) * (Q / POSE_MID);
    moved(idx_cook, top - SM_COOK_GAP + ((page.press * SM_COOK_PRESS) >> 10) - SM_REST_COOK);
}

// A dial: its pointer turned to the knob's place (0 to 100), and its drum rolled toward the number it shows. The drum's
// columns turn like an odometer's: the ones roll freely, the tens and hundreds turn over as the column to their right
// passes 9. A column above the number's own digits stays blank, and the drum slides so the number sits in its window's
// middle. A rolled digit is drawn again in its window.
static void dial(int i, int knob, int number) {
    move(idx_ptr[i], SM_COS[knob], SM_SIN[knob], -SM_SIN[knob], SM_COS[knob], SM_DIAL_X[i], SM_DIAL_Y);
    int len = number >= 100 ? 3 : number >= 10 ? 2 : 1;
    move(idx_drum[i], Q, 0, 0, Q, -((CELLS - len) * SM_CELL) / 2, 0);
    int want = number * 256, s = page.shown_q8[i];
    s = s < 0 ? want : s + ((want - s) >> 2);
    if (s - want < 24 && want - s < 24) s = want;
    if (s == page.shown_q8[i]) return;
    page.shown_q8[i] = s;
    const Part& drum = part[idx_drum[i]];
    dirty(drum.x0, drum.y0 - 5, drum.x1, drum.y1 + 5);
    static const int UNIT[CELLS] = {100 * 256, 10 * 256, 256};
    for (int c = 0; c < CELLS; ++c) {
        int unit = UNIT[c], whole = 0, rest = s;
        while (rest >= unit) { rest -= unit; ++whole; }
        int roll = c == CELLS - 1 ? rest : sm_pick(rest - (unit - 256), 0, 256);
        int pos = whole * 256 + roll, d0 = pos >> 8, frac = pos & 255;
        while (d0 >= 10) d0 -= 10;
        int a = c < CELLS - 1 && whole == 0 ? -1 : d0, b = !frac ? -1 : (d0 == 9 ? 0 : d0 + 1);
        int* was = page.drum[i][c];
        void** cell = digit_node[i][c];
        if (was[0] >= 0 && was[0] != a && was[0] != b && cell[was[0]]) op1f_show(cell[was[0]], 0);
        if (was[1] >= 0 && was[1] != a && was[1] != b && cell[was[1]]) op1f_show(cell[was[1]], 0);
        if (a >= 0 && cell[a]) {
            op1f_show(cell[a], 1);
            int m[9] = {Q, 0, 0, 0, Q, 0, 0, -((frac * SM_DRUM_H) >> 8), 1024};
            op1f_move(cell[a], m);
        }
        if (b >= 0 && cell[b]) {
            op1f_show(cell[b], 1);
            int m[9] = {Q, 0, 0, 0, Q, 0, 0, (((256 - frac) * SM_DRUM_H) >> 8), 1024};
            op1f_move(cell[b], m);
        }
        was[0] = a;
        was[1] = b;
    }
}

// Steam rises over the burger all the time, like steam: each wisp leaves the bun quickly and slows as it climbs, sways
// side to side, and is gone for the last part of its climb before it starts again. A quick attack cycles it faster
// (about 44 frames a climb at 0, 110 at 100), a long release lets it climb higher (24 to 84 px). Each wisp keeps its
// own pace, so they never move together. Phases are 16-bit turns.
static const short SINE[32] = {0, 200, 392, 569, 724, 851, 946, 1004, 1024, 1004, 946, 851, 724, 569, 392, 200, 0, -200, -392, -569, -724, -851, -946, -1004, -1024, -1004, -946, -851, -724, -569, -392, -200};
static const short WISP_PACE[WISPS] = {1024, 1178, 922};

static void steam(int attack, int release) {
    int step = 600 + (100 - attack) * 9, height = 24 + ((release * 614) >> 10);
    for (int k = 0; k < WISPS; ++k) {
        int phase = (page.rise[k] + ((step * WISP_PACE[k]) >> 10)) & 0xffff;
        page.rise[k] = phase;
        int left = (65536 - phase) >> 1, eased = 65536 - ((left * left) >> 14);   // 1 - (1 - t)^2
        int on = phase < 0xd800;
        if (on != page.wisp_on[k]) { show(idx_steam[k], on); page.wisp_on[k] = on; }
        if (!on) continue;
        int sway = SINE[((phase >> 11) + k * 11) & 31] * 3;
        move(idx_steam[k], Q, 0, 0, Q, sway, -((eased >> 6) * height));
    }
}

// The order tickets sway on the rail from where they hang, each at its own pace: a little all the time, more while the
// spatula presses. Moved every other frame. Angles are Q10 radians, small enough that sin is the angle.
static const short TICKET_PACE[SM_TICKETS] = {700, 830, 610};

static void tickets() {
    int want = SWAY_REST + ((page.press * SWAY_PRESS) >> 10);
    page.swing += (want - page.swing + (want > page.swing ? 7 : 0)) >> 3;
    for (int k = 0; k < SM_TICKETS; ++k) {
        int phase = (page.sway[k] + TICKET_PACE[k]) & 0xffff;
        page.sway[k] = phase;
        int sn = (SINE[(phase >> 11) & 31] * page.swing) >> 10, cs = Q - ((sn * sn) >> 11);
        int px = SM_TICKET_X[k], py = SM_TICKET_Y;
        move(idx_ticket[k], cs, sn, -sn, cs, px - ((cs * (px >> 4) - sn * (py >> 4)) >> 6), py - ((sn * (px >> 4) + cs * (py >> 4)) >> 6));
    }
}

static void paint(u32 where, u32 how, int layer) {
    int knob[KNOBS];
    for (int i = 0; i < KNOBS; ++i) {
        int got = 0;
        knob[i] = op1f_param_heard(&op1f_card_smash, ASK, where, (u32)i, &got) == 0 ? sm_pick(got, 0, 100) : SM_START[i];
    }
    if (layer != page.layer) {
        for (int i = 0; i < KNOBS; ++i) { show(idx_name[i][0], layer == 0); show(idx_name[i][1], layer == 1); }
        page.layer = layer;
    }
    for (int i = 0; i < KNOBS; ++i) {
        int v = layer ? sm_extra_of(where, i) : knob[i], number = v;
        if (!layer && i == SM_ATTACK) number = 1 + ((v * 1014 + 512) >> 10);
        if (!layer && i == SM_RELEASE) number = 10 + ((v * 5018 + 512) >> 10);
        dial(i, v, number);
    }

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    if (off != page.off) {
        part[idx_off].on = (unsigned char)off;
        if (part[idx_off].node) op1f_show(part[idx_off].node, (int)off);
        page.off = off;
        page.whole = AGAIN;
    }

    // While its place makes no sound the burger rests; otherwise it follows each band's gain.
    int gain[SM_BANDS] = {0, 0, 0};
    u32 heard = where < (u32)SM_PLACES ? sm_heard[where] : 0;
    page.quiet = heard == page.heard ? page.quiet + 1 : 0;
    page.heard = heard;
    int live = page.quiet < (u32)QUIET_FRAMES && where < (u32)SM_PLACES;
    if (live)
        for (int b = 0; b < SM_BANDS; ++b) gain[b] = sm_shown_gain[where][b];
    stack(gain);
    steam(knob[SM_ATTACK], knob[SM_RELEASE]);
    if (page.tick & 1u) tickets();
}

// On the page every knob moves by its speed: one a detent turned slowly, up to four cranked. Downward, upward, attack
// and release, and with shift low, mid, high and mix, which the pack keeps with the sound.
extern "C" int smash_input(const Op1fInput* e) OP1F_NAMED("smash_input");
extern "C" int smash_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= (u32)KNOBS) return 0;
    volatile int* ticks = e->shift ? shift_ticks : knob_ticks;
    ticks[e->key] = ticks[e->key] + knob_steps(e->turn, &turned_ms[e->key]);
    return 1;
}

static void step_knobs(u32 where) {
    int changed = 0;
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = knob_ticks[k], now = 0;
        if (!ticks) continue;
        knob_ticks[k] = knob_ticks[k] - ticks;
        if (op1f_param_get(&op1f_card_smash, ASK, where, (u32)k, &now) == 0)
            op1f_param_set(&op1f_card_smash, ASK, where, (u32)k, sm_pick(now + ticks, 0, 100));
    }
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = shift_ticks[k];
        if (!ticks || where >= (u32)SM_PLACES) continue;
        shift_ticks[k] = shift_ticks[k] - ticks;
        int was = sm_extra_of(where, k);
        if (where < (u32)OP1F_PLACE_HOSTED) op1f_more_get(&op1f_card_smash, ASK, where, (u32)k, &was);
        sm_extra[where][k] = sm_pick(was + ticks, 0, 100) + 1;
        if (where < (u32)OP1F_PLACE_HOSTED) op1f_more_set(&op1f_card_smash, ASK, where, (u32)k, sm_extra[where][k] - 1);
        else changed = 1;
    }
    if (changed) write_kept(where);
}

static void read_dirty() {
    if (!page.read_all) {
        page.read_all = 1;
        dirty_places[0] = dirty_places[0] | 0x1ffffu;
    }
    for (u32 w = 0; w < 3u; ++w) {
        u32 bits = dirty_places[w];
        if (!bits) continue;
        dirty_places[w] = dirty_places[w] & ~bits;
        for (u32 b = 0; b < 32u; ++b)
            if (bits & (1u << b)) read_kept(w * 32u + b);
    }
}

// Joins overlapping rectangles, then the closest pairs until they fit the base's limit.
static int gather(Rect* out) {
    int n = 0;
    for (u32 i = 0; i < rect_count; ++i) out[n++] = rects[i];
    for (int changed = 1; changed;) {
        changed = 0;
        for (int i = 0; i < n && !changed; ++i)
            for (int j = i + 1; j < n; ++j)
                if (out[i].x0 <= out[j].x1 && out[j].x0 <= out[i].x1 && out[i].y0 <= out[j].y1 && out[j].y0 <= out[i].y1) {
                    out[i].x0 = out[i].x0 < out[j].x0 ? out[i].x0 : out[j].x0; out[i].y0 = out[i].y0 < out[j].y0 ? out[i].y0 : out[j].y0;
                    out[i].x1 = out[i].x1 > out[j].x1 ? out[i].x1 : out[j].x1; out[i].y1 = out[i].y1 > out[j].y1 ? out[i].y1 : out[j].y1;
                    out[j] = out[--n];
                    changed = 1;
                    break;
                }
    }
    while (n > OP1F_REDRAWS_MOST) {
        int bi = 0, bj = 1, best = 0x7fffffff;
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j) {
                int w = (out[i].x1 > out[j].x1 ? out[i].x1 : out[j].x1) - (out[i].x0 < out[j].x0 ? out[i].x0 : out[j].x0);
                int h = (out[i].y1 > out[j].y1 ? out[i].y1 : out[j].y1) - (out[i].y0 < out[j].y0 ? out[i].y0 : out[j].y0);
                if (w * h < best) { best = w * h; bi = i; bj = j; }
            }
        Rect& a = out[bi];
        const Rect& b = out[bj];
        a.x0 = a.x0 < b.x0 ? a.x0 : b.x0; a.y0 = a.y0 < b.y0 ? a.y0 : b.y0; a.x1 = a.x1 > b.x1 ? a.x1 : b.x1; a.y1 = a.y1 > b.y1 ? a.y1 : b.y1;
        out[bj] = out[--n];
    }
    return n;
}

// Names each rectangle with every shown part that reaches into it, in the document's order, from the last part that
// covers the whole rectangle (the black ground, the stove's front, a knob): what lies under it cannot show. 0 when they
// do not fit.
static int redraw() {
    Rect out[RECTS];
    int n = gather(out), total = 0;
    void* names[SM_PARTS];
    for (int r = 0; r < n; ++r) {
        u32 count = 0;
        int from = 0;
        for (int i = SM_PARTS - 1; i > 0; --i) {
            const SmPart& o = SM_PART[i];
            if (part[i].on && part[i].node && o.ox1 > o.ox0 && part[i].m[0] == Q && part[i].m[4] == 0 && part[i].m[5] == 0 &&
                o.ox0 <= out[r].x0 && o.oy0 <= out[r].y0 && o.ox1 >= out[r].x1 && o.oy1 >= out[r].y1) { from = i; break; }
        }
        for (int i = from; i < SM_PARTS; ++i) {
            const Part& p = part[i];
            if (!p.on || !p.node || p.x1 <= out[r].x0 || p.x0 >= out[r].x1 || p.y1 <= out[r].y0 || p.y0 >= out[r].y1) continue;
            names[count++] = p.node;
        }
        total += (int)count;
        if (total > OP1F_REDRAW_PARTS_MOST) return 0;
        if (!op1f_page_redraw(&op1f_card_smash, out[r].x0, out[r].y0, out[r].x1 - out[r].x0, out[r].y1 - out[r].y0, names, count)) return 0;
    }
    return 1;
}

static void age_rects() {
    u32 kept = 0;
    for (u32 i = 0; i < rect_count; ++i)
        if (--rects[i].life > 0) rects[kept++] = rects[i];
    rect_count = kept;
}

extern "C" void smash_frame(const Op1fFrame* now) OP1F_NAMED("smash_frame");
extern "C" void smash_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    read_dirty();
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_smash, "smash.svg");
        if (page.document) find_parts();
        else op1f_log(2, "../src/main/smash.cpp", 1, "smash: its picture was not made; T3 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_smash, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/smash.cpp", 1, "smash: the base did not take its page; T3 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_smash || !(how & (u32)OP1F_SHOWN_UP)) {
        page.up = 0;
        rect_count = 0;
        for (int k = 0; k < KNOBS; ++k) knob_ticks[k] = shift_ticks[k] = 0;
        return;
    }
    if (!page.up) fresh_page();
    page.up = 1;
    ++page.tick;
    step_knobs(where);
    paint(where, how, now->shift ? 1 : 0);
    // A whole frame draws only one of the two pictures the screen swaps between, so its changes are kept for the next.
    if (page.whole) {
        --page.whole;
        age_rects();
        return;
    }
    if (!op1f_page_parts(&op1f_card_smash)) { page.whole = AGAIN; age_rects(); return; }
    if (rect_count && !redraw()) page.whole = AGAIN;
    age_rects();
}
