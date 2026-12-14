#include "build_r6e_card.h"
#include "sf2go_dsp.h"
#include "../knob.h"

typedef unsigned int u32;
static_assert(sizeof(void*) > 4 || sizeof(SgVoice) <= 112, "the recipe asks 112 bytes a voice");
static_assert((int)SG_BEGINS == (int)OP1F_VOICE_BEGINS && (int)SG_ENDS == (int)OP1F_VOICE_ENDS && (int)SG_FRESH == (int)OP1F_VOICE_FRESH, "the base's voice events");

extern "C" const Op1fCard op1f_card_sf2go OP1F_NAMED("op1f_card_sf2go");
extern "C" const unsigned op1f_memory_2 OP1F_NAMED("op1f_memory_2");

enum { ASK = 0, POOL = 1, TABLE = 2, MORE = 4, VALUES = 8, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, BLOCK_LEVEL_9 = 52 };
enum { POOL_BYTES = 16 << 20, TABLE_BYTES = 1 << 20, DISKS = 64, NAME = 40 };

static volatile u32 sounding;
static volatile u32 slot_preset[8] = {SG_NONE, SG_NONE, SG_NONE, SG_NONE, SG_NONE, SG_NONE, SG_NONE, SG_NONE};

extern "C" void sf2go_render(const Op1fVoiceBlock* now) OP1F_NAMED("sf2go_render");
extern "C" void sf2go_render(const Op1fVoiceBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_9 || !now->state) {
        for (u32 k = 0; k < 2u * (u32)SG_FRAMES; ++k) now->out[k] = 0;
        return;
    }
    u32 was = sg_held, bit = 1u << (now->voice & 7u);
    sg_render((SgVoice*)now->state, now->values, slot_preset[now->slot & 7u], now->step, now->events, now->velocity, now->out);
    sounding = sg_held != was ? sounding | bit : sounding & ~bit;
}

static volatile u32 shown_how, slot_now;

extern "C" void sf2go_shown(unsigned where, unsigned how) OP1F_NAMED("sf2go_shown");
extern "C" void sf2go_shown(unsigned where, unsigned how) {
    shown_how = how;
    if (how) slot_now = where;
}

static volatile u32 kept_slots;

extern "C" void sf2go_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("sf2go_changed");
extern "C" void sf2go_changed(unsigned where, unsigned which, unsigned how) {
    if (where == (unsigned)OP1F_KEEP_SYNTH && which < 8u && how != (unsigned)OP1F_KEPT_SAVED) kept_slots = kept_slots | (1u << which);
}

static volatile int knob_ticks[VALUES];
static u32 turned_ms[4];

extern "C" int sf2go_input(const Op1fInput* e) OP1F_NAMED("sf2go_input");
extern "C" int sf2go_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= 4u) return 0;
    u32 i = e->key + (e->shift ? 4u : 0u);
    knob_ticks[i] = knob_ticks[i] + (e->key < 2u ? e->turn >> 10 : knob_steps(e->turn, &turned_ms[e->key]));
    return 1;
}

// ---------------------------------------------------------------- the fonts in the folder
static SgFont font;
static struct {
    char names[2560];
    char disk[DISKS][NAME];
    u32 disks, listed, pick, loaded, want, phase, failed, was_disk, was_shift, bytes, done, big;
    char loaded_name[NAME], want_name[NAME];
    unsigned char *pool, *table, *more;
} io;

// Which preset each slot plays, from its values as set: the audio thread reads it at each note's start.
static void pick_presets() {
    for (u32 s = 0; s < 8u; ++s) {
        int w[VALUES] = {0};
        u32 p = (u32)SG_NONE;
        if (io.loaded && op1f_param_get(&op1f_card_sf2go, ASK, s, SG_SOUND, &w[SG_SOUND]) == 0 &&
            op1f_param_get(&op1f_card_sf2go, ASK, s, SG_BANK, &w[SG_BANK]) == 0)
            p = sg_pick(&font, w);
        if (p != (u32)SG_NONE && !font.preset[p].ready) p = (u32)SG_NONE;
        slot_preset[s] = p;
    }
}

static int same(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

static void copy(char* to, const char* from, u32 room) {
    u32 n = 0;
    while (from[n] && n + 1 < room) { to[n] = from[n]; ++n; }
    to[n] = 0;
}

static int is_sf2(const char* s) {
    u32 n = 0;
    while (s[n]) ++n;
    if (n < 5 || n >= (u32)NAME) return 0;
    const char* e = s + n - 4;
    return e[0] == '.' && (e[1] | 32) == 's' && (e[2] | 32) == 'f' && e[3] == '2';
}

static void list_disks() {
    int n = op1f_list(&op1f_card_sf2go, 0, io.names, sizeof io.names);
    if (n < 0) return;
    io.disks = 0;
    u32 o = 0;
    for (int i = 0; i < n && io.disks < (u32)DISKS; ++i) {
        const char* name = io.names + o;
        while (o < sizeof io.names && io.names[o]) ++o;
        ++o;
        if (is_sf2(name)) copy(io.disk[io.disks++], name, NAME);
    }
    io.listed = 1;
}

static int disk_index(const char* name) {
    for (u32 i = 0; i < io.disks; ++i)
        if (same(io.disk[i], name)) return (int)i;
    return -1;
}

static int kept_name(u32 slot, char* out) {
    char json[NAME + 2];
    int n = op1f_value_get(&op1f_card_sf2go, OP1F_KEEP_SYNTH, slot, "sf2go_disk", json, sizeof json);
    if (n < 3 || n >= (int)sizeof json || json[0] != '"' || json[n - 1] != '"') return 0;
    for (int i = 1; i < n - 1; ++i) out[i - 1] = json[i];
    out[n - 2] = 0;
    return is_sf2(out);
}

static void keep_name(u32 slot, const char* name) {
    char json[NAME + 4] = {'"'};
    u32 n = 1;
    while (*name && n < sizeof json - 2) json[n++] = *name++;
    json[n++] = '"';
    json[n] = 0;
    op1f_value_set(&op1f_card_sf2go, OP1F_KEEP_SYNTH, slot, "sf2go_disk", json);
}

static void ask_load(const char* name) {
    if (io.phase == 0 && io.loaded && same(name, io.loaded_name)) return;
    copy(io.want_name, name, NAME);
    io.want = 1;
}

// Base 68 reads a file a part a frame; an older base leaves these at 0, and the file is read whole in one frame.
extern "C" const unsigned op1f_read_part_1 OP1F_NAMED("op1f_read_part_1") __attribute__((weak));
extern "C" int op1f_read_part(const Op1fCard* card, unsigned folder, const char* name, unsigned offset, void* buffer, unsigned bytes) OP1F_NAMED("op1f_read_part") __attribute__((weak));

static int parts() { return &op1f_read_part_1 && &op1f_read_part; }

// The next part into the pool: the bytes of the whole file once its end is reached, OP1F_NOT_NOW while more is to come.
static int read_more() {
    if (io.done < (u32)POOL_BYTES) {
        u32 ask = (u32)POOL_BYTES - io.done;
        if (ask > (u32)OP1F_READ_PART_FRAME) ask = (u32)OP1F_READ_PART_FRAME;
        int got = op1f_read_part(&op1f_card_sf2go, 0, io.want_name, io.done, io.pool + io.done, ask);
        if (got < 0) return got;
        io.done += (u32)got;
        return (u32)got < ask ? (int)io.done : OP1F_NOT_NOW;
    }
    unsigned char more;
    int got = op1f_read_part(&op1f_card_sf2go, 0, io.want_name, io.done, &more, 1);
    return got < 0 ? got : got ? OP1F_TOO_LARGE : (int)io.done;
}

// A font larger than the pool: its pdta at the pool's start, and only the samples the slots' presets play after it.
enum { RANGES = 1024, ABSENT = 0xffffffffu, SETTLE_MS = 300 };
static struct {
    u32 file, smpl, samples, pdta, pdta_bytes, area, ranges, range, need[8], needs, sig, since, partial, total;
    struct { u32 from, to, at; } r[RANGES];
} big;

static int read_at(u32 offset, void* to, u32 bytes) { return op1f_read_part(&op1f_card_sf2go, 0, io.want_name, offset, to, bytes); }

// Walks the file's chunks: answers 1 when it is larger than the pool and its pdta and samples were found, 0 when it
// fits (or is not a font: the whole read says so), or below 0.
static int look() {
    unsigned char h[12];
    int got = read_at(0, h, 12);
    if (got < 0) return got;
    if (got < 12 || !sg_is(h, "RIFF") || !sg_is(h + 8, "sfbk")) return 0;
    big.file = sg_rd32(h + 4) + 8u;
    if (big.file <= (u32)POOL_BYTES) return 0;
    big.smpl = big.pdta = 0;
    u32 o = 12;
    for (int k = 0; k < 16 && o + 12 <= big.file; ++k) {
        got = read_at(o, h, 12);
        if (got < 0) return got;
        if (got < 12) break;
        u32 n = sg_rd32(h + 4);
        if (sg_is(h, "LIST") && sg_is(h + 8, "sdta")) {
            unsigned char c[8];
            got = read_at(o + 12, c, 8);
            if (got < 0) return got;
            if (got == 8 && sg_is(c, "smpl")) { big.smpl = o + 20; big.samples = sg_rd32(c + 4) >> 1; }
        } else if (sg_is(h, "LIST") && sg_is(h + 8, "pdta") && n >= 4) {
            big.pdta = o + 12;
            big.pdta_bytes = n - 4;
        }
        o += 8u + n + (n & 1u);
    }
    if (!big.smpl || !big.pdta || (big.smpl & 1u) || big.pdta_bytes > (u32)POOL_BYTES - (1u << 20)) return OP1F_TOO_LARGE;
    return 1;
}

static int parse_pdta() {
    font.samples = big.samples;
    return sg_parse_pdta(&font, SgChunk{io.pool, big.pdta_bytes}, io.table, (u32)TABLE_BYTES);
}

// The presets the slots pick, this slot's first; answers 1 once one that is not ready has been asked for a while.
static int wanting() {
    u32 n = 0, sig = 0, missing = 0;
    for (u32 k = 0; k < 8u; ++k) {
        u32 s = (slot_now + k) & 7u;
        int w[VALUES] = {0};
        if (op1f_param_get(&op1f_card_sf2go, ASK, s, SG_SOUND, &w[SG_SOUND]) != 0 ||
            op1f_param_get(&op1f_card_sf2go, ASK, s, SG_BANK, &w[SG_BANK]) != 0) continue;
        u32 p = sg_pick(&font, w), i = 0;
        if (p == (u32)SG_NONE) continue;
        while (i < n && big.need[i] != p) ++i;
        if (i < n) continue;
        big.need[n++] = p;
        sig = sig * 31u + p + 1u;
        if (!font.preset[p].ready) missing = 1;
    }
    big.needs = n;
    if (!missing) { big.sig = 0; return 0; }
    u32 ms = op1f_ms();
    if (sig != big.sig) { big.sig = sig; big.since = ms; return 0; }
    return ms - big.since >= (u32)SETTLE_MS;
}

// Lays out the samples of the presets wanted, in order, as far as they fit, and points their zones there.
static void plan() {
    parse_pdta();
    for (u32 p = 0; p < font.presets; ++p) font.preset[p].ready = 0;
    big.ranges = 0;
    for (u32 i = 0; i < big.needs; ++i) {
        const SgPreset* pr = &font.preset[big.need[i]];
        for (u32 z = 0; z < pr->zones; ++z) {
            const SgZone* zn = &font.zone[pr->first + z];
            u32 k = 0;
            while (k < big.ranges && (zn->start > big.r[k].to || zn->end < big.r[k].from)) ++k;
            if (k < big.ranges) {
                if (zn->start < big.r[k].from) big.r[k].from = zn->start;
                if (zn->end > big.r[k].to) big.r[k].to = zn->end;
            } else if (big.ranges < (u32)RANGES) {
                big.r[big.ranges].from = zn->start;
                big.r[big.ranges++].to = zn->end;
            }
        }
    }
    // the samples go after the pdta, then into the second block if the unit gave it; the voices count from the lower
    const unsigned char* first = io.pool + ((big.pdta_bytes + 3u) & ~3u);
    const unsigned char* base = io.more && io.more < first ? io.more : first;
    font.smpl = (const short*)base;
    u32 at[2] = {(u32)(first - base) >> 1, io.more ? (u32)(io.more - base) >> 1 : 0};
    u32 left[2] = {big.area, io.more ? (u32)POOL_BYTES >> 1 : 0};
    big.partial = 0;
    for (u32 k = 0; k < big.ranges; ++k) {
        u32 len = big.r[k].to - big.r[k].from, b = len <= left[0] ? 0u : 1u;
        if (len <= left[b]) { big.r[k].at = at[b]; at[b] += len; left[b] -= len; }
        else big.r[k].at = ABSENT;
    }
    for (u32 i = 0; i < big.needs; ++i) {
        SgPreset* pr = &font.preset[big.need[i]];
        pr->ready = 1;
        for (u32 z = 0; z < pr->zones; ++z) {
            SgZone* zn = &font.zone[pr->first + z];
            u32 k = 0;
            while (k < big.ranges && (big.r[k].at == ABSENT || zn->start < big.r[k].from || zn->end > big.r[k].to)) ++k;
            if (k == big.ranges) {
                zn->key_lo = 127;
                zn->key_hi = 0;
                if (i == 0) big.partial = 1;
                continue;
            }
            u32 d = big.r[k].from - big.r[k].at;
            zn->start -= d;
            zn->end -= d;
            if (zn->mode) { zn->loop_start -= d; zn->loop_end -= d; }
        }
    }
    big.range = 0;
    big.total = 0;
    io.done = 0;
}

// Reads the planned samples, as much as a frame allows: answers 1 when all are in.
static int read_samples() {
    u32 budget = (u32)OP1F_READ_PART_FRAME;
    while (big.range < big.ranges) {
        u32 from = big.r[big.range].from, bytes = (big.r[big.range].to - from) << 1, at = big.r[big.range].at;
        if (at == ABSENT || io.done >= bytes) { big.range = big.range + 1; io.done = 0; continue; }
        u32 ask = bytes - io.done;
        if (ask > budget) ask = budget;
        if (!ask) return 0;
        int got = read_at(big.smpl + (from << 1) + io.done, (unsigned char*)font.smpl + (at << 1) + io.done, ask);
        if (got == OP1F_NOT_NOW) return 0;
        if (got <= 0) { op1f_log(2, "../src/main/sf2go.cpp", 1, "sf2go: %s samples could not be read (%d)", io.loaded_name, got); io.done = bytes; continue; }
        io.done += (u32)got;
        big.total += (u32)got;
        budget -= (u32)got;
        if ((u32)got < ask) io.done = bytes;
    }
    return 1;
}

enum { P_IDLE, P_STOP, P_LOOK, P_WHOLE, P_INDEX, P_HUSH, P_SAMPLES };

static void stop_voices(u32 phase) {
    sg_font = 0;
    for (u32 s = 0; s < 8u; ++s) slot_preset[s] = (u32)SG_NONE;
    io.phase = phase;
}

static void loaded(u32 bytes) {
    io.loaded = 1;
    io.bytes = bytes;
    io.failed = 0;
    sg_number = sg_number + 1u;
    pick_presets();
    sg_font = &font;
    int at = disk_index(io.loaded_name);
    if (at >= 0) io.pick = (u32)at;
}

static void not_loaded(int got) {
    io.phase = P_IDLE;
    io.failed = got == OP1F_TOO_LARGE ? 2u : 1u;
    op1f_log(2, "../src/main/sf2go.cpp", 1, "sf2go: %s could not be loaded (%d)", io.loaded_name, got);
}

// A load: the voices are told to stop, the next frame shows the reading dialog, then the file comes into the pool a
// part a frame (whole in one frame on a base before 68) and is parsed. A font larger than the pool brings its pdta,
// then the samples of the presets the slots want, again whenever a slot settles on one that is not in.
static void step_load() {
    switch (io.phase) {
    case P_IDLE:
        if (io.want) { io.want = 0; stop_voices(P_STOP); }
        else if (io.loaded && io.big && wanting()) stop_voices(P_HUSH);
        return;
    case P_STOP:
        io.done = 0;
        io.loaded = io.big = 0;
        copy(io.loaded_name, io.want_name, NAME);
        io.phase = parts() ? P_LOOK : P_WHOLE;
        return;
    case P_LOOK: {
        int got = look();
        if (got == OP1F_NOT_NOW) return;
        if (got < 0) { not_loaded(got); return; }
        io.phase = got ? P_INDEX : P_WHOLE;
        return;
    }
    case P_WHOLE: {
        int got = parts() ? read_more() : op1f_read(&op1f_card_sf2go, 0, io.want_name, io.pool, (u32)POOL_BYTES);
        if (got == OP1F_NOT_NOW) return;
        if (got > 0 && sg_parse(&font, io.pool, (u32)got, io.table, (u32)TABLE_BYTES)) { io.phase = P_IDLE; loaded((u32)got); }
        else not_loaded(got);
        return;
    }
    case P_INDEX: {
        u32 ask = big.pdta_bytes - io.done;
        if (ask > (u32)OP1F_READ_PART_FRAME) ask = (u32)OP1F_READ_PART_FRAME;
        int got = ask ? read_at(big.pdta + io.done, io.pool + io.done, ask) : 0;
        if (got == OP1F_NOT_NOW) return;
        if (got < 0) { not_loaded(got); return; }
        io.done += (u32)got;
        if ((u32)got == ask && io.done < big.pdta_bytes) return;
        if (io.done < big.pdta_bytes || !parse_pdta()) { not_loaded(0); return; }
        big.area = ((u32)POOL_BYTES - ((big.pdta_bytes + 3u) & ~3u)) >> 1;
        for (u32 p = 0; p < font.presets; ++p) font.preset[p].ready = 0;
        big.sig = 0;
        big.partial = 0;
        io.big = 1;
        io.phase = P_IDLE;
        loaded(big.file);
        return;
    }
    case P_HUSH:
        plan();
        io.phase = P_SAMPLES;
        return;
    case P_SAMPLES:
        if (!read_samples()) return;
        io.phase = P_IDLE;
        sg_number = sg_number + 1u;
        pick_presets();
        sg_font = &font;
        return;
    }
}

static const char* default_disk() {
    int at = disk_index("PocketSongsGM.sf2");
    return io.disks ? io.disk[at >= 0 ? at : 0] : 0;
}

// ---------------------------------------------------------------- knobs
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// The font's own bank slot for a bank number, or -1: a sound list shows only what that bank really has.
static int bank_at(int bank) {
    if (!io.loaded) return -1;
    for (u32 b = 0; b < font.banks; ++b)
        if (font.bank[b] == bank) return (int)b;
    return -1;
}

static int has(int bank, int program) {
    int b = bank_at(bank);
    return b >= 0 && program >= 0 && program < 128 && font.lookup[b][program] != (sg_u16)SG_NONE;
}

static int bank_size(int b) {
    int n = 0;
    for (int q = 0; q < 128; ++q) n += font.lookup[b][q] != (sg_u16)SG_NONE;
    return n;
}

// The font's banks in order, kits last: the next one past `from` going `dir`, or `from` at the end.
static int next_bank(int from, int dir) {
    int best = from;
    for (u32 b = 0; b < font.banks; ++b) {
        int n = font.bank[b];
        if (dir > 0 ? n > from && (best == from || n < best) : n < from && (best == from || n > best)) best = n;
    }
    return best;
}

static void set(u32 slot, int i, int value) { op1f_param_set(&op1f_card_sf2go, ASK, slot, (u32)i, value); }

enum { W_SOUNDS, W_BANKS, W_DISKS, W_MIXER };
static int active_win = W_SOUNDS;

static void step_knobs(u32 slot, int* v) {
    for (int k = 0; k < VALUES; ++k) {
        int ticks = knob_ticks[k];
        // the lists move one row every two detents
        if (k == SG_SOUND || k == SG_BANK || k == SG_DISK) ticks = ticks >= 0 ? (ticks >> 1) << 1 : -(((-ticks) >> 1) << 1);
        if (!ticks) continue;
        knob_ticks[k] = knob_ticks[k] - ticks;
        active_win = k == SG_SOUND ? W_SOUNDS : k == SG_DISK ? W_DISKS : k == SG_BANK ? W_BANKS : W_MIXER;
        if (k == SG_SOUND || k == SG_BANK || k == SG_DISK) ticks >>= 1;
        int dir = ticks > 0 ? 1 : -1, n = ticks > 0 ? ticks : -ticks;
        if (k == SG_SOUND) {
            int p = v[SG_SOUND];
            for (int t = 0; t < n; ++t)
                for (int q = p + dir; q >= 0 && q < 128; q += dir)
                    if (has(v[SG_BANK], q)) { p = q; break; }
            if (p != v[SG_SOUND]) set(slot, SG_SOUND, v[SG_SOUND] = p);
        } else if (k == SG_BANK) {
            if (!io.loaded) continue;
            int b = clamp(v[SG_BANK], 0, SG_KITS);
            for (int t = 0; t < n; ++t) b = next_bank(b, dir);
            if (b == v[SG_BANK]) continue;
            set(slot, SG_BANK, v[SG_BANK] = b);
            if (!has(b, v[SG_SOUND]))
                for (int q = 0; q < 128; ++q)
                    if (has(b, q)) { set(slot, SG_SOUND, v[SG_SOUND] = q); break; }
        } else if (k == SG_DISK) {
            int p = clamp((int)io.pick + ticks, 0, io.disks ? (int)io.disks - 1 : 0);
            io.pick = (u32)p;
            set(slot, SG_DISK, p);
        } else {
            set(slot, k, v[k] = clamp(v[k] + ticks, 0, 100));
        }
    }
}

// ---------------------------------------------------------------- the page: a little 90s desktop in Catppuccin Mocha
#define C(rgb) OP1F_COLOUR(((rgb) >> 16) & 255, ((rgb) >> 8) & 255, (rgb) & 255)
enum : u32 {
    CRUST = 0x11111B, MANTLE = 0x181825, BASE = 0x1E1E2E, SURF0 = 0x313244, SURF1 = 0x45475A, SURF2 = 0x585B70,
    OVER0 = 0x6C7086, OVER2 = 0x9399B2, SUB0 = 0xA6ADC8, TEXT = 0xCDD6F4, MAUVE = 0xCBA6F7, BLUE = 0x89B4FA,
    PEACH = 0xFAB387, RED = 0xF38BA8, YELLOW = 0xF9E2AF, ROSE = 0xF5E0DC, DEEP = 0x9C7FD0, DOT = 0x2A2B3C, SHADE = 0x0B0B12,
    LAV = 0xBAC2DE
};

static u32 mix(u32 a, u32 b, int t) {
    int r = (int)(a >> 16 & 255), g = (int)(a >> 8 & 255), l = (int)(a & 255);
    r += (((int)(b >> 16 & 255) - r) * t) >> 8; g += (((int)(b >> 8 & 255) - g) * t) >> 8; l += (((int)(b & 255) - l) * t) >> 8;
    return (u32)(r << 16 | g << 8 | l);
}

static int over(int a, int b) {
    u32 q = 0, r = 0, n = (u32)a, d = (u32)b;
    for (int i = 31; i >= 0; --i) {
        r = r << 1 | (n >> i & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    return (int)q;
}

static void* cv;
static void box(int x, int y, int w, int h, u32 rgb) { op1f_paint_box(cv, x, y, w, h, C(rgb)); }
static int text(int x, int y, const char* s, u32 rgb, int k = 1) { return op1f_paint_text(cv, x, y, s, C(rgb), k); }
static int width(const char* s, int k = 1) { return op1f_paint_text(0, 0, 0, s, 0, k); }

static void bevel(int x, int y, int w, int h, u32 face, int up = 1) {
    box(x, y, w, h, face);
    u32 a = up ? SURF1 : CRUST, b = up ? CRUST : SURF1;
    box(x, y, w, 1, a); box(x, y, 1, h, a); box(x, y + h - 1, w, 1, b); box(x + w - 1, y, 1, h, b);
}

static void win(int x, int y, int w, int h, const char* title, int active) {
    box(x + 4, y + 4, w, h, SHADE);
    box(x, y, w, h, CRUST);
    bevel(x + 1, y + 1, w - 2, h - 2, SURF0);
    u32 from = active ? MAUVE : SURF1, to = active ? BLUE : SURF2;
    int span = w - 8;
    for (int i = 0, t = 0, step = over(256 << 8, span); i < span; i += 8, t += step << 3) box(x + 4 + i, y + 4, span - i < 8 ? span - i : 8, 12, mix(from, to, t >> 8));
    text(x + 8, y + 7, title, active ? CRUST : TEXT);
    bevel(x + w - 17, y + 6, 10, 9, SURF0);
    box(x + w - 14, y + 9, 4, 3, CRUST);
}

static void three(char* out, int v) {
    int h = 0, t = 0;
    while (v >= 100) { v -= 100; ++h; }
    while (v >= 10) { v -= 10; ++t; }
    out[0] = (char)('0' + h); out[1] = (char)('0' + t); out[2] = (char)('0' + v); out[3] = 0;
}

static void number(char* out, int v) {
    char d[4];
    three(d, v);
    const char* s = d;
    while (s[0] == '0' && s[1]) ++s;
    copy(out, s, 4);
}

static void size_text(char* line, u32 bytes) {
    u32 kb = bytes >> 10;
    number(line, (int)(kb < 1024u ? kb : kb >> 10));
    u32 n = 0;
    while (line[n]) ++n;
    if (kb < 1024u) copy(line + n, " KB", 4);
    else { line[n] = '.'; line[n + 1] = (char)('0' + (((kb & 1023u) * 10u) >> 10)); copy(line + n + 2, " MB", 4); }
}

static void clip(char* out, const char* s, u32 most) {
    u32 n = 0;
    while (s[n] && n < most) { out[n] = s[n]; ++n; }
    while (n && out[n - 1] == ' ') --n;
    out[n] = 0;
}

static void bank_name(char* out, int bank) {
    if (bank >= SG_KITS) { copy(out, "Kits", 5); return; }
    copy(out, "Bank ", 6);
    number(out + 5, bank);
}

static void scrollbar(int x, int y, int h, int rows, int top, int total) {
    if (total <= rows) return;
    box(x, y, 7, h, SURF1);
    int th = clamp(over(h * rows, total), 8, h), ty = y + over((h - th) * top, total - rows);
    box(x, ty, 7, th, OVER2); box(x + 1, ty + 1, 5, th - 2, LAV);
}

static const char* const GORILLA[16] = {"....kkkkkkkk....", "...kppppppppk...", "..kppppppppppk..", ".kkpffffffffpkk.",
    "kdkfwwffffwwfkdk", "kdkfwkffffwkfkdk", ".kkpffffffffpkk.", "..kpffkkkkffpk..", "..kppffffffppk..", "..kppppppppppk..",
    "..kpddddddddpk..", "..kpddddddddpk..", "..kppppppppppk..", "..kpppkkkkpppk..", "..kfffk..kfffk..", "..kkkkk..kkkkk.."};
static const char* const BANANA[8] = {"........k.", ".......kyk", "......kyyk", ".....kyyyk", "k...kyyyk.", "kkkyyyyk..",
    ".kyyyyk...", "..kkkk...."};

enum { KEY = 0x0821 };
static unsigned short gorilla_px[2][32 * 32], banana_px[10 * 8], dots_px[2][480];

static unsigned short px(char ch) {
    switch (ch) {
    case 'k': return (unsigned short)C(CRUST);
    case 'p': return (unsigned short)C(MAUVE);
    case 'd': return (unsigned short)C(DEEP);
    case 'f': return (unsigned short)C(ROSE);
    case 'w': return (unsigned short)C(TEXT);
    case 'y': return (unsigned short)C(YELLOW);
    default: return (unsigned short)KEY;
    }
}

static void make_sprites() {
    for (int b = 0; b < 2; ++b)
        for (int r = 0; r < 16; ++r)
            for (int c = 0; c < 16; ++c) {
                char ch = GORILLA[r][c];
                if (b && (r == 4 || r == 5) && (ch == 'w' || (r == 5 && ch == 'k' && (c == 5 || c == 11)))) ch = r == 4 ? 'f' : 'k';
                unsigned short p = px(ch);
                gorilla_px[b][(2 * r) * 32 + 2 * c] = gorilla_px[b][(2 * r) * 32 + 2 * c + 1] = p;
                gorilla_px[b][(2 * r + 1) * 32 + 2 * c] = gorilla_px[b][(2 * r + 1) * 32 + 2 * c + 1] = p;
            }
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 10; ++c) banana_px[r * 10 + c] = px(BANANA[r][c]);
    for (int v = 0; v < 2; ++v)
        for (int x = 0, c = v * 3; x < 480; ++x, c = c == 5 ? 0 : c + 1) dots_px[v][x] = c == 0 ? (unsigned short)C(DOT) : (unsigned short)KEY;
}

static void gorilla(int gx, int gy, int on, u32 ms) {
    int wave = on ? (int)((ms >> 8) & 1u) : -1;
    gy -= on && wave ? 2 : 0;
    for (int side = 0; side < 2; ++side) {
        int x = gx + (side ? 28 : 0), up = side ? wave == 1 : wave == 0;
        if (up) { box(x, gy + 6, 4, 14, MAUVE); box(x, gy + 2, 4, 4, ROSE); }
        else { box(x, gy + 18, 4, 10, MAUVE); box(x, gy + 26, 4, 4, ROSE); }
    }
    int blink = !on && (ms & 4095u) < 150u;
    op1f_paint_block(cv, gx, gy, 32, 32, gorilla_px[blink], 32, KEY);
}

static void slider(int x, int y, const char* name, int v, u32 colour, int dim, int decibels = 0) {
    enum { W = 123, LW = 48 };
    u32 ink = dim ? OVER0 : TEXT;
    text(x, y, name, ink);
    bevel(x + LW, y + 1, W - LW - 40, 5, SURF1, 0);
    box(x + LW + 1, y + 2, ((W - LW - 42) * v * 655) >> 16, 3, dim ? SURF2 : colour);
    int at = x + LW - 2 + (((W - LW - 46) * v * 655) >> 16);
    if (dim) box(at + 1, y - 1, 6, 8, SURF2); else bevel(at, y - 3, 8, 12, SURF0);
    char n[8];
    if (decibels) {
        int d = v - 50, a = over((d < 0 ? -d : d) * 12 + 25, 50);
        n[0] = a ? (d < 0 ? '-' : '+') : ' ';
        number(n + 1, a);
        u32 e = 0;
        while (n[e]) ++e;
        copy(n + e, " dB", 4);
    } else number(n, v);
    text(x + W - width(n), y, n, ink);
}

static void paint(const Op1fFrame* now, const int* v) {
    cv = now->canvas;
    int shift = now->shift != 0;
    u32 ms = now->ms;
    for (int y = 0; y < 224; y += 8) box(0, y, 480, 8, mix(MANTLE, CRUST, (y * 293) >> 8));
    for (int y = 20, r = 0; y < 224; y += 6, ++r) op1f_paint_block(cv, 0, y, 480, 1, dots_px[r & 1], 480, KEY);

    bevel(0, 0, 480, 15, SURF0);
    op1f_paint_block(cv, 5, 3, 10, 8, banana_px, 10, KEY);
    char line[24];
    if (io.loaded) {
        clip(line, io.loaded_name, 23);
        for (u32 c = 0; line[c]; ++c) if (line[c] == '.' && (line[c + 1] | 32) == 's') { line[c] = 0; break; }
    } else copy(line, "sf2go", sizeof line);
    text(19, 4, line, TEXT);
    int right = 474;
    if (io.loaded) {
        size_text(line, io.bytes);
        right -= width(line);
        text(right, 4, line, SUB0);
        right -= 12;
    }
    u32 on = sounding;
    for (int i = 5; i >= 0; --i) { right -= 6; box(right, 5, 4, 5, (on >> i) & 1u ? MAUVE : SURF1); }
    if (io.big && big.partial && !io.phase) {
        static const char part[] = "Only part fits";
        text(right - 10 - width(part), 4, part, RED);
    }

    int bsel = clamp(v[SG_BANK], 0, SG_KITS);
    auto banks = [&]() {
    win(4, 19, 104, 140, "Banks", active_win == W_BANKS);
    bevel(9, 38, 94, 116, BASE, 0);
    int order[SG_BANKS], count = 0, at = 0;
    if (io.loaded)
        for (int b = -1; count < (int)font.banks;) {
            int n = next_bank(b, 1);
            if (n == b) break;
            if (n == bsel) at = count;
            order[count++] = b = n;
        }
    int top = clamp(at - 3, 0, count > 8 ? count - 8 : 0);
    for (int j = 0; j < 8 && top + j < count; ++j) {
        int b = order[top + j], y = 41 + j * 13, sel = b == bsel;
        u32 ink = sel ? CRUST : TEXT;
        if (sel) box(10, y - 2, count > 8 ? 83 : 92, 13, PEACH);
        box(13, y, 9, 9, ink);
        if (b >= SG_KITS) { box(14, y + 1, 7, 7, sel ? PEACH : YELLOW); box(16, y + 3, 3, 3, ink); }
        else { box(14, y + 1, 7, 7, sel ? PEACH : SURF1); for (int k = 0; k < 3; ++k) box(15 + 2 * k, y + 2, 1, 5, ink); }
        char n[12];
        bank_name(n, b);
        text(26, y + 1, n, ink);
        number(n, bank_size(bank_at(b)));
        text((count > 8 ? 89 : 98) - width(n), y + 1, n, sel ? CRUST : SUB0);
    }
    scrollbar(95, 39, 104, 8, top, count);
    };
    auto disks = [&]() {
            win(340, 19, 136, 98, "Disks", active_win == W_DISKS);
            bevel(345, 38, 126, 74, BASE, 0);
            int dtop = clamp((int)io.pick - 2, 0, io.disks > 5 ? (int)io.disks - 5 : 0);
            for (int j = 0; j < 5 && dtop + j < (int)io.disks; ++j) {
                int i = dtop + j, y = 41 + j * 14, sel = i == (int)io.pick;
                if (sel) box(346, y - 1, io.disks > 5 ? 115 : 124, 13, BLUE);
                box(366, y + 1, 9, 9, CRUST); box(367, y + 2, 7, 7, sel ? CRUST : BLUE); box(368, y + 6, 5, 3, TEXT);
                char n[16];
                clip(n, io.disk[i], 13);
                for (u32 c = 0; n[c]; ++c) if (n[c] == '.' && (n[c + 1] | 32) == 's') { n[c] = 0; break; }
                text(379, y + 2, n, sel ? CRUST : TEXT);
                if (i == (int)io.pick && io.loaded && same(io.disk[i], io.loaded_name)) box(349, y + 4, 3, 3, sel ? CRUST : YELLOW);
            }
            scrollbar(463, 40, 70, 5, dtop, (int)io.disks);
    };
    auto sounds = [&]() {
            int list[128], n = 0, cur = 0;
            if (io.loaded)
                for (int q = 0; q < 128; ++q)
                    if (has(bsel, q)) { if (q == v[SG_SOUND]) cur = n; list[n++] = q; }
            char title[28];
            bank_name(title, bsel);
            if (io.loaded) {
                u32 e = 0;
                while (title[e]) ++e;
                copy(title + e, " - ", 4);
                number(title + e + 3, n);
                while (title[e]) ++e;
                copy(title + e, n == 1 ? " sound" : " sounds", 8);
            }
            win(112, 19, 224, 201, title, active_win == W_SOUNDS);
            bevel(117, 38, 214, 177, BASE, 0);
            u32 p = has(bsel, v[SG_SOUND]) ? sg_preset_of(&font, (u32)bsel, (u32)v[SG_SOUND]) : (u32)SG_NONE;
            char num[4], name[20];
            if (p != (u32)SG_NONE) {
                three(num, v[SG_SOUND] + 1);
                text(123, 43, num, MAUVE, 2);
                static u32 shown_p = (u32)SG_NONE, since;
                if (p != shown_p) { shown_p = p; since = ms; }
                clip(name, font.preset[p].name, 19);
                int room = 162, most = 0;
                while (name[most] && width(name + most, 2) > room) ++most;
                int at = 0;
                if (most) {
                    int span = 3000 + most * 250, t = (int)(ms - since);
                    t -= over(t, span) * span;
                    at = t < 1500 ? 0 : t >= 1500 + most * 250 ? most : over(t - 1500, 250);
                }
                char part[20];
                copy(part, name + at, 20);
                u32 e = 0;
                while (part[e]) ++e;
                while (e && width(part, 2) > room) part[--e] = 0;
                text(167, 43, part, TEXT, 2);
            } else if (io.phase) {
                text(123, 45, "Reading...", SUB0);
            } else if (io.failed) {
                text(123, 45, io.failed == 2 ? "Too big for 16 MiB:" : "Can't read this file:", RED);
                clip(name, io.loaded_name, 19);
                text(123, 55, name, SUB0);
            } else if (!io.disks && io.listed) {
                text(123, 45, "No .sf2 in the sf2go folder", SUB0);
            } else if (io.loaded) {
                text(123, 45, "Nothing here", SUB0);
            }
            box(119, 60, 210, 1, SURF0);
            int ltop = clamp(cur - 5, 0, n > 11 ? n - 11 : 0), lw = n > 11 ? 201 : 210;
            for (int r = 0; r < 11 && ltop + r < n; ++r) {
                int q = list[ltop + r], y = 63 + r * 13, sel = q == v[SG_SOUND];
                if (sel) box(119, y, lw, 13, BLUE);
                three(num, q + 1);
                text(123, y + 3, num, sel ? CRUST : SUB0);
                clip(name, font.preset[sg_preset_of(&font, (u32)bsel, (u32)q)].name, 19);
                text(147, y + 3, name, sel ? CRUST : TEXT);
            }
            scrollbar(322, 63, 143, 11, ltop, n);
    };
    auto mixer = [&]() {
    win(340, 121, 136, 99, "Mixer", active_win == W_MIXER);
    slider(347, 143, "Tone", v[SG_TONE], OVER2, shift);
    slider(347, 157, "Gain", v[SG_GAIN], RED, shift, 1);
    slider(347, 171, "Release", v[SG_RELEASE], PEACH, !shift);
    slider(347, 185, "Bits", v[SG_BITS], OVER2, !shift);
    slider(347, 199, "Copy", v[SG_COPY], RED, !shift);
    };
    if (active_win != W_BANKS) banks();
    if (active_win != W_DISKS) disks();
    if (active_win != W_SOUNDS) sounds();
    if (active_win != W_MIXER) mixer();
    if (active_win == W_BANKS) banks();
    else if (active_win == W_DISKS) disks();
    else if (active_win == W_SOUNDS) sounds();
    else mixer();

    static u32 seen, held_ms;
    u32 heard = sg_held;
    if (heard != seen) { seen = heard; held_ms = ms; }
    gorilla(40, 172, ms - held_ms < 100u, ms);
    for (int i = 0; i < 3; ++i) box(14 + i * 40, 210 + (i & 1) * 6, 2, 2, SURF1);

    if (io.phase) {
        win(130, 80, 220, 64, "Reading disk", 1);
        char n[40];
        copy(n, "Reading ", 9);
        clip(n + 8, io.want_name, 22);
        text(144, 104, n, TEXT);
        bevel(144, 118, 192, 12, BASE, 0);
        u32 read = io.phase == (u32)P_SAMPLES ? big.total : io.done;
        if (read) {
            size_text(n, read);
            text(240 - (width(n) >> 1), 120, n, SUB0);
        }
    }
    if (shown_how & (u32)OP1F_SHOWN_OFF) {
        win(150, 90, 180, 40, "sf2go", 1);
        text(164, 112, "switched off", RED);
    }
}

// ---------------------------------------------------------------- the frame
static struct { u32 stood, refused, ready, made; } page;

extern "C" void sf2go_frame(const Op1fFrame* now) OP1F_NAMED("sf2go_frame");
extern "C" void sf2go_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.made) { make_sprites(); page.made = 1; op1f_log(3, "../src/main/sf2go.cpp", 1, "sf2go: base memory mark %u", op1f_memory_2); }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_sf2go, ASK, 0)) page.stood = 1;
        else if (!page.refused) { page.refused = 1; op1f_log(2, "../src/main/sf2go.cpp", 1, "sf2go: the base did not take its page"); }
    }
    if (!io.pool) io.pool = (unsigned char*)op1f_memory(&op1f_card_sf2go, POOL);
    if (!io.table) io.table = (unsigned char*)op1f_memory(&op1f_card_sf2go, TABLE);
    if (!io.more) io.more = (unsigned char*)op1f_memory(&op1f_card_sf2go, MORE);

    if (now->disk) { io.was_disk = 1; return; }
    if (io.was_disk) { io.was_disk = 0; io.listed = 0; }
    if (io.pool && io.table) {
        if (!io.listed) {
            list_disks();
            if (!io.loaded && !io.want && !io.phase) {
                char kept[NAME];
                const char* first = kept_name(slot_now, kept) && disk_index(kept) >= 0 ? kept : default_disk();
                if (first) ask_load(first);
            }
        }
        // One font fits in memory, so a slot brings its own back when its page comes up.
        static u32 font_slot = 8u;
        u32 slots = kept_slots;
        if (slots || slot_now != font_slot) {
            kept_slots = kept_slots & ~slots;
            char kept[NAME];
            if (((slots >> slot_now) & 1u || slot_now != font_slot) && kept_name(slot_now, kept) && disk_index(kept) >= 0) ask_load(kept);
            font_slot = slot_now;
        }
        step_load();
    }

    if (sg_font) pick_presets();

    u32 slot = slot_now;
    int v[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i)
        if (op1f_param_get(&op1f_card_sf2go, ASK, slot, i, &v[i]) != 0) v[i] = 0;
    static u32 settled;
    if (io.loaded && settled != sg_number) {
        settled = sg_number;
        int b = clamp(v[SG_BANK], 0, SG_KITS);
        if (!has(b, v[SG_SOUND])) {
            if (bank_at(b) < 0) set(slot, SG_BANK, v[SG_BANK] = b = next_bank(-1, 1));
            for (int q = 0; q < 128; ++q)
                if (has(b, q)) { set(slot, SG_SOUND, v[SG_SOUND] = q); break; }
        }
    }
    int shift = now->shift != 0;
    if (io.was_shift && !shift && io.disks && io.pick < io.disks && !(io.loaded && same(io.disk[io.pick], io.loaded_name))) {
        ask_load(io.disk[io.pick]);
        keep_name(slot, io.disk[io.pick]);
    }
    if (shift && !io.was_shift) active_win = W_DISKS;
    if (!shift && io.was_shift && active_win == W_DISKS) active_win = W_SOUNDS;
    io.was_shift = (u32)shift;

    u32 how = shown_how;
    if (now->page != &op1f_card_sf2go || !(how & (u32)OP1F_SHOWN_UP)) {
        for (int k = 0; k < VALUES; ++k) knob_ticks[k] = 0;
        return;
    }
    step_knobs(slot, v);
    if (now->canvas) paint(now, v);
}
