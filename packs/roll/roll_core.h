#pragma once

typedef unsigned int ro_u32;
typedef unsigned int __attribute__((__may_alias__)) ro_any;   // copies whole patterns a word at a time

// Places and lengths in 64ths, 64 a bar; the clock runs 96 pulses a beat, 6 a 64th. A note sounds for a share of its
// length, its gate, in twelfths.
enum { RO_NOTES = 1000, RO_UNIT = 6, RO_BAR = 64, RO_BARS_MOST = 999, RO_STEPS = RO_BAR * RO_BARS_MOST, RO_SOUNDING = 24 };
enum { RO_OFF_LOW = -32, RO_OFF_HIGH = 31, RO_LOOSE_MOST = 8, RO_SWING_MOST = 12, RO_GATE = 12 };
// The lanes scale what plays: a point a 1/16, none or 0 to 12 twelfths, kept a nibble each (0 none, 1 to 13).
enum { RO_LANES = 2, RO_LANE_GATE = 0, RO_LANE_VEL = 1, RO_POINT = 4, RO_POINTS = RO_STEPS / RO_POINT };

// A slot with no length is free; a free slot is all zero, so two patterns compare word by word.
struct RoNote { int start, len; unsigned char pitch, vel, gate; signed char off; };
// `off` is each note's played timing, pulses from its start. How the pattern plays it: `loose` 0 (on the grid) to 8
// (as played), in eighths; `swing` 0 to 12, the pulses each second 1/16 waits (twice that for 1/8); `swing_grid` 0
// 1/16, 1 1/8. The loop plays `bars` bars from bar `first` (0 the first bar), the notes either side of it kept.
struct RoPattern {
    RoNote note[RO_NOTES];
    int bars, loose, swing, swing_grid, first;
    unsigned char lane[RO_LANES][RO_POINTS / 2];
};

static inline int ro_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static inline void ro_copy(void* to, const void* from, int bytes) {   // bytes a multiple of 4
    ro_any* t = (ro_any*)to;
    const ro_any* f = (const ro_any*)from;
    for (int i = 0; i < bytes >> 2; ++i) t[i] = f[i];
}

static inline void ro_zero(void* to, int bytes) {
    ro_any* t = (ro_any*)to;
    for (int i = 0; i < bytes >> 2; ++i) t[i] = 0;
}

static inline int ro_same_bytes(const void* a, const void* b, int bytes) {
    const ro_any* x = (const ro_any*)a;
    const ro_any* y = (const ro_any*)b;
    for (int i = 0; i < bytes >> 2; ++i)
        if (x[i] != y[i]) return 0;
    return 1;
}

static inline ro_u32 ro_udiv(ro_u32 n, ro_u32 d) {        // n / d without a division
    ro_u32 q = 0, r = 0;
    for (int b = 31; b >= 0; --b) {
        r = r << 1 | (n >> b & 1u);
        if (r >= d) { r -= d; q |= 1u << b; }
    }
    return q;
}

static inline int ro_round_div(int n, int d) {            // n / d to the nearest, either sign, d above 0
    ro_u32 q = ro_udiv((ro_u32)(n < 0 ? -n : n) + ((ro_u32)d >> 1), (ro_u32)d);
    return n < 0 ? -(int)q : (int)q;
}

static inline void ro_empty(RoPattern* p) {
    ro_zero(p, sizeof *p);
    p->bars = 2;
}

static inline void ro_drop(RoPattern* p, int i) { ro_zero(&p->note[i], sizeof p->note[i]); }

static inline int ro_point(const RoPattern* p, int lane, int i) {
    if (i < 0 || i >= RO_POINTS) return -1;
    return (p->lane[lane][i >> 1] >> ((i & 1) << 2) & 15) - 1;
}

static inline void ro_set_point(RoPattern* p, int lane, int i, int v) {
    if (i < 0 || i >= RO_POINTS) return;
    unsigned char* b = &p->lane[lane][i >> 1];
    int sh = (i & 1) << 2;
    *b = (unsigned char)((*b & ~(15 << sh)) | (v < 0 ? 0 : ro_pick(v, 0, RO_GATE) + 1) << sh);
}

static inline int ro_lane_used(const RoPattern* p, int lane) {
    for (int k = 0; k < RO_POINTS / 2; ++k)
        if (p->lane[lane][k]) return 1;
    return 0;
}

// The last point set, or -1.
static inline int ro_lane_last(const RoPattern* p, int lane) {
    for (int k = RO_POINTS / 2 - 1; k >= 0; --k)
        if (p->lane[lane][k]) return (k << 1) + (p->lane[lane][k] >> 4 ? 1 : 0);
    return -1;
}

// The points between the last one set before `i` and `i` drawn as a straight line. Answers 0 when there is none before.
static inline int ro_ramp(RoPattern* p, int lane, int i) {
    int to = ro_point(p, lane, i), j = i - 1;
    while (j >= 0 && ro_point(p, lane, j) < 0) --j;
    if (j < 0 || to < 0) return 0;
    int from = ro_point(p, lane, j);
    for (int m = j + 1; m < i; ++m) ro_set_point(p, lane, m, from + ro_round_div((to - from) * (m - j), i - j));
    return 1;
}

// The note covering (step, pitch), or -1.
static inline int ro_at(const RoPattern* p, int step, int pitch) {
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* n = &p->note[i];
        if (n->len && n->pitch == pitch && step >= n->start && step < n->start + n->len) return i;
    }
    return -1;
}

// Puts a note in a free slot (one already starting there on that pitch is replaced); -1 when the pattern is full.
static inline int ro_put(RoPattern* p, int start, int len, int pitch, int vel, int off = 0, int gate = RO_GATE) {
    int free = -1;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* n = &p->note[i];
        if (n->len && n->start == start && n->pitch == pitch) { free = i; break; }
        if (!n->len && free < 0) free = i;
    }
    if (free < 0) return -1;
    RoNote* n = &p->note[free];
    n->start = ro_pick(start, 0, RO_STEPS - 1);
    n->len = ro_pick(len, 1, RO_STEPS);
    n->pitch = (unsigned char)ro_pick(pitch, 0, 127);
    n->vel = (unsigned char)ro_pick(vel, 1, 127);
    n->gate = (unsigned char)ro_pick(gate, 1, RO_GATE);
    n->off = (signed char)ro_pick(off, RO_OFF_LOW, RO_OFF_HIGH);
    return free;
}

static inline int ro_count(const RoPattern* p) {
    int n = 0;
    for (int i = 0; i < RO_NOTES; ++i) n += p->note[i].len != 0;
    return n;
}

static inline int ro_bars(const RoPattern* p) { return ro_pick(p->bars, 1, RO_BARS_MOST); }
static inline int ro_first(const RoPattern* p) { return ro_pick(p->first, 0, RO_BARS_MOST - ro_bars(p)); }
static inline int ro_loop(const RoPattern* p) { return ro_bars(p) * RO_BAR * RO_UNIT; }

// The pulse a note plays at: its start, its played timing as loose as the pattern says, and the swing.
static inline int ro_when(const RoPattern* p, const RoNote* n) {
    int s = n->start, half = p->swing_grid ? 8 : 4;
    int at = s * RO_UNIT + n->off * ro_pick(p->loose, 0, RO_LOOSE_MOST) / 8;
    if ((s & (half * 2 - 1)) == half) at += ro_pick(p->swing, 0, RO_SWING_MOST) << (p->swing_grid ? 1 : 0);
    return at;
}

// How long a note sounds, in pulses, and how loud: its gate and velocity, scaled by the lanes at its start. A full gate
// ends a little early, so the note after it starts clean.
static inline void ro_sound(const RoPattern* p, const RoNote* n, int* dur, int* vel) {
    int at = n->start / RO_POINT, lg = ro_point(p, RO_LANE_GATE, at), lv = ro_point(p, RO_LANE_VEL, at);
    int share = n->gate * (lg < 0 ? RO_GATE : lg), full = n->len * RO_UNIT;
    int d = share == RO_GATE * RO_GATE ? full - (RO_UNIT >> 1) : (int)ro_udiv((ro_u32)full * (ro_u32)share, RO_GATE * RO_GATE);
    *dur = d < 1 ? 1 : d;
    *vel = ro_pick(lv < 0 ? n->vel : ro_round_div(n->vel * lv, RO_GATE), 1, 127);
}

// Sorts `n` words from `a`, `b` as the room beside; answers which of the two holds them sorted.
static inline ro_u32* ro_sort(ro_u32* a, ro_u32* b, int n) {
    for (int w = 1; w < n; w <<= 1) {
        for (int i = 0; i < n; i += w << 1) {
            int m = i + w < n ? i + w : n, e = i + (w << 1) < n ? i + (w << 1) : n, x = i, y = m, k = i;
            while (x < m && y < e) b[k++] = a[x] <= a[y] ? a[x++] : a[y++];
            while (x < m) b[k++] = a[x++];
            while (y < e) b[k++] = a[y++];
        }
        ro_u32* t = a;
        a = b;
        b = t;
    }
    return a;
}

// What plays, in time order: the page builds it from the pattern after an edit, into the list the clock is not
// reading, then hands it over. The clock reads `live` once a pulse, and the page hands over at most once a frame.
struct RoEvent { int at, dur; unsigned short slot; unsigned char pitch, vel; };
struct RoList { RoEvent ev[RO_NOTES]; int count; };
struct RoShelf {
    RoList list[2];
    volatile int live, loop;
    volatile ro_u32 gen;
    ro_u32 key[2][RO_NOTES];
};

static inline void ro_publish(RoShelf* s, const RoPattern* p) {
    int loop = ro_loop(p), from = ro_first(p) * RO_BAR, to = from + ro_bars(p) * RO_BAR, n = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* w = &p->note[i];
        if (!w->len || w->start < from || w->start >= to) continue;
        int at = ro_when(p, w) - from * RO_UNIT;
        while (at < 0) at += loop;
        while (at >= loop) at -= loop;
        s->key[0][n++] = (ro_u32)at << 10 | (ro_u32)i;
    }
    const ro_u32* key = ro_sort(s->key[0], s->key[1], n);
    RoList* l = &s->list[s->live ? 0 : 1];
    for (int k = 0; k < n; ++k) {
        int i = (int)(key[k] & 1023u), dur, vel;
        ro_sound(p, &p->note[i], &dur, &vel);
        RoEvent* e = &l->ev[k];
        e->at = (int)(key[k] >> 10);
        e->dur = dur;
        e->slot = (unsigned short)i;
        e->pitch = p->note[i].pitch;
        e->vel = (unsigned char)vel;
    }
    l->count = n;
    __asm__ __volatile__("" ::: "memory");
    s->loop = loop;
    s->live = s->live ? 0 : 1;
    s->gen = s->gen + 1;
}

// The player for one instrument: where it is in the loop (in pulses), the next event to play, and the notes sounding.
struct RoPlayer {
    int pos, next;
    ro_u32 gen;
    int pitch[RO_SOUNDING], left[RO_SOUNDING];
};

typedef void (*ro_note_fn)(void* ctx, int on, int pitch, int vel);

static inline void ro_seek(RoPlayer* r, int pos) {
    r->pos = pos;
    r->next = -1;
}

// Pulses from the tape's first frame to `frame` at `tempo` (hundredths of a beat a minute): frame x tempo x 96 / (44,100 x
// 6,000). The product passes 32 bits, so it is made in halves and divided a bit at a time (the audio thread may do neither).
enum { RO_FRAMES_TEMPO = 2756250 };
static inline ro_u32 ro_tape_pulses(ro_u32 frame, ro_u32 tempo) {
    if (tempo > 65535u) tempo = 65535u;
    ro_u32 lo = (frame & 65535u) * tempo, mid = (frame >> 16) * tempo;
    ro_u32 hi = mid >> 16, low = lo + (mid << 16);
    if (low < lo) hi = hi + 1u;
    ro_u32 r = 0, q = 0;
    for (int i = 63; i >= 0; --i) {
        r = (r << 1) | ((i >= 32 ? hi >> (i - 32) : low >> i) & 1u);
        q = q << 1;
        if (r >= (ro_u32)RO_FRAMES_TEMPO) { r -= (ro_u32)RO_FRAMES_TEMPO; q = q | 1u; }
    }
    return q;
}

// Ends what sounds, keeping the place.
static inline void ro_hush(RoPlayer* r, ro_note_fn emit, void* ctx) {
    for (int k = 0; k < RO_SOUNDING; ++k)
        if (r->left[k] > 0) { emit(ctx, 0, r->pitch[k], 0); r->left[k] = 0; }
}

static inline void ro_stop(RoPlayer* r, ro_note_fn emit, void* ctx) {
    ro_hush(r, emit, ctx);
    ro_seek(r, 0);
}

// Round the loop, keeping the place within it when the loop gets shorter.
static inline void ro_wrap(RoPlayer* r, int loop) {
    if (loop <= 0 || r->pos < loop) return;
    while (r->pos >= loop) r->pos -= loop;
    r->next = -1;
}

// A pulse that plays nothing: the instrument the unit is not on keeps its place.
static inline void ro_skip(RoPlayer* r, const RoShelf* s) {
    ro_wrap(r, s->loop);
    ++r->pos;
    r->next = -1;
}

// One clock pulse: ends what is due, starts what begins at this pulse, then moves on, round the loop. A slot marked in
// `once` (if given) is passed over the next time it comes round, and the mark goes: a note just recorded ahead of the
// playhead, already heard as it was played.
static inline void ro_pulse(RoPlayer* r, const RoShelf* s, ro_note_fn emit, void* ctx, volatile unsigned char* once = 0) {
    int live = s->live;
    ro_u32 gen = s->gen;
    const RoList* l = &s->list[live];
    ro_wrap(r, s->loop);
    for (int k = 0; k < RO_SOUNDING; ++k)
        if (r->left[k] > 0 && --r->left[k] == 0) emit(ctx, 0, r->pitch[k], 0);
    int n = l->count;
    if (r->next < 0 || r->gen != gen) {
        int lo = 0, hi = n;
        while (lo < hi) {
            int mid = (lo + hi) >> 1;
            if (l->ev[mid].at < r->pos) lo = mid + 1;
            else hi = mid;
        }
        r->next = lo;
        r->gen = gen;
    }
    while (r->next < n && l->ev[r->next].at < r->pos) ++r->next;
    for (; r->next < n && l->ev[r->next].at == r->pos; ++r->next) {
        const RoEvent* e = &l->ev[r->next];
        if (once && once[e->slot]) { once[e->slot] = 0; continue; }
        int pitch = e->pitch, free = -1;
        for (int k = 0; k < RO_SOUNDING; ++k) {
            if (r->left[k] > 0 && r->pitch[k] == pitch) { emit(ctx, 0, pitch, 0); r->left[k] = 0; }
            if (r->left[k] <= 0 && free < 0) free = k;
        }
        if (free < 0) continue;
        emit(ctx, 1, pitch, e->vel);
        r->pitch[free] = pitch;
        r->left[free] = e->dur;
    }
    ++r->pos;
}

// Undo and redo: one line of patterns with a cursor, the patterns as they were before each change and, once undone, the
// one undone from. Each keeps only its notes up to the last in use and its lanes up to the last point, in a pool that
// lets the oldest go when full: twelve steps deep, fewer for the largest patterns. A change of the same kind made within
// a second of the last (a knob turned on) joins it, so a turn undoes in one go; a change that changed nothing is not
// kept.
enum { RO_HISTORY = 12, RO_JOIN_MS = 1000, RO_JOINS = 16, RO_POOL_WORDS = 32768, RO_KEPT_HEAD = 7 };
struct RoHistory {
    ro_u32 pool[RO_POOL_WORDS];
    int from[RO_HISTORY + 3], n, cur, kind;
    ro_u32 at;
};
static_assert(RO_KEPT_HEAD + 3 * RO_NOTES + RO_POINTS / 4 <= RO_POOL_WORDS / 4, "four of the largest patterns fit");

static inline int ro_same(const RoPattern* a, const RoPattern* b) { return ro_same_bytes(a, b, sizeof *a); }

static inline void ro_forget(RoHistory* h) { h->n = h->cur = h->kind = h->from[0] = 0; }

static inline void ro_keep(RoHistory* h, const RoPattern* p) {
    int nn = RO_NOTES, lw = 0;
    while (nn && !p->note[nn - 1].len) --nn;
    for (int l = 0; l < RO_LANES; ++l) {
        int last = ro_lane_last(p, l), w = last < 0 ? 0 : ((last >> 1) + 4) >> 2;
        if (w > lw) lw = w;
    }
    int words = RO_KEPT_HEAD + 3 * nn + 2 * lw, k = h->n > RO_HISTORY ? 1 : 0;
    while (k < h->n && h->from[h->n] - h->from[k] + words > RO_POOL_WORDS) ++k;
    if (k) {
        int gone = h->from[k];
        for (int i = gone; i < h->from[h->n]; ++i) h->pool[i - gone] = h->pool[i];
        for (int i = k; i <= h->n; ++i) h->from[i - k] = h->from[i] - gone;
        h->n -= k;
        h->cur -= k;
    }
    ro_u32* w = h->pool + h->from[h->n];
    w[0] = nn;
    w[1] = lw;
    w[2] = p->bars;
    w[3] = p->loose;
    w[4] = p->swing;
    w[5] = p->swing_grid;
    w[6] = p->first;
    ro_copy(w + RO_KEPT_HEAD, p->note, nn * sizeof *p->note);
    for (int l = 0; l < RO_LANES; ++l) ro_copy(w + RO_KEPT_HEAD + 3 * nn + l * lw, p->lane[l], lw * 4);
    h->from[h->n + 1] = h->from[h->n] + words;
    ++h->n;
}

static inline void ro_load(const RoHistory* h, int i, RoPattern* p) {
    const ro_u32* w = h->pool + h->from[i];
    int nn = w[0], lw = w[1];
    ro_copy(p->note, w + RO_KEPT_HEAD, nn * sizeof *p->note);
    ro_zero(p->note + nn, (RO_NOTES - nn) * sizeof *p->note);
    p->bars = w[2];
    p->loose = w[3];
    p->swing = w[4];
    p->swing_grid = w[5];
    p->first = w[6];
    for (int l = 0; l < RO_LANES; ++l) {
        ro_copy(p->lane[l], w + RO_KEPT_HEAD + 3 * nn + l * lw, lw * 4);
        ro_zero(p->lane[l] + lw * 4, RO_POINTS / 2 - lw * 4);
    }
}

// Called after a change of `kind` with the pattern as it was before (kinds from RO_JOINS up join a run of the same
// kind). Answers 0 when the pattern did not change.
static inline int ro_remember(RoHistory* h, const RoPattern* before, const RoPattern* p, int kind, ro_u32 ms) {
    if (ro_same(before, p)) return 0;
    if (kind < RO_JOINS || kind != h->kind || ms - h->at >= (ro_u32)RO_JOIN_MS) {
        h->n = h->cur;
        ro_keep(h, before);
        h->cur = h->n;
        h->kind = kind;
    }
    h->at = ms;
    return 1;
}

static inline int ro_undo(RoHistory* h, RoPattern* p) {
    if (!h->cur) return 0;
    if (h->cur == h->n) ro_keep(h, p);
    if (!h->cur) return 0;
    ro_load(h, --h->cur, p);
    h->kind = 0;
    return 1;
}

static inline int ro_redo(RoHistory* h, RoPattern* p) {
    if (h->cur + 1 >= h->n) return 0;
    ro_load(h, ++h->cur, p);
    h->kind = 0;
    return 1;
}

// Copy and paste: the notes that start in a bar, their starts kept within the bar; a loose clip holds chosen notes,
// their starts counted from the first one's; a whole clip, every note as it lies.
struct RoClip { RoNote note[RO_NOTES]; int count, whole, loose; };

static inline void ro_clip_add(RoClip* clip, const RoNote* n, int start) {
    RoNote* c = &clip->note[clip->count++];
    *c = *n;
    c->start = start;
}

static inline void ro_copy_bar(const RoPattern* p, int bar, RoClip* clip) {
    clip->count = clip->whole = clip->loose = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* n = &p->note[i];
        if (n->len && n->start / RO_BAR == bar) ro_clip_add(clip, n, n->start - bar * RO_BAR);
    }
}

static inline int ro_put_note(RoPattern* p, const RoNote* n, int start) { return ro_put(p, start, n->len, n->pitch, n->vel, n->off, n->gate); }

// The bar's own notes go, the clip's take their place (as many as there is room for). Answers the notes pasted.
static inline int ro_paste_bar(RoPattern* p, int bar, const RoClip* clip) {
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len && (clip->whole || p->note[i].start / RO_BAR == bar)) ro_drop(p, i);
    int put = 0, at = clip->whole ? 0 : bar * RO_BAR;
    for (int k = 0; k < clip->count; ++k)
        if (ro_put_note(p, &clip->note[k], at + clip->note[k].start) >= 0) ++put;
    return put;
}

static inline void ro_copy_all(const RoPattern* p, RoClip* clip) {
    clip->count = 0;
    clip->whole = 1;
    clip->loose = 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len) ro_clip_add(clip, &p->note[i], p->note[i].start);
}

// Splits the note under (step, pitch) in two at `step`; answers 0 when no note runs across it.
static inline int ro_split(RoPattern* p, int step, int pitch) {
    for (int i = 0; i < RO_NOTES; ++i) {
        RoNote* n = &p->note[i];
        if (!n->len || n->pitch != pitch || step <= n->start || step >= n->start + n->len) continue;
        RoNote was = *n;
        n->len = step - was.start;
        if (ro_put(p, step, was.start + was.len - step, pitch, was.vel, 0, was.gate) < 0) { *n = was; return 0; }
        return 1;
    }
    return 0;
}

// Joins the note under (step, pitch) with the next one on its pitch: it runs on to that note's end, which goes.
static inline int ro_join(RoPattern* p, int step, int pitch) {
    int i = ro_at(p, step, pitch), next = -1;
    if (i < 0) return 0;
    const RoNote* w = &p->note[i];
    for (int k = 0; k < RO_NOTES; ++k) {
        const RoNote* v = &p->note[k];
        if (k == i || !v->len || v->pitch != pitch || v->start < w->start + w->len) continue;
        if (next < 0 || v->start < p->note[next].start) next = k;
    }
    if (next < 0) return 0;
    p->note[i].len = p->note[next].start + p->note[next].len - w->start;
    ro_drop(p, next);
    return 1;
}

// Clears the notes that start in a bar, or (bar -1) every note. Answers how many went.
static inline int ro_clear(RoPattern* p, int bar) {
    int gone = 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len && (bar < 0 || p->note[i].start / RO_BAR == bar)) { ro_drop(p, i); ++gone; }
    return gone;
}

// The note after (dir 1) or before (dir -1) the place (step, pitch), in order of start then pitch, round the pattern;
// -1 when there is none.
static inline int ro_next(const RoPattern* p, int step, int pitch, int dir) {
    int here = step * 128 + pitch, best = -1, best_d = 0, round = -1, round_d = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* n = &p->note[i];
        if (!n->len) continue;
        int d = (n->start * 128 + n->pitch - here) * dir;
        if (d > 0 && (best < 0 || d < best_d)) { best = i; best_d = d; }
        if (d <= 0 && (round < 0 || d < round_d)) { round = i; round_d = d; }
    }
    return best >= 0 ? best : round;
}

// Notes chosen to change or move together, by slot.
struct RoGrab { ro_u32 held[(RO_NOTES + 31) >> 5]; int count; };

static inline int ro_held(const RoGrab* g, int i) { return (int)(g->held[i >> 5] >> (i & 31) & 1u); }

static inline void ro_hold(RoGrab* g, int i) {
    if (ro_held(g, i)) return;
    g->held[i >> 5] |= 1u << (i & 31);
    ++g->count;
}

static inline void ro_let_go(RoGrab* g, int i) {
    if (!ro_held(g, i)) return;
    g->held[i >> 5] &= ~(1u << (i & 31));
    --g->count;
}

static inline void ro_let_all_go(RoGrab* g) {
    for (int k = 0; k < (RO_NOTES + 31) >> 5; ++k) g->held[k] = 0;
    g->count = 0;
}

// Lets go of the slots whose notes went, so a note put there later isn't held.
static inline void ro_let_gone_go(const RoPattern* p, RoGrab* g) {
    for (int i = 0; i < RO_NOTES; ++i)
        if (!p->note[i].len) ro_let_go(g, i);
}

// The held notes in time order, into `out` (room for RO_NOTES, with `room` as many again beside). Answers how many.
static inline int ro_in_order(const RoPattern* p, const RoGrab* g, ro_u32* out, ro_u32* room) {
    int n = 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len && ro_held(g, i)) out[n++] = (ro_u32)p->note[i].start << 10 | (ro_u32)i;
    ro_u32* sorted = ro_sort(out, room, n);
    for (int k = 0; k < n; ++k) out[k] = sorted[k] & 1023u;
    return n;
}

// The held notes into a loose clip and out of the pattern. Answers how many.
static inline int ro_lift_held(RoPattern* p, RoGrab* g, RoClip* clip) {
    int first = RO_STEPS;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len && ro_held(g, i) && p->note[i].start < first) first = p->note[i].start;
    clip->count = clip->whole = 0;
    clip->loose = 1;
    for (int i = 0; i < RO_NOTES; ++i) {
        if (!p->note[i].len || !ro_held(g, i)) continue;
        ro_clip_add(clip, &p->note[i], p->note[i].start - first);
        ro_drop(p, i);
    }
    ro_let_all_go(g);
    return clip->count;
}

// A loose clip dropped with its first note at `step`, over nothing; notes past the last bar are left out. Answers the
// notes put and, through `last`, the latest end.
static inline int ro_paste_at(RoPattern* p, int step, const RoClip* clip, int* last) {
    int put = 0;
    *last = step;
    for (int k = 0; k < clip->count; ++k) {
        const RoNote* n = &clip->note[k];
        int s = step + n->start;
        if (s >= RO_STEPS || ro_put_note(p, n, s) < 0) continue;
        ++put;
        if (s + n->len > *last) *last = s + n->len;
    }
    return put;
}

// The notes starting from `from` up to `to` (not in), from pitch `low` to `high`: all chosen, or, when they all were, all
// let go. Answers how many notes there are.
static inline int ro_choose(const RoPattern* p, RoGrab* g, int from, int to, int low, int high) {
    int n = 0, all = 1;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* w = &p->note[i];
        if (!w->len || w->start < from || w->start >= to || w->pitch < low || w->pitch > high) continue;
        ++n;
        all &= ro_held(g, i);
    }
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* w = &p->note[i];
        if (!w->len || w->start < from || w->start >= to || w->pitch < low || w->pitch > high) continue;
        if (all) ro_let_go(g, i);
        else ro_hold(g, i);
    }
    return n;
}

// Moves the held notes by steps and pitches, as far as the edges let them all go; answers through the two what moved.
static inline int ro_shift(RoPattern* p, const RoGrab* g, int* steps, int* pitches) {
    int first = RO_STEPS, last = -1, low = 128, high = -1;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* n = &p->note[i];
        if (!n->len || !ro_held(g, i)) continue;
        if (n->start < first) first = n->start;
        if (n->start > last) last = n->start;
        if (n->pitch < low) low = n->pitch;
        if (n->pitch > high) high = n->pitch;
    }
    *steps = last < 0 ? 0 : ro_pick(*steps, -first, RO_STEPS - 1 - last);
    *pitches = last < 0 ? 0 : ro_pick(*pitches, -low, 127 - high);
    if (!*steps && !*pitches) return 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len && ro_held(g, i)) {
            p->note[i].start += *steps;
            p->note[i].pitch = (unsigned char)(p->note[i].pitch + *pitches);
        }
    return 1;
}

// The held notes' velocities moved by `d`, and gates by `gates`, each kept in its range. Answers 0 when none changed.
static inline int ro_reshape(RoPattern* p, const RoGrab* g, int d, int gates) {
    int changed = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        RoNote* n = &p->note[i];
        if (!n->len || !ro_held(g, i)) continue;
        int v = ro_pick(n->vel + d, 1, 127), t = ro_pick(n->gate + gates, 1, RO_GATE);
        changed |= v != n->vel || t != n->gate;
        n->vel = (unsigned char)v;
        n->gate = (unsigned char)t;
    }
    return changed;
}

// A length moved `d` steps of the grid `unit` (a power of two), onto the grid: one off it goes to the grid's next step.
static inline int ro_snap_len(int len, int d, int unit) {
    int on = d > 0 ? len & ~(unit - 1) : (len + unit - 1) & ~(unit - 1);
    return ro_pick(on + d * unit, unit, RO_STEPS);
}

// The held notes' lengths moved `d` steps of the grid, each onto it. Answers 0 when none changed.
static inline int ro_relength(RoPattern* p, const RoGrab* g, int d, int unit) {
    int changed = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        RoNote* n = &p->note[i];
        if (!n->len || !ro_held(g, i)) continue;
        int l = ro_snap_len(n->len, d, unit);
        changed |= l != n->len;
        n->len = l;
    }
    return changed;
}

// Puts the held notes down: one that lands where another starts on its pitch takes its place. Answers the latest end.
static inline int ro_settle(RoPattern* p, const RoGrab* g) {
    int last = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* w = &p->note[i];
        if (!w->len || !ro_held(g, i)) continue;
        if (w->start + w->len > last) last = w->start + w->len;
        for (int k = 0; k < RO_NOTES; ++k) {
            const RoNote* v = &p->note[k];
            if (v->len && !ro_held(g, k) && v->start == w->start && v->pitch == w->pitch) ro_drop(p, k);
        }
    }
    return last;
}

// A note or notes ending at `end` (in 64ths) past the loop stretch it, a bar at a time; its first bar stays.
static inline void ro_reach(RoPattern* p, int end) {
    int first = ro_first(p), bars = (end + RO_BAR - 1) / RO_BAR - first;
    if (bars > p->bars) p->bars = ro_pick(bars, 1, RO_BARS_MOST - first);
}

// The loop played twice: its bars and lane points copied after it (as many as fit), over what lay there. Answers 0
// when it can grow no more.
static inline int ro_double(RoPattern* p) {
    int first = ro_first(p), bars = ro_bars(p), most = RO_BARS_MOST - first, to = bars * 2 > most ? most : bars * 2;
    if (to == bars) return 0;
    int base = first * RO_BAR, from = bars * RO_BAR, span = (to - bars) * RO_BAR;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len && p->note[i].start >= base + from && p->note[i].start < base + from + span) ro_drop(p, i);
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len && p->note[i].start >= base && p->note[i].start < base + span) ro_put_note(p, &p->note[i], p->note[i].start + from);
    for (int l = 0; l < RO_LANES; ++l)
        for (int k = 0; k < span / RO_POINT; ++k) ro_set_point(p, l, (base + from) / RO_POINT + k, ro_point(p, l, base / RO_POINT + k));
    p->bars = to;
    return 1;
}

// Every note onto its start for good: the played timing goes. Answers 0 when there was none.
static inline int ro_snap_feel(RoPattern* p) {
    int changed = 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i].len && p->note[i].off) { p->note[i].off = 0; changed = 1; }
    return changed;
}

// Shapes on the chosen notes, `order` their slots in time order (from ro_in_order). A ramp leaves the first note as it
// is and moves the last by `d` steps (gates by 2, velocities by 10), the ones between along the curve.
enum { RO_STUTTER, RO_CHOKE, RO_SWELL, RO_FADE, RO_ACCENT, RO_GALLOP, RO_STACCATO, RO_BUILD, RO_SHAPES };

// Splits each chosen note longer than `step` into notes `step` long (the last what's left over), all of them chosen.
// Answers 0 when the pattern filled up on the way (the caller puts the pattern back).
static inline int ro_slice(RoPattern* p, RoGrab* g, int step) {
    for (int i = 0; i < RO_NOTES; ++i) {
        RoNote* n = &p->note[i];
        if (!n->len || !ro_held(g, i) || n->len <= step) continue;
        int len = n->len;
        n->len = step;
        for (int at = step; at < len; at += step) {
            int k = ro_put(p, n->start + at, len - at < step ? len - at : step, n->pitch, n->vel, 0, n->gate);
            if (k < 0) return 0;
            ro_hold(g, k);
        }
    }
    return 1;
}

// Build: a note's length in four quarters, played as 1, 2, 4 and 8 even notes (at least a step long), so they come
// closer together. Where piece j of quarter q starts, `len` into the note; j = 2^q is the quarter's end.
static inline int ro_build_edge(int len, int q, int j) {
    int from = (len * q) >> 2, to = (len * (q + 1)) >> 2;
    return from + (((to - from) * j) >> q);
}

// The piece starting `off` into a note `len` long: its length, or 0 when none starts there.
static inline int ro_build_piece(int len, int off) {
    for (int q = 0; q < 4; ++q)
        for (int j = 0; j < 1 << q; ++j) {
            int a = ro_build_edge(len, q, j), b = ro_build_edge(len, q, j + 1);
            if (a == off && b > a) return b - a;
        }
    return 0;
}

static inline int ro_build_count(int len) {
    int m = 0;
    for (int q = 0; q < 4; ++q)
        for (int j = 0; j < 1 << q; ++j) m += ro_build_edge(len, q, j + 1) > ro_build_edge(len, q, j);
    return m;
}

// Builds each note of `order`, the pieces all chosen. Answers 0 when the pattern filled up on the way.
static inline int ro_build(RoPattern* p, RoGrab* g, const ro_u32* order, int n) {
    for (int k = 0; k < n; ++k) {
        RoNote o = p->note[order[k]];
        for (int q = 0; q < 4; ++q)
            for (int j = 0; j < 1 << q; ++j) {
                int a = ro_build_edge(o.len, q, j), b = ro_build_edge(o.len, q, j + 1);
                if (b <= a) continue;
                if (!a) { p->note[order[k]].len = b; continue; }
                int i = ro_put(p, o.start + a, b - a, o.pitch, o.vel, 0, o.gate);
                if (i < 0) return 0;
                ro_hold(g, i);
            }
    }
    return 1;
}

// Where the k-th of n lands on a ramp `span` long: in a straight line, or eased in (slow, then fast) when `curve` is
// below 0, eased out above.
static inline int ro_curve(int k, int n, int span, int curve) {
    if (n < 2) return 0;
    int f = ro_round_div(k << 10, n - 1);
    if (curve < 0) f = (f * f) >> 10;
    if (curve > 0) f = 1024 - (((1024 - f) * (1024 - f)) >> 10);
    return ro_round_div(span * f, 1024);
}

static inline void ro_shape_one(int shape, int k, int n, int start, int curve, int* gate, int* vel) {
    if (shape == RO_STUTTER) *gate = 1 + ro_curve(k, n, 11, curve);
    if (shape == RO_CHOKE) *gate = RO_GATE - ro_curve(k, n, 11, curve);
    if (shape == RO_SWELL || shape == RO_BUILD) *vel = 30 + ro_curve(k, n, 97, curve);
    if (shape == RO_FADE) *vel = 127 - ro_curve(k, n, 97, curve);
    if (shape == RO_ACCENT) *vel = start & 15 ? 64 : 120;
    if (shape == RO_GALLOP) *gate = k - 3 * (int)ro_udiv((ro_u32)k, 3u) ? 4 : RO_GATE;
    if (shape == RO_STACCATO) *gate = 4;
}

static inline void ro_shape(RoPattern* p, const ro_u32* order, int n, int shape, int curve) {
    for (int k = 0; k < n; ++k) {
        RoNote* w = &p->note[order[k]];
        int gate = w->gate, vel = w->vel;
        ro_shape_one(shape, k, n, w->start, curve, &gate, &vel);
        w->gate = (unsigned char)gate;
        w->vel = (unsigned char)vel;
    }
}

static inline void ro_gate_ramp(RoPattern* p, const ro_u32* order, int n, int d, int curve) {
    for (int k = 0; k < n; ++k) {
        RoNote* w = &p->note[order[k]];
        w->gate = (unsigned char)ro_pick(w->gate + ro_curve(k, n, d * 2, curve), 1, RO_GATE);
    }
}

static inline void ro_vel_ramp(RoPattern* p, const ro_u32* order, int n, int d, int curve) {
    for (int k = 0; k < n; ++k) {
        RoNote* w = &p->note[order[k]];
        w->vel = (unsigned char)ro_pick(w->vel + ro_curve(k, n, d * 10, curve), 1, 127);
    }
}

// The pattern a roll before version 5 kept in the tape, {"v":2,"bars":B,"feel":"LSG","n":"...","o":"..."}: five
// characters a note (start and length in 32nds, pitch, velocity, URL-safe base64), then one a note for its played
// timing. Answers the notes read, into an empty pattern.
static inline int ro_digit(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-') return 62;
    if (c == '_') return 63;
    return -1;
}

static inline int ro_find(const char* text, int len, const char* key) {   // just past "key":
    for (int at = 0; at < len; ++at) {
        int k = 0;
        while (key[k] && at + k < len && text[at + k] == key[k]) ++k;
        if (!key[k]) return at + k;
    }
    return -1;
}

static inline int ro_read_old(RoPattern* p, const char* text, int len) {
    ro_empty(p);
    int f = ro_find(text, len, "\"feel\":\"");
    if (f >= 0 && f + 3 <= len) {
        int l = ro_digit(text[f]), w = ro_digit(text[f + 1]), g = ro_digit(text[f + 2]);
        if (l >= 0 && l <= RO_LOOSE_MOST) p->loose = l;
        if (w >= 0 && w <= RO_SWING_MOST) p->swing = w;
        p->swing_grid = g == 1;
    }
    int b = ro_find(text, len, "\"bars\":");
    if (b >= 0 && b < len && text[b] >= '1' && text[b] <= '8') p->bars = text[b] - '0';
    int at = ro_find(text, len, "\"n\":\""), o = ro_find(text, len, "\"o\":\""), got = 0;
    while (at >= 0 && at + 5 <= len && got < 160) {
        ro_u32 w = 0;
        int ok = 1;
        for (int k = 0; k < 5; ++k) {
            int d = ro_digit(text[at + k]);
            if (d < 0) { ok = 0; break; }
            w = w << 6 | (ro_u32)d;
        }
        if (!ok) break;
        int off = o >= 0 && o + got < len && ro_digit(text[o + got]) >= 0 ? ro_digit(text[o + got]) + RO_OFF_LOW : 0;
        ro_put(p, (int)(w >> 22 & 255u) * 2, ((int)(w >> 14 & 255u) + 1) * 2, (int)(w >> 7 & 127u), (int)(w & 127u) + 1, off);
        ++got;
        at += 5;
    }
    return got;
}

// .mid files: type 0, 96 pulses a beat, the notes where they were played (swing and quantize left out), at their
// written length. Roll's own extras ride in a sequencer-specific event that other apps pass over: the loop's bars,
// the feel, each note's gate, how its start sits on the 64ths and its played timing, in the order of the note-ons,
// the lanes and the loop's first bar (files without it start at the first bar). The file holds the notes up to the
// loop's end. A file another app changed reads its notes onto the nearest 64th, at full gate.
enum { RO_MID_ROOM = 65536, RO_MID_READ_MOST = 262144, RO_EXTRA_VERSION = 1 };

static inline int ro_var(unsigned char* o, int at, ro_u32 v) {   // a MIDI variable-length number
    unsigned char b[5];
    int k = 0;
    do { b[k++] = (unsigned char)(v & 127u); v >>= 7; } while (v && k < 5);
    while (k > 1) o[at++] = (unsigned char)(b[--k] | 128u);
    o[at++] = b[0];
    return at;
}

static inline int ro_word(unsigned char* o, int at, ro_u32 v, int bytes) {
    while (bytes--) o[at++] = (unsigned char)(v >> (bytes * 8));
    return at;
}

static inline ro_u32 ro_get(const unsigned char* b, int at, int bytes) {
    ro_u32 v = 0;
    while (bytes--) v = v << 8 | b[at++];
    return v;
}

static inline ro_u32 ro_hash(ro_u32 h, int at, int pitch) { return (h * 31u + (ro_u32)at) * 31u + (ro_u32)pitch; }

// Writes the pattern into `out` (RO_MID_ROOM), with `us` the microseconds a beat; `room` is 2 x RO_NOTES words of
// scratch beside `keys` (as many again). Answers the bytes.
static inline int ro_mid_write(const RoPattern* p, unsigned char* out, ro_u32 us, ro_u32* keys, ro_u32* room) {
    int first = ro_first(p), steps = (first + ro_bars(p)) * RO_BAR, loop = steps * RO_UNIT, n = 0;
    ro_u32* ends = keys + RO_NOTES;
    for (int i = 0; i < RO_NOTES; ++i) {
        const RoNote* w = &p->note[i];
        if (!w->len || w->start >= steps) continue;
        int at = ro_pick(w->start * RO_UNIT + w->off, 0, loop - 1);
        keys[n] = (ro_u32)at << 10 | (ro_u32)i;
        ends[n++] = (ro_u32)(at + w->len * RO_UNIT) << 10 | (ro_u32)i;
    }
    ro_u32* on = ro_sort(keys, room, n);
    ro_u32* off = ro_sort(ends, room + RO_NOTES, n);
    static const unsigned char head[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 0};
    int at = 0;
    for (unsigned i = 0; i < sizeof head; ++i) out[at++] = head[i];
    out[at++] = 0; out[at++] = 0xff; out[at++] = 0x51; out[at++] = 3;
    at = ro_word(out, at, us, 3);
    int lanes[RO_LANES], extra = 19 + n * 3;
    for (int l = 0; l < RO_LANES; ++l) {
        lanes[l] = ro_lane_last(p, l) + 1;
        extra += 2 + ((lanes[l] + 1) >> 1);
    }
    out[at++] = 0; out[at++] = 0xff; out[at++] = 0x7f;
    at = ro_var(out, at, (ro_u32)extra);
    ro_u32 hash = 0;
    for (int k = 0; k < n; ++k) hash = ro_hash(hash, (int)(on[k] >> 10), p->note[on[k] & 1023u].pitch);
    out[at++] = 0x7d; out[at++] = 'r'; out[at++] = 'o'; out[at++] = 'l'; out[at++] = 'l'; out[at++] = RO_EXTRA_VERSION;
    at = ro_word(out, at, (ro_u32)ro_pick(p->bars, 1, RO_BARS_MOST), 2);
    out[at++] = (unsigned char)p->loose; out[at++] = (unsigned char)p->swing; out[at++] = (unsigned char)(p->swing_grid ? 1 : 0);
    at = ro_word(out, at, (ro_u32)n, 2);
    at = ro_word(out, at, hash, 4);
    for (int k = 0; k < n; ++k) {
        const RoNote* w = &p->note[on[k] & 1023u];
        out[at++] = w->gate;
        out[at++] = (unsigned char)(w->start * RO_UNIT - (int)(on[k] >> 10) + 64);
        out[at++] = (unsigned char)(w->off + 64);
    }
    for (int l = 0; l < RO_LANES; ++l) {
        at = ro_word(out, at, (ro_u32)lanes[l], 2);
        for (int k = 0; k < (lanes[l] + 1) >> 1; ++k) out[at++] = p->lane[l][k];
    }
    at = ro_word(out, at, (ro_u32)first, 2);
    ro_u32 last = 0;
    for (int a = 0, b = 0; a < n || b < n;) {
        int end = b < n && (a >= n || (off[b] >> 10) <= (on[a] >> 10));   // an end before a start at one time
        ro_u32 k = end ? off[b++] : on[a++], t = k >> 10;
        const RoNote* w = &p->note[k & 1023u];
        at = ro_var(out, at, t - last);
        last = t;
        out[at++] = end ? 0x80 : 0x90;
        out[at++] = w->pitch;
        out[at++] = end ? 64 : w->vel;
    }
    at = ro_var(out, at, (ro_u32)loop > last ? (ro_u32)loop - last : 0u);
    out[at++] = 0xff; out[at++] = 0x2f; out[at++] = 0;
    ro_word(out, 18, (ro_u32)(at - 22), 4);
    return at;
}

// Reads a .mid file's notes, every track and channel, into an empty pattern; `room` is 3 x RO_NOTES words of scratch.
// Answers the notes, or less than 0: -2 not a .mid file, -3 timing not in beats. `cut` says what was left out: 1 notes
// past the last bar, 2 notes past RO_NOTES.
static inline int ro_mid_read(RoPattern* p, const unsigned char* mid, int got, ro_u32* room, int* cut) {
    if (got < 14 || mid[0] != 'M' || mid[1] != 'T' || mid[2] != 'h' || mid[3] != 'd') return -2;
    ro_u32 div = ro_get(mid, 12, 2);
    if (!div || div & 0x8000u) return -3;
    ro_empty(p);
    *cut = 0;
    ro_u32* at_of = room;
    ro_u32* what = room + RO_NOTES;
    ro_u32* len_of = room + 2 * RO_NOTES;
    int began[128], n = 0, extra = -1, extra_len = 0;
    ro_u32 head = ro_get(mid, 4, 4);
    if (head > (ro_u32)got - 8u) return -2;
    int at = 8 + (int)head;
    while (at + 8 <= got) {
        ro_u32 size = ro_get(mid, at + 4, 4);
        int end = size > (ro_u32)(got - at - 8) ? got : at + 8 + (int)size, track = mid[at] == 'M' && mid[at + 1] == 'T' && mid[at + 2] == 'r' && mid[at + 3] == 'k';
        at += 8;
        ro_u32 t = 0, status = 0;
        for (int k = 0; k < 128; ++k) began[k] = -1;
        while (track && at < end) {
            ro_u32 d = 0;
            for (int k = 0; k < 4 && at < end; ++k) { ro_u32 b = mid[at++]; d = d << 7 | (b & 127u); if (!(b & 128u)) break; }
            t += d;
            if (t > 0x1000000u) t = 0x1000000u;
            ro_u32 b = at < end ? mid[at] : 0;
            if (b & 0x80u) { status = b; ++at; }
            if (status == 0xffu || status == 0xf0u || status == 0xf7u) {   // a meta event or sysex
                ro_u32 type = status == 0xffu && at < end ? mid[at++] : 0, len = 0;
                for (int k = 0; k < 4 && at < end; ++k) { ro_u32 c = mid[at++]; len = len << 7 | (c & 127u); if (!(c & 128u)) break; }
                if (type == 0x7fu && len >= 6 && at + (int)len <= end && mid[at] == 0x7d && mid[at + 1] == 'r' && mid[at + 2] == 'o' &&
                    mid[at + 3] == 'l' && mid[at + 4] == 'l' && mid[at + 5] == RO_EXTRA_VERSION) { extra = at + 6; extra_len = (int)len - 6; }
                at += (int)len;
                status = 0;
                continue;
            }
            ro_u32 kind = status & 0xf0u, a = at < end ? mid[at] & 127u : 0, v = at + 1 < end ? mid[at + 1] & 127u : 0;
            at += kind == 0xc0u || kind == 0xd0u ? 1 : 2;
            if (!kind) break;
            ro_u32 pulse = ro_udiv(t * 96u, div);
            if (pulse > 0x7ffffu) pulse = 0x7ffffu;
            int on = kind == 0x90u && v;
            if ((on || kind == 0x80u || kind == 0x90u) && began[a] >= 0) {   // an end, or a new start on a sounding pitch
                len_of[began[a]] = pulse - at_of[began[a]];
                began[a] = -1;
            }
            if (!on) continue;
            if (n == RO_NOTES) { *cut |= 2; continue; }
            at_of[n] = pulse;
            what[n] = a | v << 7;
            len_of[n] = 0xffffffffu;
            began[a] = n++;
        }
        for (int k = 0; k < 128; ++k)
            if (began[k] >= 0) {
                ro_u32 stop = ro_udiv(t * 96u, div);
                len_of[began[k]] = stop > at_of[began[k]] ? stop - at_of[began[k]] : (ro_u32)RO_UNIT;
            }
        at = end;
    }
    ro_u32 hash = 0;
    for (int k = 0; k < n; ++k) hash = ro_hash(hash, (int)at_of[k], (int)(what[k] & 127u));
    int notes_ok = 0, lanes_at = -1, bars = 0, first = 0;
    if (extra >= 0 && extra_len >= 11) {
        bars = (int)ro_get(mid, extra, 2);
        p->loose = ro_pick(mid[extra + 2], 0, RO_LOOSE_MOST);
        p->swing = ro_pick(mid[extra + 3], 0, RO_SWING_MOST);
        p->swing_grid = mid[extra + 4] == 1;
        int count = (int)ro_get(mid, extra + 5, 2);
        notes_ok = count == n && ro_get(mid, extra + 7, 4) == hash && extra_len >= 11 + 3 * n;
        lanes_at = extra + 11 + 3 * count;
        if (lanes_at > extra + extra_len) lanes_at = -1;
    }
    int last = 0;
    for (int k = 0; k < n; ++k) {
        int pulse = (int)at_of[k], len = len_of[k] == 0xffffffffu ? RO_UNIT : (int)len_of[k], start, off = 0, gate = RO_GATE;
        if (notes_ok) {
            const unsigned char* e = &mid[extra + 11 + 3 * k];
            gate = ro_pick(e[0], 1, RO_GATE);
            start = (int)ro_udiv((ro_u32)(pulse + e[1] - 64), RO_UNIT);
            off = e[2] - 64;
        } else {
            start = (int)ro_udiv((ro_u32)pulse + (RO_UNIT >> 1), RO_UNIT);
            off = pulse - start * RO_UNIT;
        }
        if (start >= RO_STEPS) { *cut |= 1; continue; }
        RoNote* w = &p->note[k];
        w->start = start;
        w->len = ro_pick((int)ro_udiv((ro_u32)len + (RO_UNIT >> 1), RO_UNIT), 1, RO_STEPS);
        w->pitch = (unsigned char)(what[k] & 127u);
        w->vel = (unsigned char)ro_pick((int)(what[k] >> 7), 1, 127);
        w->gate = (unsigned char)gate;
        w->off = (signed char)ro_pick(off, RO_OFF_LOW, RO_OFF_HIGH);
        if (start / RO_BAR + 1 > last) last = start / RO_BAR + 1;
    }
    int a = lanes_at, l = 0;
    for (; l < RO_LANES && a >= 0 && a + 2 <= extra + extra_len; ++l) {
        int points = ro_pick((int)ro_get(mid, a, 2), 0, RO_POINTS), bytes = (points + 1) >> 1;
        a += 2;
        if (a + bytes > extra + extra_len) break;
        for (int k = 0; k < bytes; ++k) p->lane[l][k] = mid[a + k];
        a += bytes;
    }
    if (bars > 0 && l == RO_LANES && a + 2 <= extra + extra_len) first = (int)ro_get(mid, a, 2);
    p->bars = ro_pick(bars > 0 ? bars : last, 1, RO_BARS_MOST);
    p->first = ro_pick(first, 0, RO_BARS_MOST - p->bars);
    return ro_count(p);
}
