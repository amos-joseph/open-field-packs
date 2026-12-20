#include "../roll_core.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

struct Event { int pulse, on, pitch, vel; };
static std::vector<Event> events;
static int now;
static void record(void*, int on, int pitch, int vel) { events.push_back({now, on, pitch, vel}); }
static RoShelf shelf;
static RoPattern* fresh(RoPattern* p, int bars) { ro_empty(p); p->bars = bars; return p; }
static void play(RoPlayer* r, const RoPattern* p, int from, int to, volatile unsigned char* once = 0) {
    ro_publish(&shelf, p);
    for (now = from; now < to; ++now) ro_pulse(r, &shelf, record, 0, once);
}
static std::vector<Event> starts() { std::vector<Event> s; for (auto& e : events) if (e.on) s.push_back(e); return s; }
static int ends_at(int pitch, int after) { for (auto& e : events) if (!e.on && e.pitch == pitch && e.pulse > after) return e.pulse; return -1; }

int main() {
    static RoPattern p, q, f, g;
    static RoHistory hist;
    static RoClip clip;
    static RoGrab grab;
    static ro_u32 keys[2 * RO_NOTES], room[3 * RO_NOTES];
    static unsigned char mid[RO_MID_ROOM];

    fresh(&p, 1);
    ro_put(&p, 0, 16, 60, 100);
    ro_put(&p, 16, 4, 64, 90);
    ro_put(&p, 60, 8, 67, 80);
    assert(ro_at(&p, 10, 60) == 0 && ro_at(&p, 16, 60) < 0 && ro_at(&p, 18, 64) >= 0);
    {
        RoPlayer r = {};
        play(&r, &p, 0, 2 * 384);
        auto on = starts();
        printf("one bar, three notes, two times round: %zu starts\n", on.size());
        assert(on.size() == 6);
        assert(on[0].pulse == 0 && on[0].pitch == 60 && on[0].vel == 100);
        assert(on[1].pulse == 96 && on[1].pitch == 64);
        assert(on[2].pulse == 360 && on[2].pitch == 67);
        assert(on[3].pulse == 384 && on[3].pitch == 60);
        assert(ends_at(60, 0) == 16 * 6 - 3 && "a full gate ends a little before its length so a retrigger is clean");
        assert(ends_at(67, 360) > 384 && "a note held over the loop's end still ends");
    }
    puts("notes start on time, end before their length, and loop");

    events.clear();
    fresh(&p, 1);
    ro_put(&p, 0, 64, 60, 100);
    ro_put(&p, 8, 2, 60, 100);
    {
        RoPlayer r = {};
        play(&r, &p, 0, 60);
        assert(events.size() >= 3 && events[0].on && !events[1].on && events[1].pulse == 48 && events[2].on && events[2].pulse == 48);
        ro_stop(&r, record, 0);
        int still = 0;
        for (int k = 0; k < RO_SOUNDING; ++k) still += r.left[k] > 0;
        assert(r.pos == 0 && still == 0);
    }
    puts("a note that starts on a sounding pitch ends it first");

    events.clear();
    fresh(&p, 1);
    int a = ro_put(&p, 0, 16, 60, 100, 0, 6), b = ro_put(&p, 16, 16, 62, 100, 0, 1);
    ro_put(&p, 32, 16, 64, 100);
    {
        RoPlayer r = {};
        play(&r, &p, 0, 384);
        assert(ends_at(60, 0) == 48 && "a gate of 6 twelfths sounds half the length");
        assert(ends_at(62, 96) == 96 + 8 && "a gate of 1 twelfth sounds a twelfth");
        ro_set_point(&p, RO_LANE_GATE, 8, 6);
        ro_set_point(&p, RO_LANE_VEL, 8, 3);
        events.clear();
        play(&r, &p, 384, 768);
        assert(ends_at(64, 384 + 192) == 384 + 192 + 48 && "the gate lane scales a full gate by half");
        for (auto& e : starts()) if (e.pitch == 64) assert(e.vel == 25 && "the velocity lane scales the velocity");
        for (auto& e : starts()) if (e.pitch == 60) assert(e.vel == 100 && "a note under no point plays as written");
    }
    (void)a; (void)b;
    puts("gates and lanes shape how long and how loud notes play");

    {
        fresh(&p, 1);
        ro_set_point(&p, RO_LANE_GATE, 0, 0);
        ro_set_point(&p, RO_LANE_GATE, 1, 12);
        assert(ro_point(&p, RO_LANE_GATE, 0) == 0 && ro_point(&p, RO_LANE_GATE, 1) == 12 && ro_point(&p, RO_LANE_GATE, 2) < 0);
        ro_set_point(&p, RO_LANE_GATE, 0, -1);
        assert(ro_point(&p, RO_LANE_GATE, 0) < 0 && ro_point(&p, RO_LANE_GATE, 1) == 12 && ro_lane_last(&p, RO_LANE_GATE) == 1);
        ro_set_point(&p, RO_LANE_VEL, 3, 0);
        ro_set_point(&p, RO_LANE_VEL, 9, 12);
        assert(ro_ramp(&p, RO_LANE_VEL, 9) && ro_point(&p, RO_LANE_VEL, 6) == 6 && ro_point(&p, RO_LANE_VEL, 4) == 2 && ro_point(&p, RO_LANE_VEL, 2) < 0);
        assert(!ro_ramp(&p, RO_LANE_VEL, 3) && "no point before the first");
        assert(ro_point(&p, RO_LANE_GATE, RO_POINTS) < 0 && ro_point(&p, RO_LANE_GATE, -1) < 0);
    }
    puts("lane points set, clear and ramp");

    {
        fresh(&q, 2);
        static RoPattern was;
        auto change = [&](int kind, unsigned ms, auto fn) { ro_copy(&was, &q, sizeof q); fn(); return ro_remember(&hist, &was, &q, kind, ms); };
        ro_forget(&hist);
        change(1, 0, [&] { ro_put(&q, 0, 4, 60, 100); });
        change(1, 100, [&] { ro_put(&q, 8, 4, 62, 100); });
        int i = ro_at(&q, 8, 62);
        for (int k = 0; k < 5; ++k) change(RO_JOINS, 200 + k * 100, [&] { q.note[i].len = 5 + k; });
        assert(q.note[i].len == 9);
        assert(ro_undo(&hist, &q) && ro_count(&q) == 2 && q.note[ro_at(&q, 8, 62)].len == 4 && "a knob turned on undoes in one go");
        assert(ro_undo(&hist, &q) && ro_count(&q) == 1);
        assert(ro_undo(&hist, &q) && ro_count(&q) == 0);
        assert(!ro_undo(&hist, &q) && "nothing more to undo");
        assert(ro_redo(&hist, &q) && ro_count(&q) == 1);
        assert(!change(1, 4000, [&] { ro_split(&q, 0, 70); }) && hist.n - hist.cur - 1 == 2 && "a change that changed nothing is not kept, and redo stays");
        assert(ro_redo(&hist, &q) && ro_count(&q) == 2);
        change(1, 5000, [&] { ro_put(&q, 16, 4, 64, 100); });
        assert(!ro_redo(&hist, &q) && "a new change forgets what could be redone");
        for (int k = 0; k < 30; ++k) change(1, 6000 + k, [&] { ro_put(&q, 20 + k, 1, 40, 100); });
        int undone = 0;
        while (ro_undo(&hist, &q)) ++undone;
        assert(undone == RO_HISTORY && ro_count(&q) == 3 + 30 - RO_HISTORY && "the history keeps the last twelve");
        int redone = 0;
        while (ro_redo(&hist, &q)) ++redone;
        assert(redone == RO_HISTORY && ro_count(&q) == 33);
    }
    puts("undo and redo step through changes, a knob turn as one");

    {
        fresh(&q, RO_BARS_MOST);
        static RoPattern was, first;
        for (int k = 0; k < RO_NOTES; ++k) ro_put(&q, k * 60, 4, 40 + k % 40, 1 + k % 127);
        for (int k = 0; k < RO_POINTS; k += 7) ro_set_point(&q, k & 1, k, k % 13);
        ro_copy(&first, &q, sizeof q);
        ro_forget(&hist);
        for (int k = 0; k < 10; ++k) {
            ro_copy(&was, &q, sizeof q);
            ro_set_point(&q, RO_LANE_VEL, RO_POINTS - 1 - k, 5);
            assert(ro_remember(&hist, &was, &q, 1, 100 * k));
        }
        int undone = 0;
        while (ro_undo(&hist, &q)) ++undone;
        assert(undone >= 3 && undone < 10 && "the largest patterns keep fewer steps");
        assert(ro_point(&q, RO_LANE_VEL, RO_POINTS - 1 - undone) == 5 && ro_point(&q, RO_LANE_VEL, RO_POINTS - 1) == 5);
        while (ro_redo(&hist, &q)) --undone;
        assert(!undone && ro_point(&q, RO_LANE_VEL, RO_POINTS - 10) == 5);

        fresh(&q, 4);
        ro_put(&q, 0, 4, 60, 100);
        ro_put(&q, 8, 4, 62, 100);
        ro_set_point(&q, RO_LANE_GATE, 20, 3);
        ro_copy(&first, &q, sizeof q);
        ro_forget(&hist);
        ro_copy(&was, &q, sizeof q);
        ro_drop(&q, ro_at(&q, 8, 62));
        ro_set_point(&q, RO_LANE_GATE, 20, -1);
        q.swing = 6;
        assert(ro_remember(&hist, &was, &q, 1, 0) && ro_undo(&hist, &q) && ro_same(&q, &first) && "a kept pattern comes back whole");
        assert(ro_redo(&hist, &q) && ro_count(&q) == 1 && ro_point(&q, RO_LANE_GATE, 20) < 0 && q.swing == 6);
    }
    puts("the history keeps patterns small, and fewer when large");

    {
        fresh(&q, 4);
        ro_put(&q, 6, 4, 60, 90, 3, 5); ro_put(&q, 40, 8, 64, 70); ro_put(&q, 66, 2, 67, 100);
        ro_copy_bar(&q, 0, &clip);
        assert(clip.count == 2);
        ro_put(&q, 140, 4, 50, 100);
        assert(ro_paste_bar(&q, 2, &clip) == 2);
        int c = ro_at(&q, 134, 60);
        assert(c >= 0 && q.note[c].gate == 5 && q.note[c].off == 3 && "gate and timing go along");
        assert(ro_at(&q, 168, 64) >= 0 && ro_at(&q, 140, 50) < 0 && "the bar pasted over loses its own notes");
        assert(ro_at(&q, 66, 67) >= 0 && ro_count(&q) == 5);
        assert(ro_clear(&q, 2) == 2 && ro_count(&q) == 3);
        assert(ro_clear(&q, -1) == 3 && ro_count(&q) == 0);
    }
    puts("a bar copies, pastes over another and clears");

    {
        fresh(&q, 2);
        ro_put(&q, 8, 16, 60, 90, 0, 7);
        assert(!ro_split(&q, 8, 60) && "a note is not split at its own start");
        assert(ro_split(&q, 14, 60) && q.note[ro_at(&q, 8, 60)].len == 6 && q.note[ro_at(&q, 14, 60)].len == 10 && q.note[ro_at(&q, 14, 60)].gate == 7);
        assert(ro_join(&q, 8, 60) && ro_count(&q) == 1 && q.note[ro_at(&q, 8, 60)].len == 16);
        ro_put(&q, 40, 4, 60, 90);
        assert(ro_join(&q, 10, 60) && ro_count(&q) == 1 && q.note[ro_at(&q, 8, 60)].len == 36 && "a join reaches across a gap to the next note");
        assert(!ro_join(&q, 8, 60) && "nothing after it to join");
        ro_put(&q, 80, 4, 64, 90);
        ro_copy_all(&q, &clip);
        ro_clear(&q, -1);
        assert(ro_paste_bar(&q, 7, &clip) == 2 && ro_at(&q, 80, 64) >= 0 && ro_at(&q, 8, 60) >= 0 && "lift all drops back where it was");
    }
    puts("notes split and join; the whole pattern lifts and drops back");

    {
        fresh(&q, 4);
        RoPlayer r = {}, quiet = {};
        ro_publish(&shelf, &q);
        for (int k = 0; k < 3 * 384 + 100; ++k) { ro_skip(&quiet, &shelf); ro_pulse(&r, &shelf, record, 0); }
        assert(quiet.pos == r.pos && "the instrument the unit is not on keeps the same place");
        q.bars = 2;
        ro_publish(&shelf, &q);
        ro_pulse(&r, &shelf, record, 0);
        assert(r.pos == 384 + 101 && "a shorter loop keeps the place within it");
    }
    puts("the place holds across instruments and a shorter loop");

    {
        fresh(&q, 2);
        assert(ro_next(&q, 0, 60, 1) < 0);
        ro_put(&q, 16, 4, 60, 90); ro_put(&q, 16, 4, 64, 90); ro_put(&q, 40, 4, 55, 90);
        assert(q.note[ro_next(&q, 0, 0, 1)].start == 16 && q.note[ro_next(&q, 0, 0, 1)].pitch == 60);
        assert(q.note[ro_next(&q, 16, 60, 1)].pitch == 64 && "a chord steps note by note");
        assert(q.note[ro_next(&q, 16, 64, 1)].start == 40);
        assert(q.note[ro_next(&q, 40, 55, 1)].pitch == 60 && "round to the first");
        assert(q.note[ro_next(&q, 16, 60, -1)].start == 40 && "round to the last");
    }
    puts("the cursor steps from note to note");

    {
        fresh(&q, 2);
        ro_let_all_go(&grab);
        int x = ro_put(&q, 0, 8, 60, 90), y = ro_put(&q, 16, 4, 64, 80);
        ro_put(&q, 80, 4, 67, 70);
        assert(ro_choose(&q, &grab, 0, RO_BAR, 0, 127) == 2 && grab.count == 2 && ro_held(&grab, x) && ro_held(&grab, y));
        int steps = 8, pitches = 12;
        assert(ro_shift(&q, &grab, &steps, &pitches) && steps == 8 && pitches == 12);
        assert(ro_at(&q, 8, 72) == x && q.note[x].len == 8 && ro_at(&q, 24, 76) == y && ro_at(&q, 80, 67) >= 0);
        steps = -100; pitches = 100;
        assert(ro_shift(&q, &grab, &steps, &pitches) && steps == -8 && pitches == 127 - 76 && "the edges stop them all together");
        steps = -1; pitches = 1;
        assert(!ro_shift(&q, &grab, &steps, &pitches) && "nothing moves past the edge");
        int c = RO_NOTES - 1;
        q.note[c].start = 16; q.note[c].len = 1; q.note[c].pitch = 127; q.note[c].vel = 50; q.note[c].gate = 12;
        ro_let_all_go(&grab);
        ro_hold(&grab, y);
        assert(ro_settle(&q, &grab) == 20 && !q.note[c].len && q.note[y].len && "a note put down over another takes its place");
        ro_let_all_go(&grab);
        assert(ro_choose(&q, &grab, 0, RO_STEPS, 0, 127) == ro_count(&q) && grab.count == ro_count(&q));
        assert(ro_choose(&q, &grab, 0, RO_STEPS, 0, 127) == ro_count(&q) && grab.count == 0 && "all chosen already: all let go");
        assert(ro_choose(&q, &grab, 0, RO_STEPS, 67, 67) == 1 && grab.count == 1 && ro_held(&grab, ro_at(&q, 80, 67)) && "a row");
        assert(ro_choose(&q, &grab, 9, 30, 120, 127) == 1 && grab.count == 2 && ro_held(&grab, y) && "a box adds to what's chosen");
        assert(ro_choose(&q, &grab, 30, 70, 0, 127) == 0 && grab.count == 2 && "an empty box changes nothing");

        ro_let_all_go(&grab);
        ro_clear(&q, -1);
        x = ro_put(&q, 20, 4, 60, 90); y = ro_put(&q, 28, 8, 67, 70);
        ro_put(&q, 24, 4, 64, 80);
        ro_hold(&grab, x); ro_hold(&grab, y);
        assert(ro_lift_held(&q, &grab, &clip) == 2 && ro_count(&q) == 1 && grab.count == 0 && clip.loose);
        int last = 0;
        assert(ro_paste_at(&q, 200, &clip, &last) == 2 && last == 216 && ro_at(&q, 200, 60) >= 0 && ro_at(&q, 208, 67) >= 0);
        assert(ro_paste_at(&q, RO_STEPS - 4, &clip, &last) == 1 && "notes past the last bar are left out");
        ro_drop(&q, x);
        ro_hold(&grab, x);
        ro_let_gone_go(&q, &grab);
        assert(grab.count == 0 && "an emptied slot is let go");
        assert(ro_snap_len(3, 1, 2) == 4 && ro_snap_len(3, -1, 2) == 2 && ro_snap_len(1, -1, 1) == 1 && ro_snap_len(RO_STEPS, 1, 16) == RO_STEPS);
    }
    puts("held notes move, settle, lift and drop; lengths step onto the grid");

    {
        fresh(&q, 1);
        ro_let_all_go(&grab);
        int x = ro_put(&q, 0, 8, 60, 90), y = ro_put(&q, 16, 4, 64, 120), z = ro_put(&q, 32, 4, 67, 70);
        ro_hold(&grab, x); ro_hold(&grab, y);
        assert(ro_relength(&q, &grab, 1, 4) && q.note[x].len == 12 && q.note[y].len == 8 && q.note[z].len == 4);
        assert(ro_reshape(&q, &grab, 12, -3) && q.note[x].vel == 102 && q.note[y].vel == 127 && q.note[x].gate == 9 && q.note[z].vel == 70);
        assert(ro_reshape(&q, &grab, 0, -100) && q.note[x].gate == 1 && q.note[y].gate == 1);
        assert(!ro_reshape(&q, &grab, 0, -1) && "nothing changes at the edge");
    }
    puts("held notes take a new length, velocity and gate together");

    {
        fresh(&q, 3);
        ro_put(&q, 0, 4, 60, 90); ro_put(&q, 140, 4, 62, 90); ro_put(&q, 200, 4, 50, 90);
        ro_set_point(&q, RO_LANE_GATE, 2, 5);
        assert(ro_double(&q) && q.bars == 6 && ro_at(&q, 192, 60) >= 0 && ro_at(&q, 332, 62) >= 0 && ro_point(&q, RO_LANE_GATE, 50) == 5);
        assert(ro_at(&q, 200, 50) < 0 && "what lay past the loop is copied over");
        assert(ro_double(&q) && q.bars == 12 && ro_count(&q) == 8);
        q.bars = RO_BARS_MOST;
        assert(!ro_double(&q) && "the longest loop grows no more");
    }
    puts("the loop doubles, lanes and all");

    {
        fresh(&q, 1);
        q.first = 1;
        ro_put(&q, 0, 4, 50, 90); ro_put(&q, 64, 4, 60, 90); ro_put(&q, 80, 4, 62, 90); ro_put(&q, 128, 4, 70, 90);
        events.clear();
        RoPlayer r = {};
        play(&r, &q, 0, 2 * 384);
        auto on = starts();
        assert(on.size() == 4 && on[0].pitch == 60 && on[0].pulse == 0 && on[1].pitch == 62 && on[1].pulse == 96 && on[2].pulse == 384);
        q.first = RO_BARS_MOST;
        assert(ro_first(&q) == RO_BARS_MOST - 1 && "the loop's first bar keeps the loop inside the pattern");
        q.first = 1;
        ro_set_point(&q, RO_LANE_GATE, 16, 4);
        assert(ro_double(&q) && q.bars == 2 && q.first == 1 && ro_at(&q, 128, 60) >= 0 && ro_at(&q, 144, 62) >= 0 && ro_point(&q, RO_LANE_GATE, 32) == 4);
        assert(ro_at(&q, 0, 50) >= 0 && ro_at(&q, 64, 60) >= 0 && ro_at(&q, 128, 70) < 0 && "the bars before the loop stay, the one after it is copied over");
        ro_reach(&q, 5 * 64 - 1);
        assert(q.bars == 4 && q.first == 1 && "a note past the loop stretches its end, not its first bar");
        q.first = RO_BARS_MOST - 3;
        q.bars = 3;
        assert(!ro_double(&q) && "a loop at the pattern's end grows no more");
        fresh(&f, 2);
        f.first = 3;
        ro_keep(&hist, &f);
        ro_load(&hist, hist.n - 1, &g);
        assert(g.first == 3 && "the history keeps the loop's first bar");
        ro_forget(&hist);
    }
    puts("the loop starts at any bar; notes either side of it stay and are not played");

    {
        fresh(&f, 1);
        int x = ro_put(&f, 8, 4, 60, 100, -5), y = ro_put(&f, 4, 4, 62, 100, 7);
        assert(ro_when(&f, &f.note[x]) == 48 && "loose 0: on the grid");
        f.loose = 8;
        assert(ro_when(&f, &f.note[x]) == 43 && ro_when(&f, &f.note[y]) == 31 && "loose 8: as played");
        f.loose = 4;
        assert(ro_when(&f, &f.note[y]) == 27 && "half way");
        f.loose = 0; f.swing = 12;
        assert(ro_when(&f, &f.note[y]) == 36 && ro_when(&f, &f.note[x]) == 48 && "1/16 swing waits the off-beat sixteenth only");
        f.swing_grid = 1;
        assert(ro_when(&f, &f.note[x]) == 72 && ro_when(&f, &f.note[y]) == 24 && "1/8 swing, twice as far, on the off-beat eighth");
        static RoPattern was;
        ro_forget(&hist);
        ro_copy(&was, &f, sizeof f);
        assert(ro_snap_feel(&f) && f.note[x].off == 0);
        assert(ro_remember(&hist, &was, &f, 1, 0) && ro_undo(&hist, &f));
        assert(f.note[x].off == -5 && f.note[y].off == 7 && "undo brings the played timing back");
        f.loose = 8;
        RoPlayer r = {};
        events.clear();
        play(&r, &f, 0, 384);
        int on60 = -1;
        for (auto& e : starts()) if (e.pitch == 60) on60 = e.pulse;
        assert(on60 == 72 - 5 && "the player plays a note as played, swung");
    }
    puts("played timing: loose to tight, swing, snapped, undone, played");

    {
        fresh(&q, 1);
        ro_let_all_go(&grab);
        for (int k = 0; k < 8; ++k) ro_hold(&grab, ro_put(&q, (7 - k) * 8, 4, 60 + k, 100));
        int n = ro_in_order(&q, &grab, keys, room);
        assert(n == 8 && q.note[keys[0]].start == 0 && q.note[keys[7]].start == 56 && "the chosen notes in time order, whatever their slots");
        ro_shape(&q, keys, n, RO_STUTTER, 0);
        assert(q.note[keys[0]].gate == 1 && q.note[keys[7]].gate == 12 && q.note[keys[3]].gate == 6);
        ro_shape(&q, keys, n, RO_FADE, 0);
        assert(q.note[keys[0]].vel == 127 && q.note[keys[7]].vel == 30);
        ro_shape(&q, keys, n, RO_ACCENT, 0);
        assert(q.note[keys[0]].vel == 120 && q.note[keys[1]].vel == 64 && q.note[keys[2]].vel == 120);
        ro_shape(&q, keys, n, RO_GALLOP, 0);
        assert(q.note[keys[0]].gate == 12 && q.note[keys[1]].gate == 4 && q.note[keys[2]].gate == 4 && q.note[keys[3]].gate == 12);
        ro_gate_ramp(&q, keys, n, 1, 0);
        assert(q.note[keys[0]].gate == 12 && q.note[keys[1]].gate == 4 && q.note[keys[7]].gate == 6 && "a ramp leaves the first and moves the last most");
        ro_vel_ramp(&q, keys, n, -1, 0);
        assert(q.note[keys[0]].vel == 120 && q.note[keys[7]].vel == 54);
    }
    puts("shapes and ramps run over the chosen notes in time order");

    {
        assert(ro_curve(0, 9, 96, -1) == 0 && ro_curve(8, 9, 96, -1) == 96 && ro_curve(8, 9, 96, 1) == 96);
        assert(ro_curve(4, 9, 96, 0) == 48 && ro_curve(4, 9, 96, -1) == 24 && ro_curve(4, 9, 96, 1) == 72 && "eased in starts slow, eased out fast");
        assert(ro_curve(2, 9, -96, -1) < 0 && ro_curve(3, 1, 96, 1) == 0);
        for (int k = 1; k < 9; ++k) assert(ro_curve(k, 9, 96, -1) >= ro_curve(k - 1, 9, 96, -1) && ro_curve(k, 9, 96, 1) >= ro_curve(k - 1, 9, 96, 1));
        fresh(&q, 1);
        ro_let_all_go(&grab);
        ro_hold(&grab, ro_put(&q, 64, 64, 60, 90, 0, 9));
        int n = ro_in_order(&q, &grab, keys, room);
        assert(ro_build_count(64) == 15 && ro_build(&q, &grab, keys, n) && ro_count(&q) == 15 && grab.count == 15);
        n = ro_in_order(&q, &grab, keys, room);
        static const int STARTS[15] = {64, 80, 88, 96, 100, 104, 108, 112, 114, 116, 118, 120, 122, 124, 126};
        for (int k = 0; k < 15; ++k) {
            const RoNote* w = &q.note[keys[k]];
            assert(w->start == STARTS[k] && w->len == (k < 1 ? 16 : k < 3 ? 8 : k < 7 ? 4 : 2) && w->pitch == 60 && w->gate == 9);
        }
        ro_shape(&q, keys, n, RO_BUILD, -1);
        assert(q.note[keys[0]].vel == 30 && q.note[keys[14]].vel == 127 && q.note[keys[7]].vel < 30 + 97 / 2 && "build gets louder, eased in");
        assert(ro_build_count(1) == 1 && ro_build_count(2) == 2 && ro_build_count(10) == ro_build_count(10));
        for (int len = 1; len < 200; ++len) {
            int m = 0, covered = 0;
            for (int off = 0; off < len; ++off) { int l = ro_build_piece(len, off); if (l) { ++m; assert(off == covered); covered += l; } }
            assert(covered == len && m == ro_build_count(len) && "the pieces cover the note end to end");
            for (int q = 0; q < 4; ++q)
                for (int j = 1; j < 1 << q; ++j) {
                    int was = ro_build_edge(len, q, j) - ro_build_edge(len, q, j - 1), now = ro_build_edge(len, q, j + 1) - ro_build_edge(len, q, j);
                    assert((!was || !now || (was - now <= 1 && now - was <= 1)) && "a quarter's pieces are even, no flams");
                }
        }
        assert(ro_build_piece(52, 13) == 6 && ro_build_piece(52, 19) == 7 && ro_build_count(52) == 15);
        fresh(&q, 1);
        ro_let_all_go(&grab);
        for (int k = 0; k < RO_NOTES - 5; ++k) ro_put(&q, k, 1, 30, 100);
        ro_hold(&grab, ro_put(&q, RO_STEPS - 64, 64, 61, 100));
        n = ro_in_order(&q, &grab, keys, room);
        assert(!ro_build(&q, &grab, keys, n) && "a full pattern stops the build");
    }
    puts("curves ease in and out; build puts closer notes end to end");

    {
        const char* v2 = "{\"v\":2,\"bars\":3,\"feel\":\"GMB\",\"n\":\"AAAAA\",\"o\":\"a\"}";
        assert(ro_read_old(&g, v2, (int)strlen(v2)) == 1 && g.bars == 3 && g.loose == 6 && g.swing == 12 && g.swing_grid == 1);
        assert(g.note[0].start == 0 && g.note[0].len == 2 && g.note[0].pitch == 0 && g.note[0].vel == 1 && g.note[0].off == 26 - 32 && g.note[0].gate == 12);
        static const char ABC[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        ro_u32 w = 5u << 22 | 2u << 14 | 32u << 7 | 35u;
        char v1[64];
        int at = snprintf(v1, sizeof v1, "{\"v\":1,\"bars\":2,\"n\":\"");
        for (int k = 4; k >= 0; --k) v1[at++] = ABC[w >> (6 * k) & 63u];
        snprintf(v1 + at, sizeof v1 - at, "\"}");
        assert(ro_read_old(&g, v1, (int)strlen(v1)) == 1 && g.note[0].start == 10 && g.note[0].len == 6 && g.note[0].pitch == 32 && g.note[0].vel == 36 && g.note[0].off == 0);
        assert(ro_read_old(&g, "{\"other\":1}", 11) == 0 && g.bars == 2);
    }
    puts("a pattern from roll 4's tape text reads into 64ths");

    {
        fresh(&f, 3);
        f.loose = 5; f.swing = 7; f.swing_grid = 1;
        ro_put(&f, 0, 4, 60, 100, -5, 3);
        ro_put(&f, 0, 4, 64, 90, 0, 12);
        ro_put(&f, 33, 1, 67, 80, 31, 7);
        ro_put(&f, 3 * 64 - 1, 1, 48, 70, 31, 2);
        ro_put(&f, 100, 64, 72, 127, -32, 1);
        ro_set_point(&f, RO_LANE_GATE, 5, 0);
        ro_set_point(&f, RO_LANE_VEL, 40, 9);
        int bytes = ro_mid_write(&f, mid, 500000, keys, room);
        printf("five notes and two lane points make a %d-byte .mid file\n", bytes);
        int cut = 0;
        assert(ro_mid_read(&g, mid, bytes, room, &cut) == 5 && !cut);
        assert(g.bars == 3 && g.loose == 5 && g.swing == 7 && g.swing_grid == 1);
        for (int i = 0; i < RO_NOTES; ++i) {
            const RoNote* n = &f.note[i];
            if (!n->len) continue;
            int k = ro_at(&g, n->start, n->pitch);
            assert(k >= 0 && g.note[k].start == n->start && g.note[k].len == n->len && g.note[k].vel == n->vel && g.note[k].gate == n->gate && g.note[k].off == n->off);
        }
        assert(ro_point(&g, RO_LANE_GATE, 5) == 0 && ro_point(&g, RO_LANE_VEL, 40) == 9 && ro_point(&g, RO_LANE_VEL, 39) < 0);
        puts("a pattern writes to a .mid file and reads back the same");

        {
            fresh(&q, 2);
            static unsigned char qm[RO_MID_ROOM];
            q.first = 4;
            ro_put(&q, 10, 4, 55, 90);
            ro_put(&q, 4 * 64, 4, 60, 90);
            ro_set_point(&q, RO_LANE_VEL, 70, 6);
            int qb = ro_mid_write(&q, qm, 500000, keys, room);
            assert(ro_mid_read(&g, qm, qb, room, &cut) == 2 && g.bars == 2 && g.first == 4 && ro_at(&g, 10, 55) >= 0 && ro_point(&g, RO_LANE_VEL, 70) == 6);
            int x = 0;
            while (!(qm[x] == 0xff && qm[x + 1] == 0x7f)) ++x;
            assert(qm[x + 2] == 19 + 3 * 2 + 2 + 2 + 36 && "the extras end with the lanes, then the first bar");
            qm[x + 2] -= 2;
            for (int k = x + 3 + qm[x + 2]; k + 2 < qb; ++k) qm[k] = qm[k + 2];
            assert(ro_mid_read(&g, qm, qb - 2, room, &cut) == 2 && g.first == 0 && g.bars == 2 && ro_point(&g, RO_LANE_VEL, 70) == 6);
        }
        puts("the loop's first bar rides at the end of roll's extras; a file without it starts at the first bar");

        int e = 0;
        while (!(mid[e] == 0xff && mid[e + 1] == 0x7f)) ++e;
        mid[e + 4] = 'x';
        assert(ro_mid_read(&g, mid, bytes, room, &cut) == 5 && g.loose == 0);
        int k = ro_at(&g, 33, 67);
        assert(k < 0 && ro_at(&g, 38, 67) >= 0 && g.note[ro_at(&g, 38, 67)].gate == 12 && "without roll's extras a note lands on the nearest 64th, full gate");
        for (int i = 0; i < RO_NOTES; ++i) if (g.note[i].len) assert(g.note[i].off >= -3 && g.note[i].off <= 3);
        puts("a .mid file without roll's extras reads its notes onto the 64ths");

        for (ro_u32 head : {0x80000000u, 0xfffffff0u, (ro_u32)bytes}) {
            unsigned char bad[64] = {'M', 'T', 'h', 'd', (unsigned char)(head >> 24), (unsigned char)(head >> 16), (unsigned char)(head >> 8), (unsigned char)head, 0, 0, 0, 1, 0, 96};
            assert(ro_mid_read(&g, bad, (int)sizeof bad, room, &cut) == -2 && "a header longer than the file: not a .mid file");
        }
        mid[21] = 0xff;
        for (int got = 14; got <= bytes; ++got) assert(ro_mid_read(&g, mid, got, room, &cut) >= -3 && "a file cut anywhere, its track longer than the file, reads what's there");
        puts("a broken .mid file reads nothing past its end");

        fresh(&f, RO_BARS_MOST);
        for (int i = 0; i < RO_NOTES; ++i) assert(ro_put(&f, i * 61, 1 + (i & 63), 20 + (i % 90), 1 + (i % 127), (i % 64) - 32, 1 + (i % 12)) >= 0);
        assert(ro_put(&f, 5, 1, 1, 1) < 0 && "a full pattern refuses another note");
        for (int i = 0; i < RO_POINTS; i += 3) ro_set_point(&f, i & 1, i, i % 13);
        bytes = ro_mid_write(&f, mid, 500000, keys, room);
        printf("a full pattern (%d notes, both lanes over %d bars) is a %d-byte .mid file\n", ro_count(&f), RO_BARS_MOST, bytes);
        assert(bytes < RO_MID_ROOM);
        assert(ro_mid_read(&g, mid, bytes, room, &cut) == RO_NOTES && !cut);
        for (int i = 0; i < RO_NOTES; ++i) {
            int j = ro_at(&g, f.note[i].start, f.note[i].pitch);
            assert(j >= 0 && g.note[j].len == f.note[i].len && g.note[j].gate == f.note[i].gate && g.note[j].off == f.note[i].off);
        }
        for (int i = 0; i < RO_POINTS; ++i) assert(ro_point(&g, i & 1 ? 1 : 0, i) == ro_point(&f, i & 1 ? 1 : 0, i));
        puts("a full pattern round-trips");
    }
    {
        fresh(&f, 16);
        for (int i = 0; i < RO_NOTES; ++i) ro_put(&f, i, 1, 60, 100);
        RoPlayer r = {};
        events.clear();
        play(&r, &f, 0, 2 * 16 * 384);
        int n = (int)starts().size();
        printf("1,000 notes, one a 64th, twice round 16 bars: %d starts\n", n);
        assert(n == 2 * RO_NOTES);
    }
    {
        RoPattern f, g;
        fresh(&f, 2);
        RoGrab sel = {};
        ro_hold(&sel, ro_put(&f, 0, 64, 60, 100, 3, 9));
        ro_hold(&sel, ro_put(&f, 64, 6, 62, 90));
        ro_put(&f, 0, 64, 48, 70);
        assert(ro_slice(&f, &sel, 4) && ro_count(&f) == 19 && sel.count == 18 && "a whole note into 16 sixteenths, a 6/64 into 4 and 2, the unchosen left whole");
        for (int s2 = 0; s2 < 64; s2 += 4) { int k = ro_at(&f, s2, 60); assert(k >= 0 && f.note[k].start == s2 && f.note[k].len == 4 && f.note[k].vel == 100 && f.note[k].gate == 9 && ro_held(&sel, k)); }
        assert(f.note[ro_at(&f, 69, 62)].len == 2 && f.note[ro_at(&f, 0, 48)].len == 64);
        fresh(&g, 16);
        RoGrab all = {};
        for (int i = 0; i < 999; ++i) ro_put(&g, i, 1, 40, 100);
        ro_hold(&all, ro_put(&g, 0, 8, 90, 100));
        assert(!ro_slice(&g, &all, 4) && "a full pattern: the split stops and says so");
        puts("shapes split chosen notes onto the grid first");
    }
    {
        assert(ro_tape_pulses(22050, 12000) == 96 && "a beat at 120");
        assert(ro_tape_pulses(15876000, 12000) == 69120 && "six minutes at 120");
        assert(ro_tape_pulses(0, 30000) == 0);
        unsigned long long x = 88172645463325252ull;
        for (int i = 0; i < 200000; ++i) {
            x ^= x << 13; x ^= x >> 7; x ^= x << 17;
            ro_u32 frame = (ro_u32)x, tempo = (ro_u32)(x >> 32) & 65535u;
            assert(ro_tape_pulses(frame, tempo) == (ro_u32)((unsigned long long)frame * tempo / 2756250u));
        }
        puts("the tape's place turns into pulses as 64-bit sums do");
    }
    puts("roll: all checks passed");
}
