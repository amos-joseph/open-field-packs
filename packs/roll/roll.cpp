#include "build_r6e_card.h"
#include "roll_core.h"
#include "../knob.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_roll OP1F_NAMED("op1f_card_roll");

enum { HOSTS = 2, ASK = 0, MEMORY_ASK = 3, KNOBS = 4, KEYS = 24, ZOOMS = 4, GRIDS_N = 5, CLICK_FIRST = 54, QUEUE = 32, SETTLE_MS = 1000 };
enum { KEY_LIFT = 10, KEY_DROP = 11, KEY_SPLIT = 12, KEY_LEFT = 36, KEY_RIGHT = 37, KEY_REC = 33, KEY_PLAY = 34, KEY_STOP = 35, KEY_HELP = 0, KEY_CHOOSE = 6, KEY_UNDO = 7, KEY_T3 = 8, KEY_T4 = 9 };
// The pages, in a ring: T3 steps left, T4 right.
enum { PAGE_LOOP, PAGE_ROLL, PAGE_SHAPE, PAGE_AUTO, PAGE_FILES, PAGES };
enum { PICK_ONE, PICK_BOX, PICK_BAR, PICK_ROW, PICK_ALL, PICKS };
enum { FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, TICK_LEVEL_5 = 32, KEY_LEVEL_5 = 32 };
// The page: the page row on top, a ruler, piano keys down the left and 24 rows of 6 px (two octaves from a C), a bar
// of 64ths 7 px each (zoomed out, 2, 4 or 8 bars), a strip of 16 bars, and the knobs.
enum { KEYS_W = 22, RULER = 14, TOP = 23, ROW_H = 6, ROWS = 24, UNIT_PX = 7, GRID_B = TOP + ROWS * ROW_H, PAGE_W = 480, PAGE_H = 224 };
enum { MAP_X = 18, MAP_Y = 170, MAP_H = 6, MAP_BARS = 16, KNOB_Y = 179, SAY_MS = 1500, CHORD_MS = 60 };
enum { PITCH_LOW = 0, PITCH_HIGH = 127, NAME_ROOM = 48, FILES_MOST = 64, LIST_ROOM = 2048, VALUE_ROOM = 160 };
// What changes a pattern, for the history: kinds from RO_JOINS up join a run of the same kind.
enum { DID_CLICK = 1, DID_GRAB, DID_KEY, DID_DROP, DID_LIFT, DID_SPLIT, DID_DOUBLE, DID_RECORD, DID_EVEN, DID_VARY, DID_SNAP, DID_SHAPE, DID_FULL, DID_POINT };
enum { DID_BARS = RO_JOINS, DID_FIRST, DID_FEEL, DID_GATES, DID_GATE_RAMP, DID_VEL_RAMP, DID_LANE };
// A key on the page: one to step in at the cursor, or the down and up of one recorded at the playhead.
enum { KEY_STEP, KEY_REC_DOWN, KEY_REC_UP };
// Roll's own clock, with the tape stopped: a bar counted in (REC), or straight from the top (PLAY), then the loop.
enum { OWN_OFF, OWN_COUNT, OWN_PLAY, OWN_GO, COUNT_IN = 384, CLOCK_GONE_MS = 150, BEAT = 96, GAP_MS = 100, LATE_MOST = 24 };
// The click: a decaying square, the bar's first beat higher and louder (Q1.31 levels, half periods in samples).
enum { BLOCK_LEVEL_6 = 36, FRAMES = 64, CLICK_LOUD = 1 << 28, CLICK_SOFT = 1 << 27, CLICK_END = 1 << 21, CLICK_HIGH = 11, CLICK_LOW = 15 };

static const char LOG_FILE[] = "op1f/roll.cpp";
static const char* const KEY[HOSTS] = {"roll_synth", "roll_drum"};
static const char* const PAGE_NAME[PAGES] = {"loop", "roll", "shape", "auto", "files"};
static const char* const PICK_NAME[PICKS] = {"T1: one", "T1: box", "T1: bar", "T1: row", "T1: all"};
static const int GRIDS[GRIDS_N] = {1, 2, 4, 8, 16};
static const char* const GRID_NAME[GRIDS_N] = {"1/64", "1/32", "1/16", "1/8", "1/4"};
static const char NOTE_NAMES[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char* const PERCENT[RO_GATE + 1] = {"0%", "8%", "17%", "25%", "33%", "42%", "50%", "58%", "67%", "75%", "83%", "92%", "100%"};
static const char* const SHAPE_NAME[RO_SHAPES] = {"stutter", "choke", "swell", "fade", "accent", "gallop", "staccato", "build"};
static const char* const SHAPE_WHAT[RO_SHAPES] = {"gates short to long", "gates long to short", "velocity up", "velocity down",
                                                  "beats loud, the rest soft", "long, short, short", "every gate a third",
                                                  "closer together, louder"};

#define C OP1F_COLOUR
static const unsigned PASTEL[12] = {C(0xf4, 0xa3, 0xa3), C(0xf7, 0xbe, 0x9e), C(0xf3, 0xdc, 0x97), C(0xdd, 0xeb, 0xa2), C(0xae, 0xe5, 0xbe), C(0xa3, 0xde, 0xd2),
                                    C(0xa9, 0xcf, 0xf2), C(0xad, 0xbd, 0xea), C(0xc3, 0xb7, 0xf0), C(0xdc, 0xc9, 0xf4), C(0xf2, 0xb8, 0xda), C(0xf4, 0xc5, 0xce)};
static const unsigned DIM[12] = {C(0x5a, 0x3c, 0x3c), C(0x5b, 0x45, 0x3a), C(0x59, 0x51, 0x37), C(0x51, 0x56, 0x3b), C(0x40, 0x54, 0x46), C(0x3c, 0x51, 0x4d),
                                 C(0x3e, 0x4c, 0x59), C(0x40, 0x45, 0x56), C(0x48, 0x43, 0x58), C(0x51, 0x4a, 0x59), C(0x59, 0x44, 0x50), C(0x59, 0x48, 0x4c)};
static const unsigned BLACK = C(0, 0, 0), INK = C(0x1c, 0x1d, 0x1f), LINE = C(0xe6, 0xe7, 0xe8), MID = C(0x55, 0x57, 0x59), FAINT = C(0x26, 0x29, 0x2d), FAINTER = C(0x14, 0x16, 0x1a);
static const unsigned LANE_A = C(0x0f, 0x12, 0x18), LANE_B = C(0x12, 0x0f, 0x15), LANE_DARK = C(0x07, 0x08, 0x0b), HILITE = C(0x1b, 0x22, 0x2c);
static const unsigned ROW_ON = C(0x2a, 0x22, 0x19), PAGE_ON = C(0x23, 0x25, 0x28), BAR_LINE = C(0x3a, 0x3d, 0x42), BEAT_LINE = C(0x24, 0x27, 0x2c), STEP_LINE = C(0x19, 0x1b, 0x1f);
static const unsigned GATE_SHADE = C(0x6b, 0x5a, 0x3a), VEL_SHADE = C(0x5a, 0x2a, 0x2a), LANE_ON = C(0x15, 0x1a, 0x20), LANE_OFF = C(0x34, 0x36, 0x3a);
static const unsigned CURSOR = C(0xa9, 0xcf, 0xf2), PLAY = C(0xf7, 0xbe, 0x9e), FLASH = C(0xff, 0xf8, 0xee), WHITE_KEY = C(0xc8, 0xc9, 0xcb), BLACK_KEY = C(0x26, 0x29, 0x2d);
static const unsigned KNOB[KNOBS] = {C(0x3c, 0x60, 0x87), C(0x8a, 0x65, 0x3c), C(0xa2, 0xa4, 0xa6), C(0xe5, 0x28, 0x17)};
#undef C

// The working memory: both patterns, what plays, the history and the file room.
struct Memory {
    RoPattern pat[HOSTS], look, before, grabbed_from, take_from;
    RoShelf shelf[HOSTS];
    RoHistory history[HOSTS];
    RoClip clip;
    ro_u32 keys[2 * RO_NOTES], room[3 * RO_NOTES];
    unsigned char mid[RO_MID_READ_MOST];
};
enum { MEMORY_BYTES = 800000 };                          // the recipe's memory ask
static_assert(sizeof(Memory) <= MEMORY_BYTES, "the memory ask is too small");
static Memory* volatile mem;

static RoPlayer player[HOSTS];
static volatile u32 running[HOSTS], ticking;              // the instrument's pattern plays; the tape (or MIDI clock) runs
static volatile u32 shown_where, shown_how, reload, reload_made, page_now = PAGE_ROLL;
// Which knobs move by their speed (../knob.h), by page and shift: the ones over a long range; the rest one a detent.
static const unsigned char SPEEDY[PAGES][2][KNOBS] = {{{1, 0, 0, 0}, {1, 0, 0, 0}}, {{1, 1, 1, 1}, {1, 0, 0, 0}},
                                                      {{0, 0, 0, 0}, {0, 0, 0, 0}}, {{1, 0, 0, 0}, {1, 0, 0, 0}}, {{0, 1, 0, 0}, {0, 0, 0, 0}}};
static u32 turned_ms[KNOBS];
static volatile int turned[2][KNOBS], clicked[2][KNOBS];  // the knobs' steps and clicks, shift or not, since the frame took them
// Lift lifts the cursor's bar out (shift: the whole pattern), Drop drops it back over the cursor's bar, the scissors split
// the note under the cursor (shift: join it with the next).
static volatile int lifts, lift_alls, drops, splits, joins, undos, redos, arms;
// T1 chooses the note under the cursor when it comes up untouched, shift + T1 the bar, and held on the roll, blue and
// ochre move the chosen notes, grey, orange and shift + orange change them; T2 undoes (shift: redoes); T3 and T4 step
// the pages; shift + the arrows move the cursor a bar; help held shows the page's controls.
static volatile int moves[3], reshapes[3], t1_taps, t1_bars, t1_drops, page_steps, bar_moves, rec_flips, click_flips;
static volatile u32 t1_down, t1_turned, help_held, rec_on, plays, stops, play_ours, stop_ours;
static volatile u32 print_arm, printing, us_seen;         // one take printed: armed, then 1 while it plays and 2 after
static volatile int print_left;
static volatile u32 own[HOSTS], own_pulses[HOSTS], ticks;   // ticks: a count the frame watches, to see the clock stop
static volatile u32 click_on = 1, click_due, beat_pulse, beat_n;
static int click_amp, click_phase, click_half;           // the click as it sounds, on the audio thread

// Counts the beats from a start; a beat's first pulse asks the sound stage for a click (2: the bar's first, accented).
static void count_beat(u32 h, int start) {
    if (start) beat_pulse = beat_n = 0;
    if (!beat_pulse && click_on && (own[h] == (u32)OWN_COUNT || (own[h] && rec_on))) click_due = beat_n ? 1u : 2u;   // counting in and recording; with the tape running, the unit's own metronome clicks
    beat_pulse = beat_pulse + 1;
    if (beat_pulse == (u32)BEAT) { beat_pulse = 0; beat_n = (beat_n + 1) & 3u; }
}

static int add_held(int a, int b) {                       // a sum held at full scale
    int s = (int)((u32)a + (u32)b);
    if ((~(a ^ b) & (a ^ s)) < 0) s = a < 0 ? (int)0x80000000 : 0x7fffffff;
    return s;
}

extern "C" void roll_process(const Op1fBlock* now) OP1F_NAMED("roll_process");
extern "C" void roll_process(const Op1fBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_6) return;
    u32 due = click_due;
    if (due) {
        click_due = 0;
        click_amp = due == 2u ? CLICK_LOUD : CLICK_SOFT;
        click_half = due == 2u ? CLICK_HIGH : CLICK_LOW;
        click_phase = 0;
    }
    if (!click_amp) return;
    int* left = now->left;
    int* right = now->right;
    u32 frames = now->frames > (u32)FRAMES ? (u32)FRAMES : now->frames;
    for (u32 i = 0; i < frames; ++i) {
        int c = click_phase < click_half ? click_amp : -click_amp;
        if (++click_phase >= click_half << 1) click_phase = 0;
        left[i] = add_held(left[i], c);
        right[i] = add_held(right[i], c);
        click_amp -= click_amp >> 8;
    }
    if (click_amp < CLICK_END) click_amp = 0;
}
static volatile unsigned char once[HOSTS][RO_NOTES];     // a note just recorded ahead of the playhead, passed over once
static u32 last_pulse, last_count, last_ms;              // the tick's own
static volatile u32 queue_a[QUEUE], queue_b[QUEUE], q_head, q_tail;   // keys played on the page: what | host << 2 | key << 3 | note << 8 | velocity << 16, and the playhead's pulse
static volatile u32 taken[HOSTS][KEYS];                  // the note a key taken to record plays, plus one

// ---------------------------------------------------------------- the clock and the keys
static void emit(void* ctx, int on, int pitch, int vel) {
    (void)ctx;
    if (on) op1f_note_on(&op1f_card_roll, (unsigned)pitch, (unsigned)vel, 0);
    else op1f_note_off(&op1f_card_roll, (unsigned)pitch, 0);
}

// Ends what the instrument's pattern left sounding, or, after a stop (the base ended them), forgets them.
static void rest(u32 h) {
    if (running[h]) ro_stop(&player[h], emit, 0);
    else
        for (int k = 0; k < RO_SOUNDING; ++k) player[h].left[k] = 0;
    for (int i = 0; i < RO_NOTES; ++i) once[h][i] = 0;
    running[h] = 0;
}

// Base 71 says where the tape stands; an older base leaves the names at 0, and the loop starts from its top.
extern "C" const char op1f_tape_capture_1 OP1F_NAMED("op1f_tape_capture_1") __attribute__((weak));
extern "C" int op1f_tape_now(Op1fTapeNow* now) OP1F_NAMED("op1f_tape_now") __attribute__((weak));

// Where the tape leads, a pattern starts where the tape stands on its own grid: bar 1 at the tape's first frame.
static int tape_pulse(u32 clock, u32 tempo) {
    if (clock != (u32)OP1F_CLOCK_TAPE || &op1f_tape_capture_1 == 0 || &op1f_tape_now == 0 || !tempo) return -1;
    Op1fTapeNow now = {sizeof now};
    if (op1f_tape_now(&now) != 0) return -1;
    return (int)(ro_tape_pulses(now.place, tempo) & 0x7fffffffu);
}

static void one_pulse(Memory* m, u32 h, u32 clock, u32 jumped, u32 tempo) {
    if (clock == (u32)OP1F_CLOCK_OWN) {                   // the tape stopped: the patterns rest, but for a recording of roll's own
        ticking = 0;
        if (!own[h]) { rest(h); return; }
        if (own[h] == (u32)OWN_GO) own_pulses[h] = COUNT_IN - 1;   // PLAY: no count-in
        if (own[h] == (u32)OWN_COUNT || own[h] == (u32)OWN_GO) {
            own_pulses[h] = own_pulses[h] + 1;
            count_beat(h, own_pulses[h] == 1u || own[h] == (u32)OWN_GO);
            if (own_pulses[h] < (u32)COUNT_IN) return;
            rest(h);
            ro_seek(&player[h], 0);
            running[h] = 1;
            own[h] = OWN_PLAY;
        }
        else count_beat(h, 0);
        ro_pulse(&player[h], &m->shelf[h], emit, 0, once[h]);
        return;
    }
    own[0] = own[1] = OWN_OFF;                            // the tape leads
    int start = jumped || !ticking;
    if (start) {                                          // the tape starts, or set its count back: from where it stands
        rest(h);
        int at = tape_pulse(clock, tempo);
        for (u32 i = 0; i < (u32)HOSTS; ++i) {
            ro_seek(&player[i], at < 0 ? (int)last_pulse : at);
            ro_wrap(&player[i], m->shelf[i].loop);
        }
        ticking = 1;
        printing = print_arm ? 1u : 0u;                  // a print plays the loop once from here, then rests
        print_arm = 0;
        print_left = m->shelf[h].loop - (at < 0 ? player[h].pos : 0);
    }
    count_beat(h, start);
    if (!running[h]) { rest(h); running[h] = 1; }         // back on this instrument, in its place
    if (printing == 1u && --print_left < 0) { printing = 2; ro_hush(&player[h], emit, 0); }
    if (printing == 2u) ro_skip(&player[h], &m->shelf[h]);
    else ro_pulse(&player[h], &m->shelf[h], emit, 0, once[h]);
    ro_skip(&player[h ^ 1u], &m->shelf[h ^ 1u]);
}

// Pulses the clock skipped are played late, up to a quarter of a beat of them. A tick more than 100 ms and more than an
// eighth after the last (the unit was busy) ends what sounds first, so nothing hangs over the gap.
extern "C" void roll_tick(const Op1fTick* now) OP1F_NAMED("roll_tick");
extern "C" void roll_tick(const Op1fTick* now) {
    if (now->bytes < (u32)TICK_LEVEL_5 || now->host >= (u32)HOSTS) return;
    Memory* m = mem;
    if (!m) return;
    u32 h = now->host, ms = op1f_ms(), pulse = now->pulse > 47u ? 47u : now->pulse, gone = 1;
    if (ticks && !now->jumped) {
        u32 d = pulse != last_pulse ? (pulse > last_pulse ? pulse - last_pulse : pulse + 48u - last_pulse) : now->count - last_count;
        if (d >= 1u && d <= (u32)LATE_MOST) gone = d;
        u32 gap = ms - last_ms, us = now->us > 20000000u ? 20000000u : now->us;
        if (gap > 1000000u) gap = 1000000u;
        if (ticking && now->clock != (u32)OP1F_CLOCK_OWN && gap > (u32)GAP_MS && gap * 1000u > 48u * us && running[h]) ro_hush(&player[h], emit, 0);
    }
    ticks = ticks + 1;
    last_pulse = pulse;
    last_count = now->count;
    last_ms = ms;
    if (now->us) us_seen = now->us;
    for (u32 i = 0; i < gone; ++i) one_pulse(m, h, now->clock, i == 0 && now->jumped, now->tempo);
}

// The base ends what the pack left sounding once `run` is back, so a stop only says so: the tick forgets the notes.
extern "C" void roll_run(unsigned host, unsigned how) OP1F_NAMED("roll_run");
extern "C" void roll_run(unsigned host, unsigned how) {
    if (host < (u32)HOSTS && how == (u32)OP1F_RUN_STOP) running[host] = own[host] = rec_on = 0;
}

extern "C" int roll_playing(unsigned host) OP1F_NAMED("roll_playing");
extern "C" int roll_playing(unsigned host) { return host < (u32)HOSTS && running[host]; }

static void queue_key(u32 a, u32 b) {
    u32 t = q_tail;
    if (t - q_head >= (u32)QUEUE) return;
    queue_a[t & (QUEUE - 1)] = a;
    queue_b[t & (QUEUE - 1)] = b;
    q_tail = t + 1;
}

// On its page shift + a key (or a note from a MIDI keyboard) drops the note at the cursor, and it sounds as usual. While
// roll records, it takes the key and plays it itself, to hear how long it is held, and it lands at the playhead.
extern "C" int roll_key(const Op1fKey* e) OP1F_NAMED("roll_key");
extern "C" int roll_key(const Op1fKey* e) {
    if (e->bytes < (u32)KEY_LEVEL_5 || e->host >= (u32)HOSTS) return 0;
    u32 h = e->host;
    if (e->what == (u32)OP1F_UP) {
        if (e->key < 0 || e->key >= KEYS || !taken[h][e->key]) return 0;
        op1f_note_off(&op1f_card_roll, taken[h][e->key] - 1, 0);
        taken[h][e->key] = 0;
        queue_key((u32)KEY_REC_UP | h << 2 | (u32)e->key << 3, (u32)player[h].pos);
        return 0;
    }
    if (e->what != (u32)OP1F_DOWN || e->note > 127u) return 0;
    if (!(shown_how & (u32)OP1F_SHOWN_UP) || shown_where != h) return 0;
    u32 vel = e->velocity & 127u, a = h << 2 | e->note << 8 | vel << 16;
    if (own[h] == (u32)OWN_COUNT) return 0;               // counting in: keys only sound
    if (!running[h] || !rec_on || e->key < 0 || e->key >= KEYS) {
        if (e->shift && page_now == (u32)PAGE_ROLL) queue_key((u32)KEY_STEP | a, 0);   // shift + a key steps it in; a key alone only plays
        return 0;
    }
    if (!op1f_note_on(&op1f_card_roll, e->note, vel ? vel : 100u, 0)) {   // the pattern plays it already: begun again
        op1f_note_off(&op1f_card_roll, e->note, 0);
        op1f_note_on(&op1f_card_roll, e->note, vel ? vel : 100u, 0);
    }
    taken[h][e->key] = e->note + 1;
    queue_key((u32)KEY_REC_DOWN | a | (u32)e->key << 3, (u32)player[h].pos);
    return 1;
}

extern "C" void roll_shown(unsigned where, unsigned how) OP1F_NAMED("roll_shown");
extern "C" void roll_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

// A tape loaded, made or kept at the start: roll opens the files it names. A tape just made from a copy gets copies.
extern "C" void roll_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("roll_changed");
extern "C" void roll_changed(unsigned where, unsigned which, unsigned how) {
    (void)which;
    if (where != (u32)OP1F_KEEP_TAPE) return;
    if (how == (u32)OP1F_KEPT_MADE) reload_made = 1;
    if (how == (u32)OP1F_KEPT_LOADED || how == (u32)OP1F_KEPT_MADE || how == (u32)OP1F_KEPT_START) reload = 1;
}

extern "C" int roll_input(const Op1fInput* e) OP1F_NAMED("roll_input");
extern "C" int roll_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2) return 0;
    if (e->key == (u32)KEY_HELP && e->what != (u32)OP1F_TURN) {   // taken on roll's page, so the firmware's help stays shut; its up comes here, whoever's page is up then
        if (e->what == (u32)OP1F_UP) help_held = 0;
        else if (e->mine) help_held = 1;
        return e->mine ? 1 : 0;
    }
    if (!e->mine) return 0;
    if (e->what == (u32)OP1F_TURN && e->key < (u32)KNOBS) {
        int tick = page_now < (u32)PAGES && SPEEDY[page_now][e->shift ? 1 : 0][e->key] ? knob_steps(e->turn, &turned_ms[e->key]) : e->turn >> 10;
        if (t1_down && page_now == (u32)PAGE_ROLL) {     // T1 held: blue and ochre (shift: octaves) move the chosen notes; grey the length, orange the velocity (shift: the gate)
            if (e->key == 3u && e->shift) reshapes[2] = reshapes[2] + tick;
            else if (e->key >= 2u) reshapes[e->key - 2u] = reshapes[e->key - 2u] + tick;
            else {
                u32 mv = e->key == 1u && e->shift ? 2u : e->key;
                moves[mv] = moves[mv] + tick;
            }
            t1_turned = 1;
            return 1;
        }
        turned[e->shift ? 1 : 0][e->key] = turned[e->shift ? 1 : 0][e->key] + tick;
        return 1;
    }
    u32 down = e->what == (u32)OP1F_DOWN, shifted = e->what == (u32)OP1F_DOWN_SHIFT, up = e->what == (u32)OP1F_UP;
    if (e->key == (u32)KEY_UNDO) {
        if (down) undos = undos + 1;
        if (shifted) redos = redos + 1;
        return 1;
    }
    if (e->key == (u32)KEY_CHOOSE) {
        if (down) { t1_turned = 0; t1_down = 1; }
        if (shifted) t1_bars = t1_bars + 1;
        if (up && t1_down) {
            t1_down = 0;
            if (t1_turned) t1_drops = t1_drops + 1;
            else t1_taps = t1_taps + 1;
        }
        return 1;
    }
    if (e->key == (u32)KEY_T3 || e->key == (u32)KEY_T4) {
        if (down || shifted) page_steps = page_steps + (e->key == (u32)KEY_T3 ? -1 : 1);
        return 1;
    }
    if (e->key == (u32)KEY_LIFT || e->key == (u32)KEY_DROP || e->key == (u32)KEY_SPLIT) {
        if (e->key == (u32)KEY_LIFT && down) lifts = lifts + 1;
        if (e->key == (u32)KEY_LIFT && shifted) lift_alls = lift_alls + 1;
        if (e->key == (u32)KEY_DROP && down) drops = drops + 1;
        if (e->key == (u32)KEY_SPLIT && down) splits = splits + 1;
        if (e->key == (u32)KEY_SPLIT && shifted) joins = joins + 1;
        return 1;
    }
    if (e->key == (u32)KEY_PLAY || e->key == (u32)KEY_STOP) {   // with the tape stopped, roll's own; else the tape's
        u32 mine = own[shown_where & 1u] != (u32)OWN_OFF;
        if (e->key == (u32)KEY_PLAY && (down || shifted)) play_ours = !ticking;
        if (e->key == (u32)KEY_STOP && (down || shifted)) stop_ours = mine;
        u32 ours = e->key == (u32)KEY_PLAY ? play_ours : stop_ours;
        if (ours && (down || shifted)) {
            if (e->key == (u32)KEY_PLAY) plays = plays + 1;
            else stops = stops + 1;
        }
        return (int)ours;
    }
    if (e->key == (u32)KEY_REC) {                         // a stopped tape: a take of roll's own; while anything plays, recording on or off
        if (down && (ticking || own[shown_where & 1u] == (u32)OWN_PLAY)) rec_flips = rec_flips + 1;
        else if (down) arms = arms + 1;
        if (shifted) click_flips = click_flips + 1;
        return 1;
    }
    if (shifted && (e->key == (u32)KEY_LEFT || e->key == (u32)KEY_RIGHT)) {
        bar_moves = bar_moves + (e->key == (u32)KEY_LEFT ? -1 : 1);
        return 1;
    }
    if ((down || shifted) && e->key >= (u32)CLICK_FIRST && e->key < (u32)(CLICK_FIRST + KNOBS)) {
        clicked[shifted][e->key - CLICK_FIRST] = clicked[shifted][e->key - CLICK_FIRST] + 1;
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------- the page's state (display thread)
static struct {
    u32 started, ready, shift, stood, refusal_said, disk, seed, ms, said_at, key_at, follow, grab, sel_h, take, take_h, ticks_seen, ticked_at, too_large_said;
    u32 dirty[HOSTS], dirty_at[HOSTS], tell[HOSTS], publish[HOSTS];
    int page, step, pitch, view, low, grid, len, vel, gate, zoom, lifted, key_step, map_at, row_end;
    int files, file, tab, ask, ask_yes, looks, look_dirty, cut, preset, split, curve, lane, lcur, pick, corner, corner_step, corner_pitch;
    char names[LIST_ROOM], said_text[64], name[HOSTS][NAME_ROOM], text[VALUE_ROOM];
    const char* name_at[FILES_MOST];
    int rec_at[KEYS], rec_note[KEYS], rec_vel[KEYS];
    const char* said;
    RoGrab sel;
} st;

static int pclass(int p) { int n = p; while (n >= 12) n -= 12; return n; }
static int black(int p) { int n = pclass(p); return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

static void say(const char* s) {
    st.said = s;
    st.said_at = st.ms;
}

static int put(char* out, int at, const char* s) { while (*s) out[at++] = *s++; out[at] = 0; return at; }

static int put_num(char* out, int at, int n) {
    char d[8];
    int k = 0;
    if (n < 0) { out[at++] = '-'; n = -n; }
    do { int tens = 0; while (n >= 10) { n -= 10; ++tens; } d[k++] = (char)('0' + n); n = tens; } while (n && k < 8);
    while (k) out[at++] = d[--k];
    out[at] = 0;
    return at;
}

static int same(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static void touched(u32 h, u32 ms) {
    st.dirty[h] = 1;
    st.dirty_at[h] = ms;
    st.publish[h] = 1;
}

static int shown() { return RO_BAR << st.zoom; }

// Keeps the cursor in view: the view moves a page at a time, and an octave at a time so it always starts on a C; the
// strip follows the view.
static void follow() {
    int span = shown();
    if (st.step < st.view || st.step >= st.view + span) st.view = st.step & ~(span - 1);
    st.view = ro_pick(st.view, 0, RO_STEPS - span);
    if (st.pitch < st.low) st.low = st.pitch - pclass(st.pitch);
    if (st.pitch >= st.low + ROWS) {
        int from = st.pitch - ROWS + 1, n = pclass(from);
        st.low = from + (n ? 12 - n : 0);
    }
    int w = MAP_BARS * RO_BAR;
    if (st.view < st.map_at) st.map_at = st.view & ~(RO_BAR - 1);
    if (st.view + span > st.map_at + w) st.map_at = ((st.view + span + RO_BAR - 1) & ~(RO_BAR - 1)) - w;
    if (st.map_at < 0) st.map_at = 0;
}

// The loop's first 64th; the player counts from it.
static int loop_from(u32 h) { return ro_first(&mem->pat[h]) * RO_BAR; }

// The 64th the playhead is in (pos / 6, without a division).
static int play_unit(u32 h) { return (int)(((u32)player[h].pos * 10923u) >> 16) + loop_from(h); }

// Pulses to the nearest step of the grid `g`.
static int on_grid(int pulses, int g) { return ((int)ro_udiv((u32)pulses + 3u, RO_UNIT) + (g >> 1)) & ~(g - 1); }

// ---------------------------------------------------------------- files: a pattern a .mid file, named in the tape
static int is_mid(const char* n) {
    int k = 0;
    while (n[k]) ++k;
    return k > 4 && n[k - 4] == '.' && (n[k - 3] | 32) == 'm' && (n[k - 2] | 32) == 'i' && (n[k - 1] | 32) == 'd';
}

enum { TAB_OPEN, TAB_NEW, TAB_COPY, TAB_DELETE, TABS };
static int file_rows() { return st.tab == TAB_NEW ? 1 : st.files; }
static int last_row() { int n = file_rows(); return n ? n - 1 : 0; }
static int row_file() { return st.tab != TAB_NEW && st.file >= 0 && st.file < st.files ? st.file : -1; }

static void list_files() {
    st.files = 0;
    int got = op1f_list(&op1f_card_roll, 0, st.names, sizeof st.names);
    for (int i = 0, at = 0; i < got && st.files < FILES_MOST; ++i) {
        const char* n = st.names + at;
        while (st.names[at]) ++at;
        ++at;
        if (is_mid(n)) st.name_at[st.files++] = n;
    }
    st.file = ro_pick(st.file, 0, last_row());
    st.look_dirty = 1;
}

static int listed(const char* n) {
    for (int f = 0; f < st.files; ++f)
        if (same(st.name_at[f], n)) return 1;
    return 0;
}

// The first name free for the instrument: synth 01.mid, drum 01.mid; 0 when the 99 are taken.
static const char* next_free(u32 h, char* out) {
    for (int k = 1; k < 100; ++k) {
        int t = put(out, 0, h ? "drum " : "synth ");
        out[t++] = (char)('0' + ro_udiv((u32)k, 10u));
        out[t++] = (char)('0' + (u32)k - 10u * ro_udiv((u32)k, 10u));
        put(out, t, ".mid");
        if (!listed(out) && !same(out, st.name[h ^ 1u])) return out;
    }
    return 0;
}

static const char* free_name(u32 h, char* out) {
    list_files();
    return next_free(h, out);
}

static void copy_name(char* to, const char* from) {
    int k = 0;
    while (from[k] && k < NAME_ROOM - 1) { to[k] = from[k]; ++k; }
    to[k] = 0;
}

// The file's name as a JSON string, for the tape.
static void tell_tape(u32 h) {
    if (!st.tell[h]) return;
    char* t = st.text;
    int at = 0;
    t[at++] = '"';
    for (const char* n = st.name[h]; *n && at < VALUE_ROOM - 4; ++n) {
        if (*n == '"' || *n == '\\') t[at++] = '\\';
        t[at++] = *n;
    }
    t[at++] = '"';
    t[at] = 0;
    int answer = op1f_value_set(&op1f_card_roll, (u32)OP1F_KEEP_TAPE, 0, KEY[h], t);
    if (answer != OP1F_NOT_NOW) st.tell[h] = 0;
    if (answer == OP1F_TOO_LARGE && !st.too_large_said) {
        st.too_large_said = 1;
        op1f_log(2, LOG_FILE, 1, "roll: the tape has no room left for its file names");
    }
}

static int write_file(const RoPattern* p, const char* name) {
    Memory* m = mem;
    int bytes = ro_mid_write(p, m->mid, us_seen ? us_seen * 96u : 500000u, m->keys, m->room);
    return op1f_write(&op1f_card_roll, 0, name, m->mid, (unsigned)bytes) == bytes;
}

// The open pattern written before another takes its place; 0 when it has edits that could not be written.
static int saved(u32 h) {
    if (!st.dirty[h]) return 1;
    char n[NAME_ROOM];
    if (!st.name[h][0] && free_name(h, n)) { copy_name(st.name[h], n); st.tell[h] = 1; }
    if (st.name[h][0] && write_file(&mem->pat[h], st.name[h])) { st.dirty[h] = 0; return 1; }
    say("not saved");
    return 0;
}

static void publish(u32 h) {
    ro_publish(&mem->shelf[h], &mem->pat[h]);
    st.publish[h] = 0;
}

// Answers the notes read, or less than 0: -1 too large, -2 not a .mid file, -3 timing not in beats, -4 no such file,
// -5 not read.
static const char* const MID_WRONG[] = {"the file is too large", "not a .mid file", "timing not in beats", "missing", "can't read it"};
static int read_file(const char* name, RoPattern* p) {
    Memory* m = mem;
    int got = op1f_read(&op1f_card_roll, 0, name, m->mid, RO_MID_READ_MOST);
    if (got == OP1F_TOO_LARGE) return -1;
    if (got == OP1F_NO_FILE) return -4;
    if (got < 0) return -5;
    return ro_mid_read(p, m->mid, got, m->room, &st.cut);
}

// A new pattern for the instrument: its history goes, and nothing is chosen, held or lifted from the last.
static void opened(u32 h) {
    ro_forget(&mem->history[h]);
    if (st.sel_h == h) { st.grab = 0; ro_let_all_go(&st.sel); }
    publish(h);
}

// The tape's file for the instrument: a name to open, a pattern from roll 4 to keep as a new file, or nothing. A tape
// just made from a copy takes copies of its files under new names.
static void load(u32 h, u32 made) {
    Memory* m = mem;
    RoPattern* p = &m->pat[h];
    char* t = st.text;
    int got = op1f_value_get(&op1f_card_roll, (u32)OP1F_KEEP_TAPE, 0, KEY[h], t, VALUE_ROOM);
    st.name[h][0] = 0;
    st.dirty[h] = st.tell[h] = 0;
    ro_empty(p);
    if (got > 1 && t[0] == '{') {                         // roll 4 kept the pattern in the tape: now a file
        ro_read_old(p, t, got);
        char n[NAME_ROOM];
        if (free_name(h, n)) { copy_name(st.name[h], n); st.dirty[h] = st.tell[h] = 1; }
    } else if (got > 1 && t[0] == '"') {
        int k = 0;
        for (int at = 1; at < got && t[at] && t[at] != '"' && k < NAME_ROOM - 1; ++at) {
            if (t[at] == '\\' && at + 1 < got) ++at;
            st.name[h][k++] = t[at];
        }
        st.name[h][k] = 0;
        int notes = st.name[h][0] ? read_file(st.name[h], p) : 0;
        if (notes < 0) {
            ro_empty(p);
            put(st.said_text, put(st.said_text, 0, st.name[h]), notes == -4 ? " is missing" : ": can't read it");
            say(st.said_text);
            if (notes != -4) { st.name[h][0] = 0; st.tell[h] = 1; }   // left as it is: an edit goes to a new file
        } else if (made) {
            char n[NAME_ROOM];
            if (free_name(h, n) && write_file(&mem->pat[h], n)) { copy_name(st.name[h], n); st.tell[h] = 1; }
        }
    }
    opened(h);
}

// The open file written a second after the last edit (a pattern with no file yet takes a new name), never while disk
// mode is open.
static void save(u32 h, u32 ms, u32 disk) {
    tell_tape(h);
    if (!st.dirty[h] || disk || ms - st.dirty_at[h] < (u32)SETTLE_MS) return;
    if (!st.name[h][0]) {
        char n[NAME_ROOM];
        if (!free_name(h, n)) { say("99 files: make room"); st.dirty_at[h] = ms; return; }
        copy_name(st.name[h], n);
        st.tell[h] = 1;
    }
    if (write_file(&mem->pat[h], st.name[h])) st.dirty[h] = 0;
    else { st.dirty_at[h] = ms; say("not saved"); }       // tried again a second on
    tell_tape(h);
}

// ---------------------------------------------------------------- edits
static void end_take(u32 ms) {
    if (!st.take) return;
    st.take = 0;
    if (ro_remember(&mem->history[st.take_h], &mem->take_from, &mem->pat[st.take_h], DID_RECORD, ms)) touched(st.take_h, ms);
}

static void before(u32 h) {
    end_take(st.ms);
    ro_copy(&mem->before, &mem->pat[h], sizeof mem->before);
}

static void did(u32 h, int kind, u32 ms) {
    if (ro_remember(&mem->history[h], &mem->before, &mem->pat[h], kind, ms)) touched(h, ms);
}

static void pick_up(u32 h) {
    end_take(st.ms);
    ro_copy(&mem->grabbed_from, &mem->pat[h], sizeof mem->grabbed_from);
    st.grab = 1;
}

// The selection is put down where it lies, as one step of the history, and stays chosen.
static void put_down(u32 ms) {
    if (!st.grab) return;
    u32 h = st.sel_h;
    RoPattern* p = &mem->pat[h];
    ro_reach(p, ro_settle(p, &st.sel));
    ro_let_gone_go(p, &st.sel);
    if (ro_remember(&mem->history[h], &mem->grabbed_from, p, DID_GRAB, ms)) touched(h, ms);
    st.grab = 0;
}

static void full() { say("full: 1000 notes"); }

static void record(u32 h, int k, int up, u32 ms) {
    RoPattern* p = &mem->pat[h];
    int g = GRIDS[st.grid], lp = ro_loop(p), held = up - st.rec_at[k];
    if (held < 0) held += lp;
    int s = on_grid(st.rec_at[k], g), len = on_grid(held, g), steps = ro_bars(p) * RO_BAR, from = ro_first(p) * RO_BAR;
    if (s >= steps) s -= steps;
    if (len < g) len = g;
    put_down(ms);
    if (st.take && st.take_h != h) end_take(ms);
    if (!st.take) { ro_copy(&mem->take_from, p, sizeof *p); st.take = 1; st.take_h = h; }
    int off = st.rec_at[k] - s * RO_UNIT;                 // how far from its step it was played
    if (off > lp >> 1) off -= lp;
    if (off < -(lp >> 1)) off += lp;
    int i = ro_put(p, from + s, len, st.rec_note[k] - 1, st.rec_vel[k] ? st.rec_vel[k] : st.vel, off, st.gate);
    if (i >= 0) {
        int ahead = ro_when(p, &p->note[i]) - from * RO_UNIT - st.rec_at[k], passed = player[h].pos - st.rec_at[k];   // plays after the key's down, and not reached yet
        while (ahead < 0) ahead += lp;
        while (ahead >= lp) ahead -= lp;
        if (passed < 0) passed += lp;
        if (ahead > 0 && ahead <= g * (RO_UNIT >> 1) && passed < ahead) once[h][i] = 1;
        touched(h, ms);
    }
    else full();
    st.rec_note[k] = 0;
}

// The chosen notes of the instrument shown, in time order, into mem->keys; answers how many.
static int chosen(u32 h) { return st.sel_h == h && st.sel.count ? ro_in_order(&mem->pat[h], &st.sel, mem->keys, mem->room) : 0; }

static void page_roll(u32 h, u32 ms, int d[2][KNOBS], int c[2][KNOBS]) {
    RoPattern* p = &mem->pat[h];
    int unit = GRIDS[st.grid];
    if (d[0][0]) { st.step = ro_pick(st.step + d[0][0] * unit, 0, RO_STEPS - unit); st.follow = 0; follow(); }
    if (d[0][1]) { st.pitch = ro_pick(st.pitch + d[0][1], PITCH_LOW, PITCH_HIGH); follow(); }
    if (d[0][2]) st.len = ro_snap_len(st.len, d[0][2], unit);
    if (d[0][3]) st.vel = ro_pick(st.vel + d[0][3] * 4, 1, 127);
    if (d[1][0]) {                                        // shift: scroll a bar at a time, the cursor kept in view
        st.view = ro_pick(st.view + d[1][0] * RO_BAR, 0, RO_STEPS - shown());
        st.step = ro_pick(st.step, st.view, st.view + shown() - unit);
        st.follow = 0;
        follow();
    }
    if (d[1][1]) { st.zoom = ro_pick(st.zoom - d[1][1], 0, ZOOMS - 1); follow(); }   // right: in, fewer bars
    if (d[1][2]) { st.grid = ro_pick(st.grid + d[1][2], 0, GRIDS_N - 1); st.step &= ~(GRIDS[st.grid] - 1); }
    if (d[1][3]) st.gate = ro_pick(st.gate + d[1][3], 1, RO_GATE);
    if (c[0][0]) {                                        // blue: a note at the cursor, or none
        before(h);
        int i = ro_at(p, st.step, st.pitch);
        if (i >= 0) { ro_drop(p, i); ro_let_go(&st.sel, i); }
        else if (ro_put(p, st.step, st.len, st.pitch, st.vel, 0, st.gate) >= 0) ro_reach(p, st.step + st.len);
        else full();
        did(h, DID_CLICK, ms);
    }
    if (c[1][0]) {                                        // shift blue: the cursor to the playhead, or to the top
        st.step = running[h] ? play_unit(h) & ~(unit - 1) : 0;
        follow();
    }
    if (c[0][1] || c[1][1]) {                             // ochre: the cursor to the next note (shift: the one before)
        int i = ro_next(p, st.step, st.pitch, c[0][1] ? 1 : -1);
        if (i >= 0) { st.step = p->note[i].start; st.pitch = p->note[i].pitch; st.follow = 0; follow(); }
        else say("no notes");
    }
    if (c[0][2]) st.follow = !st.follow;                  // grey: the view follows the playhead
    if (c[0][3]) { st.pick = st.pick == PICKS - 1 ? 0 : st.pick + 1; st.corner = 0; }   // orange: what T1 chooses
}

static void page_shape(u32 h, u32 ms, int d[2][KNOBS], int c[2][KNOBS]) {
    RoPattern* p = &mem->pat[h];
    if (d[0][0]) st.preset = ro_pick(st.preset + d[0][0], 0, RO_SHAPES - 1);
    if (d[1][0]) st.split = ro_pick(st.split + d[1][0], 0, GRIDS_N);   // shift + blue: the split size, 1/64 to 1/4, or none
    if (d[1][2]) st.curve = ro_pick(st.curve + d[1][2], -1, 1);         // shift + grey: ramps eased in, straight or eased out
    int any = 0;
    for (int k = 0; k < KNOBS; ++k) any |= (k && (d[0][k] || (k != 2 && d[1][k]))) || c[0][k] || c[1][k];
    if (!any) return;
    int n = chosen(h);
    if (!n) { say("choose notes first"); return; }
    int gates = d[0][1] + d[1][1], gramp = d[0][2], vramp = d[0][3] + d[1][3];
    if (gates) {
        before(h);
        for (int k = 0; k < n; ++k) { RoNote* w = &p->note[mem->keys[k]]; w->gate = (unsigned char)ro_pick(w->gate + gates, 1, RO_GATE); }
        did(h, DID_GATES, ms);
    }
    if (gramp) { before(h); ro_gate_ramp(p, mem->keys, n, gramp, st.curve); did(h, DID_GATE_RAMP, ms); }
    if (vramp) { before(h); ro_vel_ramp(p, mem->keys, n, vramp, st.curve); did(h, DID_VEL_RAMP, ms); }
    if (c[0][0] || c[1][0]) {                             // blue click: the notes split at the split size (or built), then shaped
        before(h);
        if (st.preset == RO_BUILD ? !ro_build(p, &st.sel, mem->keys, n) : st.split < GRIDS_N && !ro_slice(p, &st.sel, GRIDS[st.split])) {
            ro_copy(p, &mem->before, sizeof *p);
            ro_let_gone_go(p, &st.sel);
            full();
            return;
        }
        n = chosen(h);
        ro_shape(p, mem->keys, n, st.preset, st.curve);
        did(h, DID_SHAPE, ms);
        int at = put(st.said_text, 0, SHAPE_NAME[st.preset]);
        at = put_num(st.said_text, put(st.said_text, at, " on "), n);
        put(st.said_text, at, n == 1 ? " note" : " notes");
        say(st.said_text);
    }
    if (c[0][2] || c[1][2]) {
        before(h);
        for (int k = 0; k < n; ++k) p->note[mem->keys[k]].gate = RO_GATE;
        did(h, DID_FULL, ms);
        say("full gates");
    }
    if (c[0][3] || c[1][3]) {                             // the chosen notes take the first one's velocity (shift: each a little apart)
        before(h);
        int v = p->note[mem->keys[0]].vel;
        for (int k = 0; k < n; ++k) {
            RoNote* w = &p->note[mem->keys[k]];
            st.seed = st.seed * 1664525u + 1013904223u;
            w->vel = (unsigned char)ro_pick(c[0][3] ? v : w->vel + (int)(st.seed >> 28) - 8, 1, 127);
        }
        did(h, c[0][3] ? DID_EVEN : DID_VARY, ms);
        say(c[0][3] ? "evened out" : "varied");
    }
}

static void lane_follow(u32 h) {
    int from = loop_from(h), steps = ro_bars(&mem->pat[h]) * RO_BAR;
    st.lcur = ro_pick(st.lcur, from, from + steps - RO_POINT) & ~(RO_POINT - 1);
    int span = shown();
    if (st.lcur < st.view || st.lcur >= st.view + span) st.view = ro_pick(st.lcur & ~(span - 1), 0, RO_STEPS - span);
    int w = MAP_BARS * RO_BAR;
    if (st.view < st.map_at) st.map_at = st.view & ~(RO_BAR - 1);
    if (st.view + span > st.map_at + w) st.map_at = ((st.view + span + RO_BAR - 1) & ~(RO_BAR - 1)) - w;
}

static void page_auto(u32 h, u32 ms, int d[2][KNOBS], int c[2][KNOBS]) {
    RoPattern* p = &mem->pat[h];
    int i = st.lcur / RO_POINT;
    if (d[0][0] || d[1][0]) {                             // blue: along the loop a 1/16 at a time (shift: drawing the point there)
        int v = ro_point(p, st.lane, i);
        st.lcur += (d[0][0] + d[1][0]) * RO_POINT;
        lane_follow(h);
        if (d[1][0] && v >= 0) {
            before(h);
            int to = st.lcur / RO_POINT;
            for (int k = i < to ? i : to; k <= (i < to ? to : i); ++k) ro_set_point(p, st.lane, k, v);
            did(h, DID_LANE, ms);
        }
        i = st.lcur / RO_POINT;
    }
    if (d[0][1] || d[1][1]) st.lane = d[0][1] + d[1][1] > 0 ? RO_LANE_VEL : RO_LANE_GATE;
    int pt = d[0][2] + d[1][2], ramp = d[0][3] + d[1][3];
    if (pt || ramp) {                                     // grey: the point; orange: the point, and a line to it from the last
        before(h);
        int v = ro_point(p, st.lane, i);
        ro_set_point(p, st.lane, i, (v < 0 ? RO_GATE : v) + pt + ramp);
        if (ramp && !ro_ramp(p, st.lane, i)) say("no point before");
        did(h, DID_LANE, ms);
    }
    if (c[0][2] || c[1][2]) {                             // grey click: the point goes (shift: the whole lane)
        before(h);
        if (c[1][2]) for (int k = 0; k < RO_POINTS / 2; ++k) p->lane[st.lane][k] = 0;
        else ro_set_point(p, st.lane, i, -1);
        did(h, DID_POINT, ms);
        if (c[1][2]) say(st.lane ? "velocity lane cleared" : "gate lane cleared");
    }
}

static void page_loop(u32 h, u32 ms, int d[2][KNOBS], int c[2][KNOBS]) {
    RoPattern* p = &mem->pat[h];
    if (d[1][0]) {                                        // shift blue: the loop's first bar, the view along with it
        before(h);
        p->first = ro_pick(ro_first(p) + d[1][0], 0, RO_BARS_MOST - ro_bars(p));
        st.view = p->first * RO_BAR;
        st.step = ro_pick(st.step, st.view, RO_STEPS - 1) & ~(GRIDS[st.grid] - 1);
        follow();
        did(h, DID_FIRST, ms);
    }
    if (d[0][0]) { before(h); p->bars = ro_pick(p->bars + d[0][0], 1, RO_BARS_MOST - ro_first(p)); did(h, DID_BARS, ms); }
    int feel = d[0][1] + d[1][1], swing = d[0][2] + d[1][2], grid = d[0][3] + d[1][3];
    if (feel || swing || grid) {                          // ochre quantize, grey swing, orange the swing's grid
        before(h);
        if (feel) p->loose = ro_pick(p->loose - feel, 0, RO_LOOSE_MOST);
        if (swing) p->swing = ro_pick(p->swing + swing, 0, RO_SWING_MOST);
        if (grid) p->swing_grid = grid > 0;
        did(h, DID_FEEL, ms);
    }
    if (c[0][0] || c[1][0]) {                             // blue click: the loop twice as long
        before(h);
        if (!ro_double(p)) say("as long as it goes");
        ro_let_gone_go(p, &st.sel);
        did(h, DID_DOUBLE, ms);
    }
    if (c[0][1] || c[1][1]) {
        before(h);
        if (!ro_snap_feel(p)) say("on the grid already");
        did(h, DID_SNAP, ms);
    }
    if (c[0][3] || c[1][3]) { print_arm = !print_arm; say(print_arm ? "the next tape start prints one take" : "no print"); }
}

// Opens a file as the instrument's pattern, saving the one open first; the tape remembers it.
static void open_file(u32 h, const char* name, int copy) {
    Memory* m = mem;
    char n[NAME_ROOM];
    copy_name(n, name);                                   // a save below may list the folder again under `name`
    if (!saved(h)) return;
    int notes = read_file(n, &m->look);
    if (notes < 0) { say(MID_WRONG[-notes - 1]); return; }
    if (copy) {
        if (!free_name(h, n)) { say("99 files: make room"); return; }
        if (!write_file(&m->look, n)) { say("not saved"); return; }
    }
    ro_copy(&m->pat[h], &m->look, sizeof m->look);
    copy_name(st.name[h], n);
    st.tell[h] = 1;
    st.dirty[h] = 0;
    opened(h);
    tell_tape(h);
    put(st.said_text, put(st.said_text, 0, copy ? "copied to " : "opened "), n);
    say(st.cut & 1 ? "notes past the last bar left out" : st.cut ? "full: the first 1000 notes" : st.said_text);
    st.page = PAGE_ROLL;
    st.step = st.view = st.map_at = 0;
    st.follow = 0;
    follow();
}

// The ochre click on the files page: the tab's action on the chosen row; delete asks first.
static void file_act(u32 h, u32 ms) {
    (void)ms;
    if (st.disk) { st.ask = 0; say("disk mode is open"); return; }
    int f = row_file();
    if (st.ask) {
        st.ask = 0;
        if (!st.ask_yes || f < 0) { say("kept"); return; }
        int open = same(st.name_at[f], st.name[h]);
        if (op1f_remove(&op1f_card_roll, 0, st.name_at[f]) != 0) { say("not deleted"); return; }
        say("deleted");
        if (open) { st.name[h][0] = 0; st.tell[h] = 1; st.dirty[h] = 0; ro_empty(&mem->pat[h]); opened(h); tell_tape(h); }
        list_files();
        return;
    }
    if (st.tab == TAB_NEW) {
        char n[NAME_ROOM];
        if (!saved(h)) return;
        if (!free_name(h, n)) { say("99 files: make room"); return; }
        ro_empty(&mem->look);
        if (!write_file(&mem->look, n)) { say("not saved"); return; }
        ro_empty(&mem->pat[h]);
        copy_name(st.name[h], n);
        st.tell[h] = 1;
        opened(h);
        tell_tape(h);
        put(st.said_text, put(st.said_text, 0, "new: "), n);
        say(st.said_text);
        st.page = PAGE_ROLL;
        st.step = st.view = st.map_at = 0;
        follow();
        return;
    }
    if (f < 0) { say("no .mid files"); return; }
    if (st.tab == TAB_OPEN && same(st.name_at[f], st.name[h])) { say("already open"); return; }
    if (st.tab == TAB_OPEN || st.tab == TAB_COPY) { open_file(h, st.name_at[f], st.tab == TAB_COPY); return; }
    st.ask = 1;
    st.ask_yes = 0;
}

static void page_files(u32 h, u32 ms, int d[2][KNOBS], int c[2][KNOBS]) {
    int blue = d[0][0] + d[1][0], ochre = d[0][1] + d[1][1];
    if (blue) {
        st.tab = ro_pick(st.tab + blue, 0, TABS - 1);
        st.ask = 0;
        st.file = 0;
        for (int f = 0; f < st.files; ++f)
            if (same(st.name_at[f], st.name[h])) st.file = f;
        st.look_dirty = 1;
    }
    if (ochre && st.ask) st.ask_yes = ochre > 0;
    else if (ochre) { st.file = ro_pick(st.file + ochre, 0, last_row()); st.look_dirty = 1; }
    if (c[0][1] || c[1][1]) file_act(h, ms);
    if (st.look_dirty) {
        st.look_dirty = 0;
        int f = row_file();
        st.looks = f >= 0 && !st.disk ? read_file(st.name_at[f], &mem->look) : -6;
    }
}

static int take(volatile int* v) { int n = *v; *v = *v - n; return n; }

static void edit(u32 h, u32 ms) {
    Memory* m = mem;
    RoPattern* p = &m->pat[h];
    if (st.sel_h != h) { put_down(ms); ro_let_all_go(&st.sel); st.sel_h = h; }
    int d[2][KNOBS], c[2][KNOBS];
    for (int l = 0; l < 2; ++l)
        for (int k = 0; k < KNOBS; ++k) { d[l][k] = take(&turned[l][k]); c[l][k] = take(&clicked[l][k]); }
    int steps = take(&page_steps);
    if (steps) {                                          // T3 and T4: round the ring of pages
        put_down(ms);
        st.page += steps;
        while (st.page < 0) st.page += PAGES;
        while (st.page >= PAGES) st.page -= PAGES;
        st.ask = 0;
        st.corner = 0;
        if (st.page == PAGE_FILES) {
            list_files();
            st.file = 0;
            for (int f = 0; f < st.files; ++f)
                if (same(st.name_at[f], st.name[h])) st.file = f;
        }
        if (st.page == PAGE_AUTO) { st.lcur = st.step; lane_follow(h); }
    }
    {                                                     // T1 held on the roll: blue and ochre move the chosen notes, grey, orange and shift + orange change them
        int mt = take(&moves[0]), mp = take(&moves[1]), mo = take(&moves[2]), unit = GRIDS[st.grid];
        int dl = take(&reshapes[0]), dv = take(&reshapes[1]), dg = take(&reshapes[2]);
        int by = mt * unit, pitches = mp + mo * 12;
        if ((by || pitches) && st.sel.count) {
            if (!st.grab) pick_up(h);
            if (ro_shift(p, &st.sel, &by, &pitches)) touched(h, ms);
        }
        if ((dl || dv || dg) && st.sel.count) {
            if (!st.grab) pick_up(h);
            int changed = dl && ro_relength(p, &st.sel, dl, unit);
            if ((dv || dg) && ro_reshape(p, &st.sel, dv * 4, dg)) changed = 1;
            if (changed) touched(h, ms);
        }
        if (by || pitches) {
            st.step = ro_pick(st.step + by, 0, RO_STEPS - unit);
            st.pitch = ro_pick(st.pitch + pitches, PITCH_LOW, PITCH_HIGH);
            if (by) st.follow = 0;
            follow();
        }
    }
    if (st.grab) st.corner = 0;
    if (take(&t1_drops)) put_down(ms);
    if (take(&t1_taps)) {                                 // T1: what the mode takes in, chosen, or let go when it all was
        int i = ro_at(p, st.step, st.pitch);
        if (st.pick == PICK_ONE) {
            if (i >= 0 && ro_held(&st.sel, i)) ro_let_go(&st.sel, i);
            else if (i >= 0) ro_hold(&st.sel, i);
            else if (st.sel.count) ro_let_all_go(&st.sel);
            else say("no note here");
        }
        if (st.pick == PICK_BOX && !st.corner) { st.corner = 1; st.corner_step = st.step; st.corner_pitch = st.pitch; say("box: T1 at the other corner"); }
        else if (st.pick == PICK_BOX) {
            int a = st.corner_step < st.step ? st.corner_step : st.step, b = st.corner_step < st.step ? st.step : st.corner_step;
            int lo = st.corner_pitch < st.pitch ? st.corner_pitch : st.pitch, hi = st.corner_pitch < st.pitch ? st.pitch : st.corner_pitch;
            st.corner = 0;
            if (!ro_choose(p, &st.sel, a, b + GRIDS[st.grid], lo, hi)) say("no notes in the box");
        }
        if (st.pick == PICK_BAR && !ro_choose(p, &st.sel, st.step & ~(RO_BAR - 1), (st.step & ~(RO_BAR - 1)) + RO_BAR, 0, 127)) say("no notes in this bar");
        if (st.pick == PICK_ROW && !ro_choose(p, &st.sel, 0, RO_STEPS, st.pitch, st.pitch)) say("no notes on this pitch");
        if (st.pick == PICK_ALL && !ro_choose(p, &st.sel, 0, RO_STEPS, 0, 127)) say("no notes");
    }
    if (take(&t1_bars)) {                                 // shift + T1: everything let go
        st.corner = 0;
        if (st.sel.count) ro_let_all_go(&st.sel);
        else say("nothing chosen");
    }
    if (int b = take(&bar_moves)) {                       // shift + the arrows: a bar back or on
        st.step = ro_pick(st.step + b * RO_BAR, 0, RO_STEPS - GRIDS[st.grid]);
        st.follow = 0;
        follow();
        if (st.page == PAGE_AUTO) { st.lcur = st.step; lane_follow(h); }
    }
    if (st.grab) {                                        // held, any click puts it down
        int any = 0;
        for (int l = 0; l < 2; ++l)
            for (int k = 0; k < KNOBS; ++k) { any |= c[l][k]; c[l][k] = 0; }
        if (any) put_down(ms);
    }
    if (st.page == PAGE_ROLL) page_roll(h, ms, d, c);
    if (st.page == PAGE_SHAPE) page_shape(h, ms, d, c);
    if (st.page == PAGE_AUTO) page_auto(h, ms, d, c);
    if (st.page == PAGE_LOOP) page_loop(h, ms, d, c);
    if (st.page == PAGE_FILES) page_files(h, ms, d, c);
    if (own[h] && ticks != st.ticks_seen) { st.ticks_seen = ticks; st.ticked_at = ms; }
    else if (own[h] && ms - st.ticked_at > (u32)CLOCK_GONE_MS) { own[h] = OWN_OFF; running[h] = 0; rec_on = 0; }   // stop halts the clock: so does roll
    if (take(&rec_flips)) {
        rec_on = !rec_on;
        if (!rec_on) end_take(ms);
    }
    if (take(&click_flips)) {                             // shift + record: the click on or off
        click_on = !click_on;
        say(click_on ? "click on" : "click off");
    }
    if (take(&arms)) {                                    // REC on a stopped tape: a bar counted in, then recording on roll's own clock; in the count-in: off
        if (own[h]) { own[h] = OWN_OFF; rec_on = 0; }
        else {
            put_down(ms);
            own_pulses[h] = 0;
            st.ticked_at = ms;
            rec_on = 1;
            own[h] = OWN_COUNT;
        }
    }
    if (plays) {                                          // PLAY on a stopped tape: the loop on roll's own clock, from the top
        plays = 0;
        if (!own[h] && !ticking) {
            st.ticked_at = ms;
            own[h] = OWN_GO;
        }
    }
    if (stops) {                                          // STOP: roll's own clock stops, and a take with it
        stops = 0;
        own[h] = OWN_OFF;
        rec_on = 0;
        end_take(ms);
    }
    int li = take(&lifts), la = take(&lift_alls), dr = take(&drops), sp = take(&splits), jo = take(&joins), u = take(&undos), r = take(&redos);
    if (st.page != PAGE_ROLL && (li || la || dr || sp || jo)) { say("on the roll page"); li = la = dr = sp = jo = 0; }
    if (li || la || dr || sp || jo || u || r || q_head != q_tail) put_down(ms);
    if (li || la || dr || u || r) end_take(ms);
    if (li || la) {                                       // an empty bar lifts nothing, and what was lifted before stays
        int bar = la ? -1 : st.step / RO_BAR, any = 0;
        for (int i = 0; i < RO_NOTES; ++i) any |= p->note[i].len && (bar < 0 || p->note[i].start / RO_BAR == bar);
        if (!la && st.sel.count) {                        // the chosen notes, where there are some
            before(h);
            ro_lift_held(p, &st.sel, &m->clip);
            st.lifted = 3;
            did(h, DID_LIFT, ms);
        } else if (!any) say(la ? "nothing to lift" : "nothing in this bar");
        else {
            before(h);
            if (la) ro_copy_all(p, &m->clip);
            else ro_copy_bar(p, bar, &m->clip);
            ro_clear(p, bar);
            ro_let_all_go(&st.sel);
            st.lifted = la ? 2 : 1;
            did(h, DID_LIFT, ms);
        }
    }
    if (dr) {
        if (!st.lifted) say("nothing lifted");
        else {
            before(h);
            ro_let_all_go(&st.sel);
            int last = st.step;
            if (m->clip.loose && ro_paste_at(p, st.step, &m->clip, &last) < m->clip.count) { if (ro_count(p) == RO_NOTES) full(); else say("past the last bar"); }
            if (!m->clip.loose && ro_paste_bar(p, st.step / RO_BAR, &m->clip) < m->clip.count) full();
            if (!m->clip.whole) ro_reach(p, m->clip.loose ? last : (st.step / RO_BAR + 1) * RO_BAR);
            did(h, DID_DROP, ms);
        }
    }
    if (sp || jo) {
        before(h);
        if (sp && !ro_split(p, st.step, st.pitch)) say(ro_at(p, st.step, st.pitch) < 0 ? "no note here" : "at the note's start");
        if (!sp && !ro_join(p, st.step, st.pitch)) say(ro_at(p, st.step, st.pitch) < 0 ? "no note here" : "no next note");
        ro_let_gone_go(p, &st.sel);
        did(h, DID_SPLIT, ms);
    }
    int back = u || r;
    while (u-- > 0) if (ro_undo(&m->history[h], p)) touched(h, ms); else { say("nothing to undo"); break; }
    while (r-- > 0) if (ro_redo(&m->history[h], p)) touched(h, ms); else { say("nothing to redo"); break; }
    if (back) ro_let_gone_go(p, &st.sel);                 // what's chosen stays chosen, where it still is
    while (q_head != q_tail) {                            // keys step along by the note's length; keys together make a chord
        u32 a = queue_a[q_head & (QUEUE - 1)], b = queue_b[q_head & (QUEUE - 1)];
        q_head = q_head + 1;
        if ((a >> 2 & 1u) != h) continue;
        int what = (int)(a & 3u), k = (int)(a >> 3 & 31u), note = (int)(a >> 8 & 127u), vel = (int)(a >> 16 & 127u);
        if (what == KEY_REC_DOWN) { st.rec_at[k] = (int)b; st.rec_note[k] = note + 1; st.rec_vel[k] = vel; continue; }
        if (what == KEY_REC_UP) { if (st.rec_note[k]) record(h, k, (int)b, ms); continue; }
        if (st.page != PAGE_ROLL) continue;
        int chord = st.key_at && ms - st.key_at < (u32)CHORD_MS, at = chord ? st.key_step : st.step;
        st.pitch = note;
        before(h);
        if (ro_put(p, at, st.len, st.pitch, vel ? vel : st.vel, 0, st.gate) >= 0) ro_reach(p, at + st.len);
        else full();
        did(h, DID_KEY, ms);
        st.key_step = at;
        st.key_at = ms ? ms : 1;
        st.step = ro_pick(at + st.len, 0, RO_STEPS - GRIDS[st.grid]);
        st.follow = 0;
        follow();
    }
    if (st.take && !running[st.take_h]) end_take(ms);
    if (st.follow && running[h]) {                        // a page at a time, as the playhead leaves the view; the cursor goes along
        int at = play_unit(h);
        if (at < st.view || at >= st.view + shown()) {
            int was = st.view;
            st.view = ro_pick(at & ~(shown() - 1), 0, RO_STEPS - shown());
            st.step = ro_pick(st.step + st.view - was, st.view, st.view + shown() - GRIDS[st.grid]);
            follow();
        }
    }
    page_now = (u32)st.page;
}

// ---------------------------------------------------------------- the painting
static int note_name(char* out, int pitch) {
    int o = 0, n = pitch;
    while (n >= 12) { n -= 12; ++o; }
    return put_num(out, put(out, 0, NOTE_NAMES[n]), o - 1);
}

static int place(char* out, int unit) {                   // bar.beat.sixteenth
    int at = put_num(out, 0, unit / RO_BAR + 1);
    out[at++] = '.';
    at = put_num(out, at, (unit & 63) / 16 + 1);
    out[at++] = '.';
    return put_num(out, at, (unit & 15) / 4 + 1);
}

// A length as the simplest fraction of a bar in the grid's steps (1/16, 3/16), or bars and the rest (1+1/4).
static int length_text(char* out, int units) {
    int bars = units / RO_BAR, rest = units & 63, den = 64, at = 0;
    while (rest && !(rest & 1) && den > (64 >> st.grid)) { rest >>= 1; den >>= 1; }
    if (bars) at = put_num(out, 0, bars);
    if (!rest) return put(out, at, bars > 1 ? " bars" : " bar");
    if (bars) out[at++] = '+';
    at = put_num(out, at, rest);
    out[at++] = '/';
    return put_num(out, at, den);
}

static int gate_text(char* out, int units, int gate) {   // 3/16 40%
    int at = length_text(out, units);
    if (gate < RO_GATE) { out[at++] = ' '; at = put(out, at, PERCENT[gate]); }
    return at;
}

static void frame_box(void* c, int x, int y, int w, int h, unsigned col) {
    op1f_paint_box(c, x, y, w, 1, col);
    op1f_paint_box(c, x, y + h - 1, w, 1, col);
    op1f_paint_box(c, x, y, 1, h, col);
    op1f_paint_box(c, x + w - 1, y, 1, h, col);
}

static int text_w(void* c, const char* s) { return op1f_paint_text(c, -1000, -1000, s, BLACK, 1); }

// A word in the page row's right end, left of the last; answers where it begins. One that would cover the row is left out.
static int tag(void* c, int right, const char* s, unsigned col) {
    int tw = text_w(c, s);
    if (right - tw - 6 < st.row_end) return right;
    op1f_paint_box(c, right - tw - 6, 0, tw + 6, RULER - 1, BLACK);
    op1f_paint_text(c, right - tw - 3, 3, s, col, 1);
    return right - tw - 6;
}

// The ring of pages: T3, the names with this one grey, T4.
static void paint_row(void* c) {
    op1f_paint_box(c, 0, 0, PAGE_W, RULER, BLACK);
    op1f_paint_box(c, 3, 2, 15, 10, FAINT);
    op1f_paint_text(c, 4, 3, "T3", MID, 1);
    int x = 24;
    for (int k = 0; k < PAGES; ++k) {
        int w = text_w(c, PAGE_NAME[k]) + 10, on = k == st.page;
        if (on) { op1f_paint_box(c, x - 2, 1, w, 12, PAGE_ON); op1f_paint_box(c, x - 2, 12, w, 1, KNOB[2]); }
        op1f_paint_text(c, x + 3, 3, PAGE_NAME[k], on ? FLASH : MID, 1);
        x += w + 2;
    }
    op1f_paint_box(c, x + 2, 2, 15, 10, FAINT);
    op1f_paint_text(c, x + 3, 3, "T4", MID, 1);
    st.row_end = x + 22;
}

static void paint_tags(void* c, u32 h) {
    char t[24];
    int right = tag(c, PAGE_W, h ? "drum" : "synth", FLASH);
    if (st.name[h][0]) {
        int k = 0;
        while (st.name[h][k] && k < 20) { t[k] = st.name[h][k]; ++k; }
        t[k] = 0;
        if (k > 4 && is_mid(t)) t[k - 4] = 0;
        right = tag(c, right, t, MID);
    } else right = tag(c, right, "no file", MID);
    if (own[h] == (u32)OWN_COUNT) right = tag(c, right, "count-in", KNOB[3]);
    else if (running[h] && rec_on) right = tag(c, right, "rec", KNOB[3]);
    else if (own[h]) right = tag(c, right, "play", PLAY);
    if (print_arm || printing) right = tag(c, right, print_arm ? "print" : printing == 1u ? "printing" : "printed", KNOB[3]);
    if (st.follow) right = tag(c, right, "follow", PLAY);
    if (st.page == PAGE_ROLL) right = tag(c, right, PICK_NAME[st.pick], KNOB[3]);
    if (st.sel.count && st.sel_h == h) {
        if (st.grab) right = tag(c, right, "grab", FLASH);
        else { put(t, put_num(t, 0, st.sel.count), " chosen"); right = tag(c, right, t, CURSOR); }
    }
    if (st.lifted) tag(c, right, st.lifted == 2 ? "lifted all" : "lifted", CURSOR);
}

static void paint_said(void* c) {
    if (!st.said || st.ms - st.said_at >= (u32)SAY_MS) return;
    int tw = text_w(c, st.said);
    op1f_paint_box(c, PAGE_W - tw - 8, RULER, tw + 8, TOP - RULER, BLACK);
    op1f_paint_text(c, PAGE_W - tw - 4, RULER + 1, st.said, FLASH, 1);
}

static u32 band_only;                                     // painting only the band between the page row and the knobs
static void paint_knobs(void* c, const char* const* names, char v[KNOBS][24]) {
    if (band_only) return;
    op1f_paint_box(c, 0, KNOB_Y, PAGE_W, PAGE_H - KNOB_Y, BLACK);
    op1f_paint_box(c, 0, KNOB_Y, PAGE_W, 1, FAINT);
    for (int k = 0; k < KNOBS; ++k) {
        int x = 8 + k * 118;
        op1f_paint_box(c, x, KNOB_Y + 7, 7, 7, KNOB[k]);
        op1f_paint_text(c, x + 12, KNOB_Y + 6, names[k], MID, 1);
        op1f_paint_text(c, x + 12, KNOB_Y + 17, v[k], LINE, 2);
    }
}

static int sounding(u32 h, int pitch) {
    if (!running[h]) return 0;
    for (int k = 0; k < RO_SOUNDING; ++k)
        if (player[h].left[k] > 0 && player[h].pitch[k] == pitch) return 1;
    return 0;
}

static void paint_key(void* c, u32 h, int pitch, int y, int rh, int on) {
    op1f_paint_box(c, 0, y, KEYS_W, rh, BLACK);
    op1f_paint_box(c, 1, y + 1, black(pitch) ? KEYS_W - 8 : KEYS_W - 3, rh - 1, sounding(h, pitch) ? PASTEL[pclass(pitch)] : black(pitch) ? BLACK_KEY : WHITE_KEY);
    if (on) op1f_paint_box(c, KEYS_W - 2, y + 1, 1, rh - 1, KNOB[1]);
}

// A note in the grid. With `was` 0 or more (the playhead painted into this picture before), only a note that started or
// ended sounding since is painted.
static void paint_note(void* c, u32 h, int i, int view, int z, int rh, int played, int pos, int from, int loop, int was) {
    const RoPattern* p = &mem->pat[h];
    const RoNote* w = &p->note[i];
    if (!w->len) return;
    int r = st.low + ROWS - 1 - w->pitch;
    if (r < 0 || r >= ROWS) return;
    int x0 = KEYS_W + (((w->start - view) * UNIT_PX) >> z), full = (w->len * UNIT_PX) >> z, dur, vel;
    if (played) {                                         // how far from its start it sounds, in pixels (pulses x 7 / 6)
        int by = ro_when(p, w) - w->start * RO_UNIT, px = (((by < 0 ? -by : by) * UNIT_PX * 10923) >> 16) >> z;
        x0 += by < 0 ? -px : px;
    }
    if (x0 + full <= KEYS_W || x0 >= PAGE_W) return;
    ro_sound(p, w, &dur, &vel);
    int past = w->start < from || w->start >= loop, end = w->start + ro_pick((int)ro_udiv((u32)dur, RO_UNIT), 1, w->len);
    int now = running[h] && !past && pos >= w->start && pos < end;
    if (was >= 0 && now == (!past && was >= w->start && was < end)) return;
    int gated = ro_pick((int)ro_udiv((u32)(full * w->gate), RO_GATE), 1, full);
    int y = TOP + r * rh + 1, hh = rh - 1, xa = x0 < KEYS_W ? KEYS_W : x0, xb = x0 + full - 1 > PAGE_W ? PAGE_W : x0 + full - 1;
    if (xb - xa < 1) xb = xa + 1;
    unsigned col = past ? MID : now ? FLASH : PASTEL[pclass(w->pitch)];
    op1f_paint_box(c, xa, y, xb - xa, hh, past ? FAINT : DIM[pclass(w->pitch)]);
    int ga = xa, gb = x0 + gated - 1 > xb ? xb : x0 + gated - 1;
    if (gb - ga < 1) gb = ga + 1;
    int fill = ro_pick((hh * vel + 63) >> 7, 1, hh);
    op1f_paint_box(c, ga, y + hh - fill, gb - ga, fill, col);
    op1f_paint_box(c, ga, y, gb - ga, 1, col);
    if (st.sel_h == h && ro_held(&st.sel, i)) frame_box(c, xa - 1, y - 1, xb - xa + 2, hh + 2, st.grab ? FLASH : CURSOR);
}

// The playhead's x to the pixel, from the pulses (7 px a 64th at zoom 0); -1 left of the view.
static int play_x(u32 h, int view, int z) {
    int d = player[h].pos + (loop_from(h) - view) * RO_UNIT;
    return d < 0 ? -1 : KEYS_W + ((int)ro_udiv((u32)d * UNIT_PX, RO_UNIT) >> z);
}

// The loop's ends as lines across the grid, where they are in view.
static void paint_ends(void* c, int view, int z, int from, int loop, int rh) {
    int span = RO_BAR << z;
    if (from > view && from < view + span) op1f_paint_box(c, KEYS_W + (((from - view) * UNIT_PX) >> z), TOP, 1, ROWS * rh, KNOB[3]);
    if (loop > view && loop < view + span) op1f_paint_box(c, KEYS_W + (((loop - view) * UNIT_PX) >> z), TOP, 1, ROWS * rh, KNOB[3]);
}

// The playhead, keeping what lies under it, so that while playing a frame moves only it.
enum { HEAD_H = 160, AUTO_HEAD_H = 154 };
static unsigned short under[2][HEAD_H];
static int under_x[2], under_y[2], under_h[2], kept[2];
static u32 pic_now;
static void paint_playhead(void* c, u32 h, int view, int z, int y, int hh) {
    int x = play_x(h, view, z);
    kept[pic_now] = 0;
    if (!running[h] || x < KEYS_W || x >= PAGE_W) return;
    kept[pic_now] = op1f_paint_copy(c, x, y, 1, hh, under[pic_now], 1);
    under_x[pic_now] = x; under_y[pic_now] = y; under_h[pic_now] = hh;
    op1f_paint_box(c, x, y, 1, hh, PLAY);
}

// The grid over the view: `rh` px a row, notes at their gates (`played`: where they sound, swing and all), the
// playhead and the loop's end. `cursor` draws the pitch row ochre and the cursor's column blue.
static void paint_grid(void* c, u32 h, int view, int z, int rh, int played, int cursor) {
    RoPattern* p = &mem->pat[h];
    int span = RO_BAR << z, from = loop_from(h), loop = from + ro_bars(p) * RO_BAR, bottom = TOP + ROWS * rh, pos = play_unit(h);
    char t[8];
    op1f_paint_box(c, 0, RULER, PAGE_W, TOP - RULER, BLACK);
    for (int r = 0; r < ROWS; ++r) {
        int pitch = st.low + ROWS - 1 - r, y = TOP + r * rh, oct = 0, n = pitch;
        if (pitch > PITCH_HIGH) { op1f_paint_box(c, 0, y, PAGE_W, rh, BLACK); continue; }
        while (n >= 12) { n -= 12; ++oct; }
        int on = cursor && pitch == st.pitch;
        op1f_paint_box(c, KEYS_W, y, PAGE_W - KEYS_W, rh, on ? ROW_ON : black(pitch) ? LANE_DARK : (oct & 1) ? LANE_A : LANE_B);
        if (loop < view + span) {
            int lx = KEYS_W + (((loop > view ? loop - view : 0) * UNIT_PX) >> z);
            op1f_paint_box(c, lx, y, PAGE_W - lx, rh, on ? LANE_DARK : BLACK);
        }
        if (from > view) {
            int lx = KEYS_W + (((from < view + span ? from - view : span) * UNIT_PX) >> z);
            op1f_paint_box(c, KEYS_W, y, lx - KEYS_W, rh, on ? LANE_DARK : BLACK);
        }
        paint_key(c, h, pitch, y, rh, on);
    }
    if (cursor && st.step >= view && st.step < view + span)
        op1f_paint_box(c, KEYS_W + (((st.step - view) * UNIT_PX) >> z), TOP, ro_pick((GRIDS[st.grid] * UNIT_PX) >> z, 1, 64), ROWS * rh, HILITE);
    int line = GRIDS[st.grid];
    while (((line * UNIT_PX) >> z) < 4) line <<= 1;       // zoomed out, lines closer than 4 px are left out
    for (int u = 0; u <= span; u += line) {
        int s = view + u;
        op1f_paint_box(c, KEYS_W + ((u * UNIT_PX) >> z), TOP, 1, ROWS * rh, (s & 63) == 0 ? BAR_LINE : (s & 15) == 0 ? BEAT_LINE : STEP_LINE);
    }
    for (int u = 0; u < span; u += 16) {
        int s = view + u, x = KEYS_W + ((u * UNIT_PX) >> z);
        if ((s & 63) == 0) { put_num(t, 0, s / RO_BAR + 1); op1f_paint_box(c, x, RULER, 1, TOP - RULER - 1, CURSOR); op1f_paint_text(c, x + 2, RULER + 1, t, CURSOR, 1); }
        else if (z < 3) op1f_paint_box(c, x, TOP - 4, 1, 3, MID);
    }
    for (int r = 0; r < ROWS && rh > 4; ++r) {
        int pitch = st.low + ROWS - 1 - r;
        if (pitch <= PITCH_HIGH && pclass(pitch) == 0) { note_name(t, pitch); op1f_paint_text(c, 2, TOP + r * rh - 1, t, INK, 1); }
    }
    if (!played && rh > 4)                                // the lanes, faint along the bottom
        for (int l = 0; l < RO_LANES; ++l)
            for (int u = 0; u < span; u += RO_POINT) {
                int v = ro_point(p, l, (view + u) / RO_POINT);
                if (v < 0) continue;
                op1f_paint_box(c, KEYS_W + ((u * UNIT_PX) >> z), bottom - 1 - ((v * 16) >> 2), ro_pick(((RO_POINT * UNIT_PX) >> z) - 1, 1, 64), 1, l ? VEL_SHADE : GATE_SHADE);
            }
    for (int i = 0; i < RO_NOTES; ++i) paint_note(c, h, i, view, z, rh, played, pos, from, loop, -1);
    if (rh == ROW_H) paint_playhead(c, h, view, z, TOP, ROWS * ROW_H);
    paint_ends(c, view, z, from, loop, rh);
}

// The strip of 16 bars along the bottom, moving with the view; arrows say there's more either side.
static unsigned short strip_under[2][MAP_H + 4];
static int strip_x[2], strip_kept[2];
static void paint_strip_head(void* c, u32 h) {
    int pos = play_unit(h), at = st.map_at, x = MAP_X + (((pos - at) * 111) >> 8);
    strip_kept[pic_now] = 0;
    if (!running[h] || pos < at || pos >= at + MAP_BARS * RO_BAR) return;
    strip_kept[pic_now] = op1f_paint_copy(c, x, MAP_Y - 2, 1, MAP_H + 4, strip_under[pic_now], 1);
    strip_x[pic_now] = x;
    op1f_paint_box(c, x, MAP_Y - 2, 1, MAP_H + 4, PLAY);
}

static void paint_strip(void* c, u32 h, int view, int span) {
    RoPattern* p = &mem->pat[h];
    int from = loop_from(h), loop = from + ro_bars(p) * RO_BAR, w = MAP_BARS * RO_BAR, end = loop, at = st.map_at;
    op1f_paint_box(c, 0, MAP_Y - 3, PAGE_W, MAP_H + 6, BLACK);
    for (int b = 0; b < MAP_BARS; ++b) {
        int x = MAP_X + (((b * RO_BAR) * 111) >> 8);
        op1f_paint_box(c, x + 1, MAP_Y, ((RO_BAR * 111) >> 8) - 2, MAP_H, at + b * RO_BAR >= from && at + b * RO_BAR < loop ? FAINT : FAINTER);
    }
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* n = &p->note[i];
        if (!n->len) continue;
        if (n->start + n->len > end) end = n->start + n->len;
        if (n->start >= at && n->start < at + w) op1f_paint_box(c, MAP_X + (((n->start - at) * 111) >> 8), MAP_Y + 1, 2, MAP_H - 2, PASTEL[pclass(n->pitch)]);
    }
    int vx = MAP_X + ((((view > at ? view : at) - at) * 111) >> 8), vw = ((span * 111) >> 8);
    if (vx + vw > MAP_X + ((w * 111) >> 8)) vw = MAP_X + ((w * 111) >> 8) - vx;
    if (vw > 2) frame_box(c, vx, MAP_Y - 2, vw, MAP_H + 4, CURSOR);
    paint_strip_head(c, h);
    if (at > 0) op1f_paint_text(c, 6, MAP_Y - 1, "<", LINE, 1);
    if (end > at + w) op1f_paint_text(c, PAGE_W - 12, MAP_Y - 1, ">", LINE, 1);
}

// Help held: a column a knob over the knob strip (turn, click, shift, shift click), the keys along the top.
struct Help { const char* knob[KNOBS][4]; const char* keys[8][2]; const char* note; };
static const Help HELP[PAGES] = {
    {{{"bars", "double", "start", 0}, {"quantize", "snap all", 0, 0}, {"swing", 0, 0, 0}, {"swing grid", "print once", 0, 0}}, {{"T2", "undo"}, {"REC", "record"}}, "the notes where they sound"},
    {{{"time", "add / remove", "scroll", "to playhead"}, {"pitch", "next note", "zoom", "note before"}, {"length", "follow", "grid", 0}, {"velocity", "what T1 picks", "gate", 0}},
     {{"T1", "choose"}, {"hold T1", "knobs move them"}, {"shift T1", "let all go"}, {"T2", "undo"}, {"lift drop cut", "bar or chosen"}, {"shift key", "step a note in"}, {"REC", "record"}},
     "hold T1 + a knob: move or change the chosen notes"},
    {{{"preset", "split, put it on", "split size", 0}, {"every gate", 0, 0, 0}, {"gate ramp", "full gates", "ramp curve", 0}, {"velocity ramp", "even out", 0, "vary"}}, {{"T1", "choose on roll"}, {"T2", "undo"}, {"REC", "record"}}, "works on the notes T1 chose"},
    {{{"along the loop", 0, "draw as it goes", 0}, {"the lane", 0, 0, 0}, {"the point", "clear it", 0, "clear the lane"}, {"ramp to it", 0, 0, 0}}, {{"T2", "undo"}, {"REC", "record"}}, "the lanes scale what plays; notes stay"},
    {{{"open new copy del", 0, 0, 0}, {"the file", 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, {}, "the open file saves itself as you edit"},
};

static void paint_help(void* c) {
    static const char* const COMMON[2][2] = {{"T3 T4", "page"}, {"PLAY STOP", "roll's own clock"}};
    static const char* const HAND[4] = {0, "click", "shift", "shift click"};
    const Help* h = &HELP[st.page];
    op1f_paint_box(c, 0, 0, PAGE_W, KNOB_Y, BLACK);
    int x = 6, y = 2;
    for (int i = 0; i < 10; ++i) {                        // the keys, as caps along the top, two rows
        const char* const* k = i < 8 ? h->keys[i] : COMMON[i - 8];
        if (!k[0]) continue;
        int kw = text_w(c, k[0]) + 6;
        if (x + kw + text_w(c, k[1]) + 14 > PAGE_W) { if (y > 2) break; x = 6; y = 15; }
        op1f_paint_box(c, x, y, kw, 11, FAINT);
        op1f_paint_text(c, x + 3, y + 2, k[0], LINE, 1);
        x += kw + 4;
        x += op1f_paint_text(c, x, y + 2, k[1], MID, 1) + 10;
    }
    op1f_paint_box(c, 0, 29, PAGE_W, 1, FAINT);
    for (int k = 0; k < KNOBS; ++k) {
        int x0 = 8 + k * 118, y = 64;
        const char* t[4] = {h->knob[k][0], h->knob[k][1], h->knob[k][2], h->knob[k][3]};
        static const char* const ACT[TABS] = {"open it", "make a new file", "copy it, open that", "delete it (asks)"};
        if (st.page == PAGE_FILES && k == 1) t[1] = ACT[st.tab];   // ochre's click: what the tab shown does
        if (!t[0] && !t[1]) continue;
        op1f_paint_box(c, x0, 36, 104, 2, KNOB[k]);
        op1f_paint_text(c, x0, 45, t[0] ? t[0] : "-", t[0] ? LINE : MID, 1);
        for (int i = 1; i < 4; ++i) {
            if (!t[i]) continue;
            op1f_paint_text(c, x0, y, HAND[i], MID, 1);
            op1f_paint_text(c, x0, y + 10, t[i], WHITE_KEY, 1);
            y += 24;
        }
        for (int y2 = 158; y2 < 176; y2 += 4) op1f_paint_box(c, x0 + 3, y2, 1, 2, KNOB[k]);   // down to its knob
    }
    op1f_paint_text(c, 6, 145, h->note, MID, 1);
}

// The cursor's note and the box's frame, over the grid.
static void paint_marks(void* c, u32 h) {
    RoPattern* p = &mem->pat[h];
    int span = shown(), z = st.zoom, under = ro_at(p, st.step, st.pitch);
    if (st.step >= st.view && st.step < st.view + span) {   // the note under the cursor from end to end, or the one a click adds
        const RoNote* w = under >= 0 ? &p->note[under] : 0;
        int from = w ? w->start : st.step, to = from + (w ? w->len : st.len);
        if (from < st.view) from = st.view;
        int cx = KEYS_W + (((from - st.view) * UNIT_PX) >> z), cw = ro_pick(((to - from) * UNIT_PX) >> z, 2, PAGE_W);
        if (cx + cw > PAGE_W) cw = PAGE_W - cx;
        frame_box(c, cx, TOP + (st.low + ROWS - 1 - st.pitch) * ROW_H, cw, ROW_H + 1, CURSOR);
    }
    if (st.corner) {                                      // box: from its first corner to the cursor
        int a = st.corner_step < st.step ? st.corner_step : st.step, b = (st.corner_step < st.step ? st.step : st.corner_step) + GRIDS[st.grid];
        int hi = st.corner_pitch < st.pitch ? st.pitch : st.corner_pitch, lo = st.corner_pitch < st.pitch ? st.corner_pitch : st.pitch;
        int xa = KEYS_W + ((((a > st.view ? a : st.view) - st.view) * UNIT_PX) >> z), xb = KEYS_W + ((((b < st.view + span ? b : st.view + span) - st.view) * UNIT_PX) >> z);
        int ya = TOP + ro_pick(st.low + ROWS - 1 - hi, 0, ROWS) * ROW_H, yb = TOP + ro_pick(st.low + ROWS - lo, 0, ROWS) * ROW_H;
        if (xb > xa && yb > ya) frame_box(c, xa, ya, xb - xa + 1, yb - ya + 1, CURSOR);
    }
}

// While playing on a held roll page with nothing else changed: the playhead moves, the notes that started or ended
// sounding and the keys are painted again, and the rest of the picture stays.
// The loop page's view: up to 8 bars across, from the view's bar past that.
static void loop_view(u32 h, int* view, int* z) {
    int bars = ro_bars(&mem->pat[h]), from = loop_from(h);
    *z = 0;
    while (*z < 3 && (1 << *z) < bars) ++*z;
    *view = bars <= 8 ? from : ro_pick(st.view & ~(RO_BAR - 1), from, from + bars * RO_BAR - (RO_BAR << *z));
}

// How the page shown draws its grid, and where its playhead runs (on auto, down through the lanes too).
static void grid_of(u32 h, int* view, int* z, int* rh, int* played, int* y, int* hh) {
    *view = st.view; *z = st.zoom; *rh = ROW_H; *played = 0; *y = TOP; *hh = ROWS * ROW_H;
    if (st.page == PAGE_LOOP) { loop_view(h, view, z); *played = 1; }
    if (st.page == PAGE_AUTO) { *rh = 3; *hh = AUTO_HEAD_H; }
}

static void paint_moved(void* c, u32 h, int was) {
    RoPattern* p = &mem->pat[h];
    int view, z, rh, played, y, hh;
    grid_of(h, &view, &z, &rh, &played, &y, &hh);
    int from = loop_from(h), loop = from + ro_bars(p) * RO_BAR, pos = play_unit(h), span = RO_BAR << z, roll = st.page == PAGE_ROLL;
    if (kept[pic_now]) op1f_paint_block(c, under_x[pic_now], under_y[pic_now], 1, under_h[pic_now], under[pic_now], 1, -1);
    for (int i = 0; i < RO_NOTES; ++i) paint_note(c, h, i, view, z, rh, played, pos, from, loop, was);
    for (int r = 0; r < ROWS; ++r) {
        int pitch = st.low + ROWS - 1 - r;
        if (pitch <= PITCH_HIGH) paint_key(c, h, pitch, TOP + r * rh, rh, roll && pitch == st.pitch);
    }
    if (roll) paint_marks(c, h);
    paint_ends(c, view, z, from, loop, rh);
    if (st.page != PAGE_AUTO) {
        if (strip_kept[pic_now]) op1f_paint_block(c, strip_x[pic_now], MAP_Y - 2, 1, MAP_H + 4, strip_under[pic_now], 1, -1);
        paint_strip_head(c, h);
    }
    paint_playhead(c, h, view, z, y, hh);
}

static void paint_roll(void* c, u32 h) {
    RoPattern* p = &mem->pat[h];
    paint_grid(c, h, st.view, st.zoom, ROW_H, 0, 1);
    paint_marks(c, h);
    int span = shown(), under = ro_at(p, st.step, st.pitch);
    if (own[h] == (u32)OWN_COUNT) {                       // the count-in: 4, 3, 2, 1 (pulses / 96, without a division)
        char n[2] = {(char)('4' - ((own_pulses[h] * 683) >> 16)), 0};
        op1f_paint_text(c, (PAGE_W >> 1) - 15, TOP + 40, n, FLASH, 8);
    }
    paint_strip(c, h, st.view, span);
    int one = -1;                                         // grabbing, a chosen note's: the cursor's, or the first
    if (st.sel.count && st.sel_h == h && (st.grab || t1_down)) {
        if (under >= 0 && ro_held(&st.sel, under)) one = under;
        for (int i = 0; i < RO_NOTES && one < 0; ++i)
            if (p->note[i].len && ro_held(&st.sel, i)) one = i;
    }
    static const char* const NAMES[2][KNOBS] = {{"time", "pitch", "length", "velocity"}, {"scroll", "zoom", "grid", "gate"}};
    char v[KNOBS][24];
    int len = one >= 0 ? p->note[one].len : st.len, gate = one >= 0 ? p->note[one].gate : st.gate;
    if (!st.shift) {
        place(v[0], st.step);
        note_name(v[1], st.pitch);
        gate_text(v[2], len, gate);
        put_num(v[3], 0, one >= 0 ? p->note[one].vel : st.vel);
    } else {
        put_num(v[0], put(v[0], 0, "bar "), st.view / RO_BAR + 1);
        put(v[1], put_num(v[1], 0, 1 << st.zoom), st.zoom ? " bars" : " bar");
        put(v[2], 0, GRID_NAME[st.grid]);
        put(v[3], 0, PERCENT[gate]);
    }
    paint_knobs(c, NAMES[st.shift], v);
}

static void shape_one(int shape, int k, int n, int start, int* gate, int* vel) { ro_shape_one(shape, k, n, start, st.curve, gate, vel); }

// Shape: the presets as cards across the top, each with what it does to eight even notes; below, each chosen note a
// block as tall as its velocity and filled as far as its gate, and blue outlines what a blue click gives.
static void paint_shape(void* c, u32 h) {
    RoPattern* p = &mem->pat[h];
    op1f_paint_box(c, 0, RULER, PAGE_W, KNOB_Y - RULER, BLACK);
    for (int s = 0; s < RO_SHAPES; ++s) {                // each card: eight even notes shaped, or a note 32 steps long built
        int x = 6 + s * 59, on = s == st.preset, m = s == RO_BUILD ? ro_build_count(32) : 8;
        op1f_paint_box(c, x, 17, 56, 44, on ? HILITE : FAINTER);
        if (on) op1f_paint_box(c, x, 59, 56, 2, KNOB[0]);
        for (int k = 0, at = 0; k < m; ++k) {
            int gate = RO_GATE, vel = 100, len = s == RO_BUILD ? ro_build_piece(32, at) : 4;
            while (!len) len = ro_build_piece(32, ++at);
            shape_one(s, k, m, k * 16, &gate, &vel);
            int vh = ro_pick((vel * 24) >> 7, 1, 24), w = ro_pick((int)ro_udiv((u32)(len * 3 * gate >> 1), RO_GATE) - 1, 1, 5);
            op1f_paint_box(c, x + 4 + ((at * 3) >> 1), 20 + 24 - vh, w, vh, on ? CURSOR : LANE_OFF);
            at += len;
        }
        op1f_paint_text(c, x + 4, 48, SHAPE_NAME[s], on ? FLASH : MID, 1);
    }
    int n = chosen(h);
    char t[96], v[KNOBS][24];
    char blue_name[24];
    put(blue_name, put(blue_name, 0, "shape split "), st.split < GRIDS_N ? GRID_NAME[st.split] : "none");
    const char* const NAMES[KNOBS] = {blue_name, "gate", st.curve ? st.curve < 0 ? "gate ramp in" : "gate ramp out" : "gate ramp", "vel ramp"};
    put(v[0], 0, SHAPE_NAME[st.preset]);
    if (!n) {
        op1f_paint_text(c, 12, 100, "choose notes first (T1 on the roll)", MID, 1);
        put(v[1], 0, "-"); put(v[2], 0, "-"); put(v[3], 0, "-");
        paint_knobs(c, NAMES, v);
        return;
    }
    int build = st.preset == RO_BUILD, step = st.split < GRIDS_N ? GRIDS[st.split] : RO_STEPS, m = 0, sum = 0;   // what a blue click makes: the notes split onto the grid (or built), in time order
    for (int k = 0; k < n; ++k) {
        int len = p->note[mem->keys[k]].len;
        m += build ? ro_build_count(len) : len > step ? (int)ro_udiv((u32)(len + step - 1), (u32)step) : 1;
    }
    int split = ro_count(p) - n + m <= RO_NOTES;
    int at = put(t, put_num(t, 0, n), " chosen");
    if (m > n) at = split ? put_num(t, put(t, at, build ? ", built to " : ", split to "), m) : put(t, at, build ? ", too many to build" : ", too many to split");
    if (!split) { step = RO_STEPS; m = n; build = 0; }
    at = put(t, put(t, at, ": "), SHAPE_WHAT[st.preset]);
    if (st.curve) put(t, at, st.curve < 0 ? ", eased in" : ", eased out");
    op1f_paint_text(c, 8, 66, t, MID, 1);
    ro_u32* piece = mem->room;                            // each piece: its start, and which chosen note it is of
    for (int k = 0, q = 0; k < n; ++k) {
        const RoNote* note = &p->note[mem->keys[k]];
        sum += note->gate;
        if (!build)
            for (int j = 0; j < note->len; j += step) piece[q++] = (ro_u32)(note->start + j) << 10 | (ro_u32)k;
        for (int r = 0; build && r < 4; ++r)
            for (int j = 0; j < 1 << r; ++j) {
                int a = ro_build_edge(note->len, r, j);
                if (ro_build_edge(note->len, r, j + 1) > a) piece[q++] = (ro_u32)(note->start + a) << 10 | (ro_u32)k;
            }
    }
    piece = ro_sort(piece, mem->room + RO_NOTES, m);
    int slot = (int)ro_udiv(464u, (u32)m), w = ro_pick(slot - 3, 1, 40);
    for (int q = 0; q < m; ++q) {
        const RoNote* note = &p->note[mem->keys[piece[q] & 1023u]];
        int start = (int)(piece[q] >> 10), len = build ? ro_build_piece(note->len, start - note->start)
                                                       : note->start + note->len - start < step ? note->start + note->len - start : step;
        int x = 8 + (slot > 0 ? q * slot : (int)ro_udiv((u32)(q * 464), (u32)m)), hh = ro_pick((note->vel * 92) >> 7, 1, 92);
        int sounds = (int)ro_udiv((u32)(note->len * note->gate), RO_GATE) - (start - note->start);   // 64ths of this piece the note sounds as it is
        op1f_paint_box(c, x, 170 - hh, w, hh, DIM[pclass(note->pitch)]);
        if (sounds > 0) op1f_paint_box(c, x, 170 - hh, ro_pick((int)ro_udiv((u32)(w * sounds), (u32)len), 1, w), hh, PASTEL[pclass(note->pitch)]);
        int gate = note->gate, vel = note->vel;
        shape_one(st.preset, q, m, start, &gate, &vel);
        if (len == note->len && gate == note->gate && vel == note->vel) continue;
        int ph = ro_pick((vel * 92) >> 7, 1, 92);
        frame_box(c, x, 170 - ph, ro_pick((int)ro_udiv((u32)(w * gate), RO_GATE), 2, w), ph, CURSOR);
    }
    const RoNote* first = &p->note[mem->keys[0]];
    const RoNote* last = &p->note[mem->keys[n - 1]];
    put(v[1], 0, PERCENT[ro_pick((int)ro_udiv((u32)sum + ((u32)n >> 1), (u32)n), 1, RO_GATE)]);
    at = put(v[2], 0, PERCENT[first->gate]);
    at = put(v[2], at, ">");
    put(v[2], at, PERCENT[last->gate]);
    at = put_num(v[3], 0, first->vel);
    at = put(v[3], at, ">");
    put_num(v[3], at, last->vel);
    paint_knobs(c, NAMES, v);
}

// Auto: the notes small on top, the gate and velocity lanes under them, ochre's lane marked, the point at the cursor grey.
static void paint_auto(void* c, u32 h) {
    RoPattern* p = &mem->pat[h];
    paint_grid(c, h, st.view, st.zoom, 3, 0, 0);
    int span = shown(), z = st.zoom, y0[RO_LANES] = {TOP + 75, TOP + 116};
    op1f_paint_box(c, 0, TOP + 72, PAGE_W, KNOB_Y - TOP - 72, BLACK);
    for (int l = 0; l < RO_LANES; ++l) {
        int on = l == st.lane, y = y0[l], hh = 38;
        op1f_paint_box(c, KEYS_W, y, PAGE_W - KEYS_W, hh, on ? LANE_ON : FAINTER);
        const char* name = l ? "vel" : "gate";                // a letter a line, down the keys' column
        for (int k = 0; name[k]; ++k) { char ch[2] = {name[k], 0}; op1f_paint_text(c, 9, y + 2 + k * 9, ch, on ? FLASH : MID, 1); }
        if (on) op1f_paint_box(c, 0, y, 2, hh, KNOB[1]);
        for (int u = 0; u < span; u += RO_POINT) {
            int i = (st.view + u) / RO_POINT, v = ro_point(p, l, i), x = KEYS_W + ((u * UNIT_PX) >> z), w = ro_pick(((RO_POINT * UNIT_PX) >> z) - 1, 1, 64);
            if (v < 0) { op1f_paint_box(c, x, y + 1, w, 1, BAR_LINE); continue; }
            int ph = (int)ro_udiv((u32)(v * (hh - 2)), RO_GATE);
            op1f_paint_box(c, x, y + hh - ph, w, ph, on && st.view + u == st.lcur ? KNOB[2] : on ? MID : LANE_OFF);
        }
        if (on && st.lcur >= st.view && st.lcur < st.view + span)
            frame_box(c, KEYS_W + (((st.lcur - st.view) * UNIT_PX) >> z) - 1, y, ro_pick(((RO_POINT * UNIT_PX) >> z) + 1, 3, 64), hh, CURSOR);
    }
    paint_playhead(c, h, st.view, z, TOP, AUTO_HEAD_H);
    static const char* const NAMES[KNOBS] = {"at", "lane", "point", "ramp from"};
    char v[KNOBS][24];
    int i = st.lcur / RO_POINT, pv = ro_point(p, st.lane, i), last = -1;
    for (int j = i - 1; j >= 0 && last < 0; --j) last = ro_point(p, st.lane, j);
    place(v[0], st.lcur);
    put(v[1], 0, st.lane ? "velocity" : "gate");
    put(v[2], 0, pv < 0 ? "none" : PERCENT[pv]);
    put(v[3], 0, last < 0 ? "-" : PERCENT[last]);
    paint_knobs(c, NAMES, v);
}

// Loop: the notes where they sound, up to 8 bars, so they move as quantize and swing change.
static void paint_loop(void* c, u32 h) {
    RoPattern* p = &mem->pat[h];
    int bars = ro_bars(p), first = ro_first(p), z, view;
    loop_view(h, &view, &z);
    int span = RO_BAR << z;
    paint_grid(c, h, view, z, ROW_H, 1, 0);
    paint_strip(c, h, view, span);
    static const char* const NAMES[KNOBS] = {"bars", "quantize", "swing", "swing on"};
    static const char* const QUANTIZE[RO_LOOSE_MOST + 1] = {"100%", "88%", "75%", "63%", "50%", "38%", "25%", "13%", "0%"};
    static const char* const SWING[RO_SWING_MOST + 1] = {"50%", "52%", "54%", "56%", "58%", "60%", "63%", "65%", "67%", "69%", "71%", "73%", "75%"};
    char v[KNOBS][24];
    int at = put_num(v[0], 0, bars);
    if (first) put_num(v[0], put(v[0], at, " from "), first + 1);
    put(v[1], 0, QUANTIZE[ro_pick(p->loose, 0, RO_LOOSE_MOST)]);
    put(v[2], 0, SWING[ro_pick(p->swing, 0, RO_SWING_MOST)]);
    put(v[3], 0, p->swing_grid ? "1/8" : "1/16");
    paint_knobs(c, NAMES, v);
    if (print_arm) { op1f_paint_box(c, 300, KNOB_Y - 10, 180, 9, BLACK); op1f_paint_text(c, 304, KNOB_Y - 10, "print: once from the next start", KNOB[3], 1); }
}

// A pattern drawn small: its bars across the box, its notes between the lowest and highest pitch, at their gates.
static void paint_look(void* c, const RoPattern* p, int x, int y, int w, int hi) {
    op1f_paint_box(c, x, y, w, hi, FAINTER);
    int span = (ro_first(p) + ro_bars(p)) * RO_BAR, low = 127, high = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* n = &p->note[i];
        if (!n->len || n->start >= span) continue;
        if (n->pitch < low) low = n->pitch;
        if (n->pitch > high) high = n->pitch;
    }
    if (high < low) { op1f_paint_text(c, x + 8, y + 8, "empty", MID, 1); return; }
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* n = &p->note[i];
        if (!n->len || n->start >= span) continue;
        int nx = x + (int)ro_udiv((u32)(n->start * w), (u32)span), nw = (int)ro_udiv((u32)(n->len * w * n->gate), (u32)(span * RO_GATE));
        if (nx + nw > x + w) nw = x + w - nx;
        int ny = y + hi - 5 - (int)ro_udiv((u32)((n->pitch - low) * (hi - 8)), (u32)(high - low + 1));
        op1f_paint_box(c, nx, ny, nw > 2 ? nw - 1 : 1, 3, PASTEL[pclass(n->pitch)]);
    }
}

// Files: blue's tabs across the top, ochre's list under them (the open file marked), what the row holds on the
// right, and the ochre click's action at the bottom.
static void paint_files(void* c, u32 h) {
    static const char* const TAB_NAME[TABS] = {"open", "new", "copy", "delete"};
    char t[64];
    op1f_paint_box(c, 0, RULER, PAGE_W, PAGE_H - RULER, BLACK);
    for (int k = 0; k < TABS; ++k) {
        int x = 4 + k * 92, on = k == st.tab;
        op1f_paint_box(c, x, 18, 88, 18, on ? HILITE : FAINTER);
        if (on) op1f_paint_box(c, x, 34, 88, 2, KNOB[0]);
        op1f_paint_text(c, x + 6, 20, TAB_NAME[k], on ? FLASH : MID, 2);
    }
    int rows = file_rows(), first = ro_pick(st.file - 5, 0, rows > 7 ? rows - 7 : 0);
    if (!rows) op1f_paint_text(c, 14, 44, "no .mid files", MID, 2);
    for (int i = 0; i < 7 && first + i < rows; ++i) {
        int r = first + i, y = 44 + i * 18, open = 0;
        char n[NAME_ROOM];
        if (st.tab == TAB_NEW) { int k = put(t, put(t, 0, "+ "), next_free(h, n) ? n : "no room"); if (is_mid(t)) t[k - 4] = 0; }
        else {
            const char* n = st.name_at[r];
            open = same(n, st.name[h]);
            int len = 0, k = 0;
            while (n[len]) ++len;
            len -= 4;
            while (k < len && k < 17) { t[k] = n[k]; ++k; }
            t[k] = 0;
        }
        if (r == st.file) { op1f_paint_box(c, 8, y - 2, 232, 18, ROW_ON); op1f_paint_box(c, 8, y - 2, 2, 18, KNOB[1]); }
        op1f_paint_text(c, 14, y, t, r == st.file ? FLASH : open ? CURSOR : LINE, 2);
        if (open) op1f_paint_text(c, 212, y + 4, "open", CURSOR, 1);
    }
    op1f_paint_box(c, 246, 42, 1, 130, FAINT);
    int f = row_file();
    if (st.tab == TAB_NEW) op1f_paint_text(c, 256, 46, "an empty pattern, opened", LINE, 1);
    else if (f >= 0 && st.looks >= 0) {
        paint_look(c, &mem->look, 256, 44, 216, 80);
        int n = st.looks, bars = ro_pick(mem->look.bars, 1, RO_BARS_MOST);
        int at = put(t, put_num(t, 0, n), n == 1 ? " note, " : " notes, ");
        put(t, put_num(t, at, bars), bars == 1 ? " bar" : " bars");
        op1f_paint_text(c, 256, 132, t, LINE, 1);
        if (ro_lane_used(&mem->look, 0) || ro_lane_used(&mem->look, 1)) op1f_paint_text(c, 256, 144, "with lanes", MID, 1);
    } else if (f >= 0) op1f_paint_text(c, 256, 46, st.looks < -5 ? "" : MID_WRONG[-st.looks - 1], MID, 1);
    static const char* const ACT[TABS] = {"open", "new pattern", "copy and open", "delete"};
    const char* act = st.tab == TAB_NEW ? ACT[TAB_NEW] : f < 0 ? 0 : st.tab == TAB_OPEN && same(st.name_at[f], st.name[h]) ? 0 : ACT[st.tab];
    if (act) {
        op1f_paint_box(c, 8, 196, 10, 10, KNOB[1]);
        op1f_paint_text(c, 24, 192, act, LINE, 2);
    }
    if (st.ask && f >= 0) {                               // delete: no or yes on ochre
        op1f_paint_box(c, 120, 64, 240, 80, BLACK);
        frame_box(c, 120, 64, 240, 80, KNOB[3]);
        int at = put(t, 0, "delete "), k = 0;
        const char* n = st.name_at[f];
        while (n[k] && k < 28) t[at++] = n[k++];
        put(t, at, "?");
        op1f_paint_text(c, 132, 72, t, LINE, 1);
        for (int i = 0; i < 2; ++i) {
            int y = 90 + i * 20, on = i == st.ask_yes;
            if (on) { op1f_paint_box(c, 132, y - 2, 80, 18, ROW_ON); op1f_paint_box(c, 132, y - 2, 2, 18, KNOB[1]); }
            op1f_paint_text(c, 138, y, i ? "yes" : "no", on ? FLASH : LINE, 2);
        }
    }
}

static void paint(void* c, u32 h) {
    paint_row(c);
    if (st.page == PAGE_ROLL) paint_roll(c, h);
    if (st.page == PAGE_SHAPE) paint_shape(c, h);
    if (st.page == PAGE_AUTO) paint_auto(c, h);
    if (st.page == PAGE_LOOP) paint_loop(c, h);
    if (st.page == PAGE_FILES) paint_files(c, h);
    paint_tags(c, h);
    paint_said(c);
    if (help_held) paint_help(c);
}

// What the page shows but the playhead, as one word: the page's state but its clocks, what plays, and the pattern. A
// held picture whose word and playhead are the ones painted into it two frames before is left as it is; when only the
// playhead moved, only the band between the page row and the knobs is painted again (the text is the costly part).
static u32 painted[2], played[2];                         // the look word and playhead painted into each of the display's two pictures
static u32 look_word(u32 h) {
    u32 keep[6] = {st.ms, st.said_at, st.key_at, st.ticks_seen, st.ticked_at, st.dirty_at[0]}, keep1 = st.dirty_at[1];
    u32 said = st.said && st.ms - st.said_at < (u32)SAY_MS;
    st.ms = st.said_at = st.key_at = st.ticks_seen = st.ticked_at = st.dirty_at[0] = st.dirty_at[1] = 0;
    u32 w = 2166136261u;
    const ro_any* a = (const ro_any*)&st;
    for (u32 i = 0; i < (u32)sizeof st >> 2; ++i) w = (w ^ a[i]) * 16777619u;
    st.ms = keep[0]; st.said_at = keep[1]; st.key_at = keep[2]; st.ticks_seen = keep[3]; st.ticked_at = keep[4]; st.dirty_at[0] = keep[5]; st.dirty_at[1] = keep1;
    u32 more[11] = {h, said, help_held, t1_down, rec_on, ticking, running[h], own[h], own_pulses[h], print_arm, printing};
    for (u32 i = 0; i < 11u; ++i) w = (w ^ more[i]) * 16777619u;
    const ro_any* q = (const ro_any*)&mem->pat[h];
    for (u32 i = 0; i < (u32)sizeof(RoPattern) >> 2; ++i) w = (w ^ q[i]) * 16777619u;
    return w | 1u;
}

static void paint_waiting(void* c) {
    op1f_paint_box(c, 0, 0, PAGE_W, PAGE_H, BLACK);
    op1f_paint_text(c, 24, 100, mem ? "" : "roll: waiting for available memory", MID, 2);
}

extern "C" void roll_frame(const Op1fFrame* now) OP1F_NAMED("roll_frame");
extern "C" void roll_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!st.started) {
        st.started = 1;
        st.page = PAGE_ROLL;
        st.pitch = 60;
        st.low = 48;
        st.grid = 2;
        st.len = 4;
        st.vel = 100;
        st.gate = RO_GATE;
        st.zoom = 1;
        st.split = 2;
        reload = 1;
        if (!op1f_hold_1) op1f_log(2, LOG_FILE, 1, "roll: the base cannot hold a page's picture");
    }
    if (!st.stood) {
        if (op1f_page_stand_in(&op1f_card_roll, ASK, 0)) st.stood = 1;
        else if (!st.refusal_said) {
            st.refusal_said = 1;
            op1f_log(2, LOG_FILE, 2, "roll: the base did not take its page; the sequencer's screen shows the base's blank page");
        }
    }
    u32 h = shown_where & 1u, up = now->page == &op1f_card_roll && (shown_how & (u32)OP1F_SHOWN_UP);
    st.ms = now->ms;
    if (!mem) {
        Memory* m = (Memory*)op1f_memory(&op1f_card_roll, MEMORY_ASK);
        if (!m) { if (up && now->canvas) paint_waiting(now->canvas); return; }
        for (u32 k = 0; k < (u32)HOSTS; ++k) { ro_empty(&m->pat[k]); ro_publish(&m->shelf[k], &m->pat[k]); }
        mem = m;
    }
    if (reload) {
        u32 made = reload_made;
        reload = reload_made = 0;
        for (u32 k = 0; k < (u32)HOSTS; ++k) load(k, made);
        st.grab = st.take = st.lifted = 0;
        ro_let_all_go(&st.sel);
    }
    st.shift = now->shift ? 1u : 0u;
    if (st.disk && !now->disk) {                          // disk mode closed: a computer may have changed the files
        for (u32 k = 0; k < (u32)HOSTS; ++k)
            if (!st.dirty[k] && st.name[k][0]) {
                int got = read_file(st.name[k], &mem->look);
                if (got >= 0 && !ro_same(&mem->look, &mem->pat[k])) { ro_copy(&mem->pat[k], &mem->look, sizeof mem->look); opened(k); }
                if (got < 0 && got != -4) { st.name[k][0] = 0; st.tell[k] = 1; }   // left as the computer made it
            }
        if (st.page == PAGE_FILES) list_files();
    }
    st.disk = now->disk;
    if (up) edit(h, now->ms);
    else {
        put_down(now->ms);
        end_take(now->ms);
        for (int k = 0; k < KNOBS; ++k) turned[0][k] = turned[1][k] = clicked[0][k] = clicked[1][k] = 0;
        lifts = lift_alls = drops = splits = joins = undos = redos = arms = click_flips = page_steps = 0;
        own[0] = own[1] = OWN_OFF;
        rec_on = 0;
        plays = stops = 0;
        q_head = q_tail;
    }
    for (u32 k = 0; k < (u32)HOSTS; ++k) {
        if (st.publish[k]) publish(k);
        save(k, now->ms, now->disk);
    }
    if (!up || !now->canvas) { painted[0] = painted[1] = 0; return; }
    u32 pic = op1f_frame_picture(now) & 1u, w = look_word(h), held = op1f_frame_held(now), at = 0;
    int grid = st.page == PAGE_ROLL || st.page == PAGE_AUTO || st.page == PAGE_LOOP;
    if (running[h] && grid) {                             // the playhead's pixel and its 64th, so that it moves a pixel at a time
        int view, z, rh, played, y, hh;
        grid_of(h, &view, &z, &rh, &played, &y, &hh);
        at = ((u32)ro_pick(play_x(h, view, z) + 1, 0, PAGE_W + 1) << 16) + (u32)play_unit(h) + 1u;
    }
    void* c = now->canvas;
    pic_now = pic;
    if (held && w == painted[pic] && at == played[pic]) { op1f_page_hold(&op1f_card_roll, 0); return; }
    if (held && w == painted[pic] && grid && played[pic] && at && !help_held) {
        paint_moved(c, h, (int)((played[pic] - 1u) & 0xffffu));
        paint_said(c);
    } else if (held && w == painted[pic] && !help_held) {
        band_only = 1;
        op1f_paint_box(c, 0, RULER, PAGE_W, KNOB_Y - RULER, BLACK);
        if (st.page == PAGE_ROLL) paint_roll(c, h);
        if (st.page == PAGE_SHAPE) paint_shape(c, h);
        if (st.page == PAGE_AUTO) paint_auto(c, h);
        if (st.page == PAGE_LOOP) paint_loop(c, h);
        if (st.page == PAGE_FILES) paint_files(c, h);
        paint_said(c);
        band_only = 0;
    } else {
        if (held) op1f_paint_box(c, 0, 0, PAGE_W, PAGE_H, BLACK);
        paint(c, h);
    }
    painted[pic] = w;
    played[pic] = at;
    op1f_page_hold(&op1f_card_roll, 0);
}
