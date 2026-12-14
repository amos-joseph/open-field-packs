#include "build_r6e_card.h"
#include "flamingo_dsp.h"
#include "flamingo_shape.h"
#include "../knob.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_flamingo OP1F_NAMED("op1f_card_flamingo");

enum { ASK = 0, KNOBS = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, Q = 1024, QUIET = 64 };
enum { CELLS = 3, UNHEARD = -1000, TEXT = 48 };

static const char KEY[] = "flamingo_shift";

extern "C" void flamingo_process(const Op1fEffectBlock* now) OP1F_NAMED("flamingo_process");
extern "C" void flamingo_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)FL_FRAMES) return;
    unsigned more_count = 0;
    const int* more = op1f_more_of_effect(now, &more_count);
    if (more && more_count >= (u32)KNOBS && now->place < (u32)OP1F_PLACE_HOSTED)
        for (int k = 0; k < KNOBS; ++k) fl_extra[now->place][k] = more[k] + 1;
    fl_process(now->place, (FlState*)now->state, now->values, now->period, now->playing, now->fresh, now->left, now->right);
}

// The pond's middle, where the rings spread from (px); the text's digit cell and gap (Q10 px).
enum { POND_X = 246, POND_Y = 158, CELL_W = 8786, GAP_W = 2130, RINGS = 4, POSES = 15, SIZES = 3, AGAIN = 2, RECTS = 64 };

static volatile u32 shown_where, shown_how, dirty_kept[3];
static volatile int knob_ticks[KNOBS], shift_ticks[KNOBS];
static u32 turned_ms[KNOBS];
static struct {
    u32 stood, refusal_said, asked, tick, ripple, read_all, up, whole, song;
    void* neck;
    int cell[KNOBS], digit[KNOBS][CELLS];
    void* document;
} page;
static struct Part { void* node; short x0, y0, x1, y1; unsigned char on; int m[6]; } part[FL_PARTS];
static struct Rect { short x0, y0, x1, y1, life; } rects[RECTS];
static u32 rect_count;
// The necks and the digits sit inside a part: a change to one draws that part's box again.
static void *neck_still, *neck_dunk, *neck_pose[SIZES][POSES], *num[KNOBS][CELLS][10];
static int idx_bird, idx_pads_l, idx_pads_r, idx_flock[2], idx_sun, idx_moon, idx_sing[2], idx_necks, idx_ring[RINGS], idx_off;
static int idx_rate_hz, idx_sign_minus, idx_sign_plus, idx_name[KNOBS][2], idx_digits[KNOBS], idx_mode[FL_MODES], idx_rate[FL_RATES];
static int idx_rnum[3][10], idx_note[12], idx_oct[4];

extern "C" void flamingo_shown(unsigned where, unsigned how) OP1F_NAMED("flamingo_shown");
extern "C" void flamingo_shown(unsigned where, unsigned how) {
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
    if (place >= (u32)OP1F_PLACE_HOSTED && place < (u32)FL_PLACES) { *which = place - (u32)OP1F_PLACE_HOSTED; return OP1F_KEEP_HOSTED; }
    return 0;
}

extern "C" void flamingo_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("flamingo_changed");
extern "C" void flamingo_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    int place = place_of(where, which);
    if (place >= 0) dirty_kept[place >> 5] = dirty_kept[place >> 5] | (1u << (place & 31));
}

static void read_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    int got = op1f_value_get(&op1f_card_flamingo, (u32)where, which, KEY, text, TEXT);
    int found[KNOBS] = {0, 0, 0, 0}, k = 0, n = 0, in = 0, minus = 0;
    for (int i = 0; got > 0 && i < got && k < KNOBS; ++i) {
        char c = text[i];
        if (c >= '0' && c <= '9') { n = n * 10 + (c - '0'); in = 1; }
        else if (c == '-') minus = 1;
        else if (in) { found[k++] = minus ? 0 : n + 1; n = in = minus = 0; }
    }
    for (int j = 0; j < KNOBS; ++j) fl_extra[place][j] = k == KNOBS ? (found[j] > 101 ? 101 : found[j]) : 0;
    if (place >= (u32)OP1F_PLACE_HOSTED) return;
    int moved = k == KNOBS;
    for (int j = 0; j < KNOBS; ++j)
        if (moved && op1f_more_set(&op1f_card_flamingo, ASK, place, (u32)j, fl_extra_of(place, j)) != 0) moved = 0;
    if (moved) op1f_value_set(&op1f_card_flamingo, (u32)where, which, KEY, 0);
    for (int j = 0; j < KNOBS; ++j) {
        int v = 0;
        if (op1f_more_get(&op1f_card_flamingo, ASK, place, (u32)j, &v) == 0) fl_extra[place][j] = v + 1;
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
        put_number(digits, fl_extra_of(place, k));
        for (u32 i = 0; digits[i]; ++i) text[at++] = digits[i];
        text[at++] = k + 1 < KNOBS ? ',' : ']';
    }
    text[at] = 0;
    op1f_value_set(&op1f_card_flamingo, (u32)where, which, KEY, text);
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
    const FlPart& r = FL_PART[i];
    int xs[4] = {r.x0, r.x1, r.x0, r.x1}, ys[4] = {r.y0, r.y0, r.y1, r.y1}, lx = 0x7fffffff, ly = 0x7fffffff, hx = -0x7fffffff, hy = -0x7fffffff;
    for (int k = 0; k < 4; ++k) {
        int x = (a * xs[k] + c * ys[k] + e) >> 10, y = (b * xs[k] + d * ys[k] + f) >> 10;
        lx = x < lx ? x : lx; hx = x > hx ? x : hx; ly = y < ly ? y : ly; hy = y > hy ? y : hy;
    }
    p->x0 = (short)(lx - 1); p->y0 = (short)(ly - 1); p->x1 = (short)(hx + 2); p->y1 = (short)(hy + 2);
    if (p->on) dirty_part(i);
}

static void moved(int i, int dx, int dy) { move(i, Q, 0, 0, Q, dx, dy); }

static int find(const char* name) {
    for (int i = 0; i < FL_PARTS; ++i) {
        const char *a = FL_PART[i].name, *b = name;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == *b) return i;
    }
    return -1;
}

static const char* name_of(const char* stem, int a, int b) {
    static char s[16];
    u32 at = 0;
    while (stem[at] && at < 10u) { s[at] = stem[at]; ++at; }
    if (a >= 10) { s[at++] = '1'; a -= 10; }
    if (a >= 0) s[at++] = (char)('0' + a);
    if (b >= 0) { s[at++] = '_'; if (b >= 10) { s[at++] = '1'; b -= 10; } s[at++] = (char)('0' + b); }
    s[at] = 0;
    return s;
}

static int find_of(const char* stem, int a, int b) { return find(name_of(stem, a, b)); }

// The third digit cell only ever holds the 0 of 100 (left-aligned) or its 1 (right-aligned).
static const char HUNDRED[KNOBS] = {'0', '0', '0', '1'};

static void find_parts() {
    for (int i = 0; i < FL_PARTS; ++i) {
        part[i].node = op1f_node(page.document, FL_PART[i].name);
        part[i].x0 = FL_PART[i].x0; part[i].y0 = FL_PART[i].y0; part[i].x1 = FL_PART[i].x1; part[i].y1 = FL_PART[i].y1;
        part[i].m[0] = Q; part[i].m[3] = Q;
    }
    idx_bird = find("bird");
    idx_pads_l = find("pads_l");
    idx_pads_r = find("pads_r");
    idx_sun = find("sun");
    idx_moon = find("moon");
    idx_necks = find("necks");
    idx_off = find("status_off");
    idx_rate_hz = find("rate_hz");
    idx_sign_minus = find("sign_minus");
    idx_sign_plus = find("sign_plus");
    for (int k = 0; k < 2; ++k) {
        idx_flock[k] = find_of("flock_", k, -1);
        idx_sing[k] = find_of("sing_", k, -1);
    }
    for (int k = 0; k < RINGS; ++k) idx_ring[k] = find_of("ring_", k, -1);
    neck_still = op1f_node(page.document, "neck_still");
    neck_dunk = op1f_node(page.document, "neck_dunk");
    for (int z = 0; z < SIZES; ++z)
        for (int k = 0; k < POSES; ++k) neck_pose[z][k] = op1f_node(page.document, name_of("neck_", z, k));
    for (int i = 0; i < KNOBS; ++i) {
        for (int layer = 0; layer < 2; ++layer) idx_name[i][layer] = find_of("name_", i, layer);
        idx_digits[i] = find_of("digits_", i, -1);
        for (int c = 0; c < CELLS; ++c)
            for (int d = 0; d < 10; ++d) {
                char s[10] = {'n', 'u', 'm', '_', (char)('0' + i), '_', (char)('0' + c), '_', (char)('0' + d), 0};
                num[i][c][d] = c == 2 && '0' + d != HUNDRED[i] ? 0 : op1f_node(page.document, s);
            }
    }
    for (int k = 0; k < FL_MODES; ++k) idx_mode[k] = find_of("mode_", k, -1);
    for (int k = 0; k < FL_RATES; ++k) idx_rate[k] = find_of("rate_", k, -1);
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d) idx_rnum[c][d] = find_of("rnum_", c, d);
    for (int k = 0; k < 12; ++k) idx_note[k] = find_of("note_", k, -1);
    for (int k = 0; k < 4; ++k) idx_oct[k] = find_of("oct_", k + 2, -1);
    if (!op1f_parts_1) op1f_log(2, "../src/main/flamingo.cpp", 1, "flamingo: the base cannot redraw parts of a page");
}

// Each time the page comes up every part is told again whether it shows, and the page is drawn whole.
static void fresh_page() {
    for (int i = 0; i < FL_PARTS; ++i) {
        part[i].on = !FL_PART[i].hidden;
        if (part[i].node) op1f_show(part[i].node, part[i].on);
    }
    if (neck_still) op1f_show(neck_still, 0);
    if (neck_dunk) op1f_show(neck_dunk, 0);
    for (int z = 0; z < SIZES; ++z)
        for (int k = 0; k < POSES; ++k)
            if (neck_pose[z][k]) op1f_show(neck_pose[z][k], 0);
    page.neck = 0;
    for (int i = 0; i < KNOBS; ++i) {
        page.cell[i] = 0x7fffffff;
        for (int c = 0; c < CELLS; ++c) {
            for (int d = 0; d < 10; ++d)
                if (num[i][c][d]) op1f_show(num[i][c][d], 0);
            page.digit[i][c] = -1;
        }
    }
    page.whole = AGAIN;
    rect_count = 0;
}

static void set_neck(void* n) {
    if (n == page.neck) return;
    if (page.neck) op1f_show(page.neck, 0);
    if (n) op1f_show(n, 1);
    page.neck = n;
    dirty_part(idx_necks);
}

static void show_digits(int i, int n, int right) {
    char digits[4] = {0};
    u32 len = 0;
    if (n >= 0) {
        put_number(digits, n);
        while (digits[len]) ++len;
    }
    for (int c = 0; c < CELLS; ++c) {
        int want = c >= (int)len ? -1 : right ? digits[len - 1 - c] - '0' : digits[c] - '0', was = page.digit[i][c];
        if (want == was) continue;
        if (was >= 0 && num[i][c][was]) op1f_show(num[i][c][was], 0);
        if (want >= 0 && num[i][c][want]) op1f_show(num[i][c][want], 1);
        page.digit[i][c] = want;
        dirty_part(idx_digits[i]);
    }
}

// One knob's text: its name for the layer, and the value as digits, a word, a speed in hertz, a signed amount or (manual
// in tune mode) a note. The row is justified: the first column from the left edge, the middle two centred, the last
// to the right edge, so the middle numbers move left by half their width and the last one's sign sits just before it.
static void put_cell(int i, int layer, int got, int tune) {
    int key = (layer << 12) | (tune << 13) | (got & 0xfff);
    if (page.cell[i] == key) return;
    page.cell[i] = key;
    int which = i + layer * KNOBS, heard = got != UNHEARD, number = -1;
    int sync = which == 1 && heard ? fl_synced(fl_pick(got, 0, 100)) : -1, free = which == 1 && heard && sync < 0;
    int note = which == 4 && heard && tune ? fl_note(fl_pick(got, 0, 100)) : -1, sign = 0;
    if (i == 0) {
        for (int k = 0; k < FL_MODES; ++k) show(idx_mode[k], which == 0 && heard && k == fl_pick(got, 0, FL_MODES - 1));
        int name = note, oct = 0;
        while (name >= 12) { name -= 12; ++oct; }
        for (int k = 0; k < 12; ++k) show(idx_note[k], note >= 0 && k == name);
        for (int k = 0; k < 4; ++k) show(idx_oct[k], note >= 0 && k == oct);
    }
    if (i == 1) {
        for (int k = 0; k < FL_RATES; ++k) show(idx_rate[k], which == 1 && heard && k == sync);
        int centi = free ? FL_FREE_CENTI[fl_pick(got, 0, FL_FREE - 1)] : -1, want[3] = {-1, -1, -1};
        if (free) {
            want[0] = want[1] = want[2] = 0;
            while (centi >= 100) { centi -= 100; ++want[0]; }
            while (centi >= 10) { centi -= 10; ++want[1]; }
            want[2] = centi;
        }
        show(idx_rate_hz, free);
        for (int c = 0; c < 3; ++c)
            for (int d = 0; d < 10; ++d) show(idx_rnum[c][d], d == want[c]);
    }
    if (heard && which != 0 && which != 1 && note < 0) {
        number = fl_pick(got, 0, 100);
        if (which == 3) {
            number = (number - 50) * 2;
            sign = number < 0 ? -1 : number > 0 ? 1 : 0;
            number = number < 0 ? -number : number;
        }
    }
    int wide = number < 0 ? 0 : (number >= 100 ? 3 : number >= 10 ? 2 : 1) * CELL_W - GAP_W;
    if (i == 1 || i == 2) moved(idx_digits[i], -(wide >> 1), 0);
    show_digits(i, number, i == 3);
    if (i == 3) {
        show(idx_sign_minus, sign < 0);
        moved(idx_sign_minus, -(wide + GAP_W), 0);
        show(idx_sign_plus, sign > 0);
        moved(idx_sign_plus, -(wide + GAP_W), 0);
    }
    for (int l = 0; l < 2; ++l) show(idx_name[i][l], l == layer);
}

static void paint(u32 where, u32 how, u32 layer) {
    int v[FL_VALUES];
    for (int i = 0; i < KNOBS; ++i) {
        int got = 0;
        if (op1f_param_heard(&op1f_card_flamingo, ASK, where, (u32)i, &got) != 0) got = UNHEARD;
        v[i] = got;
        v[i + KNOBS] = fl_extra_of(where, i);
    }
    int mode = v[FL_MODE] == UNHEARD ? FL_JET : fl_pick(v[FL_MODE], 0, FL_MODES - 1), tune = mode == FL_TUNE;
    for (int i = 0; i < KNOBS; ++i) put_cell(i, (int)layer, v[i + (int)layer * KNOBS], tune);
    ++page.tick;
    show(idx_off, (how & (u32)OP1F_SHOWN_OFF) != 0);

    int depth = v[FL_DEPTH] == UNHEARD ? 0 : fl_pick(v[FL_DEPTH], 0, 100), color = v[FL_COLOR] == UNHEARD ? 50 : fl_pick(v[FL_COLOR], 0, 100);
    u32 phase = where < (u32)FL_PLACES ? fl_phase[where] : 0;
    int bottom = phase < 0x20000000u || phase >= 0xe0000000u;
    void* neck = mode == FL_TAPE && depth > 5 && bottom ? neck_dunk : depth <= 5 ? neck_still : neck_pose[depth <= 40 ? 0 : depth <= 75 ? 1 : 2][((phase >> 16) * (u32)POSES) >> 16];
    if (tune) neck = neck_pose[0][(page.tick >> 2) & 1u ? 0 : 7];
    set_neck(neck);

    int manual = v[FL_MANUAL], mix = v[FL_MIX], tone = v[FL_TONE], width = v[FL_WIDTH];
    int wade = (manual - 50) * 819;
    moved(idx_bird, wade, 0);
    moved(idx_necks, wade, 0);
    moved(idx_pads_l, -width * 256, 0);
    moved(idx_pads_r, width * 256, 0);
    show(idx_flock[0], mix > 33);
    show(idx_flock[1], mix > 66);
    show(idx_sun, tone >= 50);
    show(idx_moon, tone < 50);
    moved(tone >= 50 ? idx_sun : idx_moon, 0, (70 - (tone >= 50 ? tone - 50 : 50 - tone)) * Q);
    page.song += 0x02800000u;
    for (int k = 0; k < 2; ++k) {
        int ph = (int)((page.song + (u32)k * 0x80000000u) >> 16);
        show(idx_sing[k], tune);
        if (tune) moved(idx_sing[k], 296 * Q + wade + ((24 * ph) >> 6), (24 - ((22 * ph) >> 16)) * Q);
    }

    int strength = color < 50 ? 50 - color : color - 50, rings = (strength * 82) >> 10;
    page.ripple += 0x02000000u;
    for (int k = 0; k < RINGS; ++k) {
        int ph = (int)((page.ripple + (u32)k * 0x40000000u) >> 16);
        show(idx_ring[k], k < rings);
        if (k < rings) move(idx_ring[k], 410 + ((2458 * ph) >> 16), 0, 0, 307 + ((1024 * ph) >> 16), POND_X * Q + wade, POND_Y * Q);
    }
}

// Every knob moves by its speed (../knob.h) but mode, one a detent: mode, rate, depth and color, and with shift manual, mix, tone and width, which the pack keeps.
extern "C" int flamingo_input(const Op1fInput* e) OP1F_NAMED("flamingo_input");
extern "C" int flamingo_input(const Op1fInput* e) {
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
        if (op1f_param_get(&op1f_card_flamingo, ASK, where, (u32)k, &now) == 0)
            op1f_param_set(&op1f_card_flamingo, ASK, where, (u32)k, fl_pick(now + ticks, 0, k == 0 ? FL_HIGH[FL_MODE] : 100));
    }
    int changed = 0;
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = shift_ticks[k];
        if (!ticks || where >= (u32)FL_PLACES) continue;
        shift_ticks[k] = shift_ticks[k] - ticks;
        int was = fl_extra_of(where, k);
        if (where < (u32)OP1F_PLACE_HOSTED) op1f_more_get(&op1f_card_flamingo, ASK, where, (u32)k, &was);
        fl_extra[where][k] = fl_pick(was + ticks, 0, 100) + 1;
        if (where < (u32)OP1F_PLACE_HOSTED) op1f_more_set(&op1f_card_flamingo, ASK, where, (u32)k, fl_extra[where][k] - 1);
        else changed = 1;
    }
    if (changed) write_kept(where);
}

static void read_dirty() {
    if (!page.read_all) {
        page.read_all = 1;
        dirty_kept[0] = dirty_kept[0] | 0x1ffffu;
    }
    for (u32 w = 0; w < 3u; ++w) {
        u32 bits = dirty_kept[w];
        if (!bits) continue;
        dirty_kept[w] = dirty_kept[w] & ~bits;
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
    void* names[FL_PARTS];
    int n = 0;
    for (int most = OP1F_REDRAWS_MOST; most >= 1; --most) {
        n = gather(out, most);
        int total = 0;
        for (int r = 0; r < n; ++r)
            for (int i = 0; i < FL_PARTS; ++i) {
                const Part& p = part[i];
                total += p.on && p.node && p.x1 > out[r].x0 && p.x0 < out[r].x1 && p.y1 > out[r].y0 && p.y0 < out[r].y1;
            }
        if (total <= OP1F_REDRAW_PARTS_MOST) break;
    }
    for (int r = 0; r < n; ++r) {
        u32 count = 0;
        for (int i = 0; i < FL_PARTS; ++i) {
            const Part& p = part[i];
            if (!p.on || !p.node || p.x1 <= out[r].x0 || p.x0 >= out[r].x1 || p.y1 <= out[r].y0 || p.y0 >= out[r].y1) continue;
            names[count++] = p.node;
        }
        if (!op1f_page_redraw(&op1f_card_flamingo, out[r].x0, out[r].y0, out[r].x1 - out[r].x0, out[r].y1 - out[r].y0, names, count)) return 0;
    }
    return 1;
}

static void age_rects() {
    u32 kept = 0;
    for (u32 i = 0; i < rect_count; ++i)
        if (--rects[i].life > 0) rects[kept++] = rects[i];
    rect_count = kept;
}

extern "C" void flamingo_frame(const Op1fFrame* now) OP1F_NAMED("flamingo_frame");
extern "C" void flamingo_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    fl_frames = fl_frames + 1u;
    read_dirty();
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_flamingo, "flamingo.svg");
        if (page.document) find_parts();
        else op1f_log(2, "../src/main/flamingo.cpp", 1, "flamingo: its picture was not made; T3 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_flamingo, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/flamingo.cpp", 1, "flamingo: the base did not take its page; T3 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_flamingo || !(how & (u32)OP1F_SHOWN_UP)) {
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
    if (!op1f_page_parts(&op1f_card_flamingo)) { page.whole = AGAIN; age_rects(); return; }
    if (rect_count && !redraw()) page.whole = AGAIN;
    age_rects();
}
