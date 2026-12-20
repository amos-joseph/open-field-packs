#include "../roll.cpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

extern "C" const Op1fCard op1f_card_roll = {0};
static unsigned char fb[PAGE_H][PAGE_W][3];
static std::vector<std::string> said;
extern "C" void op1f_paint_box(void*, int x, int y, int w, int h, unsigned c) {
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i)
            if (i >= 0 && i < PAGE_W && j >= 0 && j < PAGE_H) { fb[j][i][0] = (c >> 8) & 0xf8; fb[j][i][1] = (c >> 3) & 0xfc; fb[j][i][2] = (c << 3) & 0xf8; }
}
extern "C" int op1f_paint_text(void*, int x, int y, const char* s, unsigned c, int scale) {
    if (x > -50) said.push_back(s);
    (void)y; (void)c;
    return ((int)strlen(s) * 6 - 1) * scale;
}
static int copies, blocks;
extern "C" int op1f_paint_copy(void*, int x, int y, int w, int h, unsigned short* px, int stride) {
    ++copies;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const unsigned char* f = fb[y + j][x + i];
            px[j * stride + i] = (unsigned short)((f[0] & 0xf8) << 8 | (f[1] & 0xfc) << 3 | f[2] >> 3);
        }
    return 1;
}
extern "C" void op1f_paint_block(void* c, int x, int y, int w, int h, const unsigned short* px, int stride, int) {
    ++blocks;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) { unsigned short v = px[j * stride + i]; unsigned char* f = fb[y + j][x + i]; f[0] = (v >> 8) & 0xf8; f[1] = (v >> 3) & 0xfc; f[2] = (v << 3) & 0xf8; }
    (void)c;
}
static int holds;
extern "C" int op1f_page_hold(const Op1fCard*, unsigned) { ++holds; return 1; }
extern "C" const unsigned op1f_hold_1 = 1;
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
static std::map<std::string, std::string> tape;
static int tape_busy;
extern "C" int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char* k, char* out, unsigned room) {
    auto v = tape.find(k);
    if (v == tape.end()) return 0;
    if (v->second.size() + 1 > room) return -2;
    memcpy(out, v->second.c_str(), v->second.size() + 1);
    return (int)v->second.size();
}
extern "C" int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char* k, const char* text) {
    if (tape_busy) return OP1F_NOT_NOW;
    tape[k] = text;
    return 0;
}
static std::vector<int> ons, offs;
extern "C" int op1f_note_on(const Op1fCard*, unsigned n, unsigned, unsigned) { ons.push_back((int)n); return 1; }
extern "C" void op1f_note_off(const Op1fCard*, unsigned n, unsigned) { offs.push_back((int)n); }
static unsigned ms = 1000;
extern "C" unsigned op1f_ms() { return ms; }
extern "C" const char op1f_tape_capture_1 = 0;
extern "C" int op1f_tape_now(Op1fTapeNow*) { return 1; }
static std::map<std::string, std::string> disk;
static int disk_open;
extern "C" int op1f_list(const Op1fCard*, unsigned, char* names, unsigned room) {
    if (disk_open) return OP1F_NOT_NOW;
    unsigned at = 0; int n = 0;
    for (auto& f : disk) { if (at + f.first.size() + 1 > room) break; memcpy(names + at, f.first.c_str(), f.first.size() + 1); at += f.first.size() + 1; ++n; }
    return n;
}
extern "C" int op1f_read(const Op1fCard*, unsigned, const char* name, void* out, unsigned room) {
    if (disk_open) return OP1F_NOT_NOW;
    auto f = disk.find(name);
    if (f == disk.end()) return OP1F_NO_FILE;
    if (f->second.size() > room) return OP1F_TOO_LARGE;
    memcpy(out, f->second.data(), f->second.size());
    return (int)f->second.size();
}
extern "C" int op1f_write(const Op1fCard*, unsigned, const char* name, const void* data, unsigned bytes) {
    if (disk_open) return OP1F_NOT_NOW;
    disk[name] = std::string((const char*)data, bytes);
    return (int)bytes;
}
extern "C" int op1f_remove(const Op1fCard*, unsigned, const char* name) { if (disk_open) return OP1F_NOT_NOW; return disk.erase(name) ? 0 : OP1F_NO_FILE; }
static Memory* block;
static int zeroing = 2;                                    // frames before the block is ready, as the base zeroes it
extern "C" void* op1f_memory(const Op1fCard*, unsigned ask) {
    if (ask != (unsigned)MEMORY_ASK) return nullptr;
    if (zeroing > 0) { --zeroing; return nullptr; }
    if (!block) block = (Memory*)calloc(1, sizeof(Memory));
    return block;
}

static void frame(unsigned step = 16) {
    said.clear();
    Op1fFrame f = {40, 0, ms += step, 0, 0, 0, 0, &op1f_card_roll, (unsigned)disk_open, (void*)1};
    roll_frame(&f);
}
static void shift_frame() { said.clear(); Op1fFrame f = {40, 0, ms += 16, 0, 0, 1, 0, &op1f_card_roll, (unsigned)disk_open, (void*)1}; roll_frame(&f); }
static void settle() { for (int i = 0; i < 80; ++i) frame(16); }
static unsigned counted;
static void tick(unsigned clock, int start = 0, unsigned skip = 0) {
    if (start) counted = 0;
    counted += skip;
    Op1fTick t = {32, 0, counted % 48, counted, 12000, 5208, clock, (unsigned)start};
    roll_tick(&t);
    ++counted;
}
static bool shows(const char* s) { for (auto& t : said) if (t == s) return true; return false; }
static void turn(int k, int n, int shift = 0) {
    Op1fInput e = {36, OP1F_TURN, (unsigned)k, n < 0 ? -1024 : 1024, 0, 0, (unsigned)shift, 1, nullptr, 0};
    for (int i = 0; i < (n < 0 ? -n : n); ++i) { ms += 100; roll_input(&e); }
    frame();
}
static void click(int k, int shift = 0) {
    Op1fInput e = {36, shift ? (unsigned)OP1F_DOWN_SHIFT : (unsigned)OP1F_DOWN, (unsigned)(CLICK_FIRST + k), 0, 0, 0, (unsigned)shift, 1, nullptr, 0};
    roll_input(&e);
    frame();
}
static void press(unsigned key, int shift = 0) {
    Op1fInput e = {36, shift ? (unsigned)OP1F_DOWN_SHIFT : (unsigned)OP1F_DOWN, key, 0, 0, 0, (unsigned)shift, 1, nullptr, 0};
    roll_input(&e);
    frame();
}
static int key(unsigned note, unsigned what = OP1F_DOWN, int k = 0, unsigned shift = 1) { Op1fKey e = {32, what, 0, k, note, what == OP1F_DOWN ? 90u : 0u, shift, OP1F_FROM_KEYS}; return roll_key(&e); }
static void tap(unsigned k, int shift = 0) {
    Op1fInput e = {36, shift ? (unsigned)OP1F_DOWN_SHIFT : (unsigned)OP1F_DOWN, k, 0, 0, 0, (unsigned)shift, 1, nullptr, 0};
    roll_input(&e);
    e.what = OP1F_UP;
    roll_input(&e);
    frame();
}
static void t1_hold(int down) { Op1fInput e = {36, down ? (unsigned)OP1F_DOWN : (unsigned)OP1F_UP, KEY_CHOOSE, 0, 0, 0, 0, 1, nullptr, 0}; roll_input(&e); frame(); }
static void picture(const char* name) {
    FILE* o = fopen(name, "wb");
    fprintf(o, "P6 %d %d 255\n", PAGE_W, PAGE_H);
    fwrite(fb, 1, sizeof fb, o);
    fclose(o);
}
static RoPattern& pat(int h = 0) { return mem->pat[h]; }
static void wipe(int h = 0) { for (int i = 0; i < RO_NOTES; ++i) pat(h).note[i] = RoNote(); }
static void go_page(int p) { while (st.page != p) tap(KEY_T4); }

static bool has(const RoPattern& p, int start, int pitch) { return ro_at(&p, start, pitch) >= 0; }
static const RoNote& at(const RoPattern& p, int start, int pitch) { return p.note[ro_at(&p, start, pitch)]; }
static void forget(int h = 0) { ro_forget(&mem->history[h]); ro_let_all_go(&st.sel); }
static void home() { turn(0, -st.step / GRIDS[st.grid]); turn(1, 60 - st.pitch); }
static void stop_all() { roll_run(0, OP1F_RUN_STOP); tick(OP1F_CLOCK_OWN); frame(); }

int main(int argc, char** argv) {
    roll_shown(0, OP1F_SHOWN_UP);
    frame();
    assert(!mem && "waits for its working memory");
    frame(); frame();
    assert(mem && st.page == PAGE_ROLL && shows("synth") && shows("no file") && shows("1/16") && "memory taken: the roll page, no file yet");
    for (const char* n : {"loop", "roll", "shape", "auto", "files", "T3", "T4"}) assert(shows(n) && "the page row");
    puts("memory: waits for the block, then the roll page with the page row");

    int ring[6];
    for (int i = 0; i < 5; ++i) { ring[i] = st.page; tap(KEY_T4); }
    ring[5] = st.page;
    assert(ring[0] == PAGE_ROLL && ring[1] == PAGE_SHAPE && ring[2] == PAGE_AUTO && ring[3] == PAGE_FILES && ring[4] == PAGE_LOOP && ring[5] == PAGE_ROLL);
    tap(KEY_T3);
    assert(st.page == PAGE_LOOP && "T3 from the roll: loop");
    tap(KEY_T4);
    puts("pages: loop, roll, shape, auto, files round a ring; T3 back, T4 on");

    key(60); key(64); key(67);
    frame(16);
    assert(has(pat(), 0, 60) && has(pat(), 0, 64) && has(pat(), 0, 67) && st.step == 4 && "keys together make a chord");
    key(62); frame(200);
    key(64); frame(200);
    assert(has(pat(), 4, 62) && has(pat(), 8, 64) && st.step == 12 && "keys one by one step along");
    tap(KEY_T4);
    key(65); frame(200);
    assert(!has(pat(), 12, 65) && "keys step in on the roll page only");
    tap(KEY_T3);
    puts("keys: a chord on one step, then one note a step, on the roll page");

    assert(disk.empty() && st.dirty[0]);
    settle();
    assert(disk.count("synth 01.mid") && tape["roll_synth"] == "\"synth 01.mid\"" && !st.dirty[0] && shows("synth 01") && "a second after the edit: a new file, named in the tape");
    {
        RoPattern back;
        int cut = 0;
        const std::string& f = disk["synth 01.mid"];
        assert(ro_mid_read(&back, (const unsigned char*)f.data(), (int)f.size(), mem->room, &cut) == 5 && ro_same(&back, &pat()) && "the file holds the pattern");
    }
    key(69); frame(200);
    std::string was = disk["synth 01.mid"];
    frame(200);
    assert(disk["synth 01.mid"] == was && "not yet");
    settle();
    assert(disk["synth 01.mid"] != was && disk.size() == 1 && "the open file saves itself");
    puts("files: the first edit makes synth 01.mid and tells the tape; later edits save to it");

    wipe(); forget();
    st.grid = 2; st.len = 4; st.zoom = 1;
    home();
    shift_frame();
    assert(shows("2 bars") && shows("zoom") && shows("1/16") && shows("gate") && shows("100%"));
    turn(1, 1, 1);
    assert(st.zoom == 0 && "shift + ochre right zooms in");
    shift_frame();
    assert(shows("1 bar"));
    turn(1, -9, 1);
    assert(st.zoom == 3 && "left zooms out, to 8 bars");
    shift_frame();
    assert(shows("8 bars"));
    turn(1, 2, 1);
    turn(2, -5, 1);
    shift_frame();
    assert(st.grid == 0 && shows("1/64") && "grid down to 1/64");
    turn(2, 9, 1);
    shift_frame();
    assert(st.grid == 4 && shows("1/4") && "and up to 1/4");
    turn(2, -2, 1);
    puts("zoom: right in, left out, 1 to 8 bars; grid 1/64 to 1/4");

    turn(3, -6, 1);
    assert(st.gate == 6);
    frame();
    assert(shows("1/16 50%") && "the readout: length and gate");
    click(0);
    assert(at(pat(), 0, 60).gate == 6 && at(pat(), 0, 60).len == 4 && "a note takes the gate");
    {
        int dur, vel;
        ro_sound(&pat(), &at(pat(), 0, 60), &dur, &vel);
        assert(dur == 12 && "and sounds for half its 24 pulses");
    }
    turn(3, 6, 1);
    tap(KEY_CHOOSE);
    t1_hold(1);
    turn(3, -3, 1);
    frame();
    assert(shows("1/16 25%") && "T1 held: the readout is the chosen note's");
    t1_hold(0);
    assert(at(pat(), 0, 60).gate == 3 && st.gate == RO_GATE && "T1 held, shift + orange sets the chosen notes' gate");
    press(KEY_UNDO);
    assert(at(pat(), 0, 60).gate == 6 && "and undoes");
    forget();
    puts("gate: shift + orange, a share of the note in twelfths; T1 held: the chosen notes'");

    wipe(); forget();
    ro_put(&pat(), 0, 4, 60, 100); ro_put(&pat(), 16, 4, 64, 100); ro_put(&pat(), 32, 4, 60, 100); ro_put(&pat(), 70, 4, 67, 100);
    pat().bars = 2;
    home();
    assert(st.pick == PICK_ONE && shows("T1: one") && "T1 starts on one note");
    tap(KEY_CHOOSE);
    assert(st.sel.count == 1);
    click(3);
    assert(st.pick == PICK_BOX && shows("T1: box") && st.sel.count == 1 && "orange click: the next mode, what's chosen kept");
    tap(KEY_CHOOSE, 1);
    assert(st.sel.count == 0 && "shift + T1 lets everything go");
    tap(KEY_CHOOSE, 1);
    assert(shows("nothing chosen"));
    tap(KEY_CHOOSE);
    assert(st.corner && shows("box: T1 at the other corner") && "box: T1 sets a corner");
    turn(0, 8); turn(1, 4);
    tap(KEY_CHOOSE);
    assert(!st.corner && st.sel.count == 3 && "T1 again: everything from the corner to the cursor, in time and pitch");
    tap(KEY_CHOOSE); tap(KEY_T4); tap(KEY_T3);
    assert(!st.corner && "a page change drops a corner");
    tap(KEY_CHOOSE, 1);
    click(3);
    assert(st.pick == PICK_BAR && shows("T1: bar"));
    tap(KEY_CHOOSE);
    assert(st.sel.count == 3 && "bar: the cursor's bar");
    tap(KEY_CHOOSE);
    assert(st.sel.count == 0 && "again: the bar let go");
    click(3);
    home();
    tap(KEY_CHOOSE);
    assert(st.pick == PICK_ROW && st.sel.count == 2 && "row: every note on the cursor's pitch");
    turn(1, 1);
    tap(KEY_CHOOSE);
    assert(shows("no notes on this pitch") && st.sel.count == 2);
    click(3);
    tap(KEY_CHOOSE);
    assert(st.pick == PICK_ALL && st.sel.count == 4 && "all: every note");
    tap(KEY_CHOOSE);
    assert(st.sel.count == 0);
    click(3);
    assert(st.pick == PICK_ONE && "round to one again");
    for (int p = 0; p < PAGES; ++p) {
        go_page(p);
        Op1fInput e = {36, OP1F_DOWN, KEY_HELP, 0, 0, 0, 0, 1, nullptr, 0};
        roll_input(&e); frame();
        if (p == PAGE_ROLL) assert(shows("what T1 picks") && shows("let all go") && shows("REC"));
        e.what = OP1F_UP; roll_input(&e); frame();
    }
    go_page(PAGE_ROLL);
    puts("select mode: orange click picks one, box, bar, row or all; T1 chooses that, shift + T1 lets all go");

    wipe(); forget();
    for (int i = 0; i < 4; ++i) ro_put(&pat(), i * 16, 4, 60 + i, 100);
    pat().bars = 1;
    tap(KEY_T4);
    assert(st.page == PAGE_SHAPE && shows("stutter") && shows("staccato") && shows("choose notes first (T1 on the roll)"));
    turn(1, -1);
    assert(shows("choose notes first") && at(pat(), 0, 60).gate == 12 && "with nothing chosen it says so");
    press(KEY_LIFT);
    assert(shows("on the roll page") && ro_count(&pat()) == 4 && "lift works on the roll page only");
    tap(KEY_T3);
    home();
    click(3); click(3);
    tap(KEY_CHOOSE);
    st.pick = PICK_ONE;
    assert(st.sel.count == 4);
    tap(KEY_T4);
    assert(shows("4 chosen: gates short to long"));
    turn(1, -2);
    for (int i = 0; i < 4; ++i) assert(at(pat(), i * 16, 60 + i).gate == 10 && "ochre: every chosen gate");
    click(2);
    for (int i = 0; i < 4; ++i) assert(at(pat(), i * 16, 60 + i).gate == 12 && "grey click: full gates");
    click(0);
    assert(shows("stutter on 4 notes") && at(pat(), 0, 60).gate < at(pat(), 48, 63).gate && at(pat(), 48, 63).gate == 12 && "blue click: the preset, short to long");
    press(KEY_UNDO);
    assert(at(pat(), 0, 60).gate == 12 && "a preset undoes in one go");
    turn(0, 3);
    assert(st.preset == 3 && shows("fade"));
    click(0);
    assert(at(pat(), 0, 60).vel > at(pat(), 48, 63).vel && "fade: velocity down");
    click(3);
    for (int i = 1; i < 4; ++i) assert(at(pat(), i * 16, 60 + i).vel == at(pat(), 0, 60).vel && "orange click: even out");
    click(3, 1);
    assert(shows("varied"));
    for (int i = 0; i < 4; ++i) at(pat(), i * 16, 60 + i);
    int v0 = at(pat(), 0, 60).vel;
    turn(3, 2);
    assert(at(pat(), 48, 63).vel != v0 || at(pat(), 0, 60).vel != v0);
    turn(2, 2);
    assert(at(pat(), 0, 60).gate <= at(pat(), 48, 63).gate && "grey: a gate ramp");
    turn(0, -1, 1);
    assert(st.split == 1 && shows("shape split 1/32") && shows("4 chosen, split to 8: velocity down") && "shift + blue: the split size, previewed");
    click(0);
    assert(ro_count(&pat()) == 8 && st.sel.count == 8 && at(pat(), 2, 60).len == 2 && "blue click: split at 1/32, then shaped");
    press(KEY_UNDO);
    assert(ro_count(&pat()) == 4 && "the split undoes with the shape");
    turn(0, 10, 1);
    assert(shows("shape split none"));
    click(0);
    assert(ro_count(&pat()) == 4 && "split none: the notes stay whole");
    int g0 = at(pat(), 0, 60).gate;
    turn(2, -1, 1);
    assert(st.curve == -1 && shows("gate ramp in") && shows("4 chosen: velocity down, eased in") && at(pat(), 0, 60).gate == g0 && "shift + grey: the curve, nothing changed yet");
    turn(2, -3, 1);
    assert(st.curve == -1);
    turn(0, 9);
    assert(st.preset == RO_BUILD && shows("build") && shows("4 chosen, built to 16: closer together, louder, eased in"));
    click(0);
    assert(shows("build on 16 notes") && ro_count(&pat()) == 16 && st.sel.count == 16 && "blue click: each note built");
    assert(at(pat(), 0, 60).vel == 30 && at(pat(), 51, 63).vel == 127 && at(pat(), 51, 63).len == 1);
    press(KEY_UNDO);
    assert(ro_count(&pat()) == 4 && at(pat(), 0, 60).len == 4 && "the build undoes in one go");
    turn(2, 5, 1);
    assert(st.curve == 1 && shows("gate ramp out"));
    turn(2, -1, 1);
    assert(st.curve == 0 && shows("gate ramp"));
    forget();
    puts("shape: presets on blue, build, every gate on ochre, ramps on grey and orange, the curve on shift + grey, full gates, even out, vary");

    tap(KEY_T4);
    assert(st.page == PAGE_AUTO && st.lane == RO_LANE_GATE && shows("gate") && shows("none"));
    turn(2, -6);
    assert(ro_point(&pat(), RO_LANE_GATE, 0) == 6 && shows("50%") && "grey: the point at the cursor");
    {
        RoNote n = at(pat(), 0, 60);
        n.gate = 12;
        int dur, vel;
        ro_sound(&pat(), &n, &dur, &vel);
        assert(dur == 12 && "the lane scales what plays");
    }
    turn(0, 4);
    assert(st.lcur == 16);
    turn(3, -12);
    assert(ro_point(&pat(), RO_LANE_GATE, 4) == 0 && ro_point(&pat(), RO_LANE_GATE, 2) == 3 && "orange: a ramp from the last point");
    assert(shows("ramp from") && shows(PERCENT[ro_point(&pat(), RO_LANE_GATE, 3)]) && "orange shows the point it ramps from");
    turn(0, 2, 1);
    assert(st.lcur == 24 && ro_point(&pat(), RO_LANE_GATE, 6) == 0 && "shift + blue draws as it goes");
    click(2);
    assert(ro_point(&pat(), RO_LANE_GATE, 6) < 0 && "grey click: the point goes");
    turn(1, 1);
    assert(st.lane == RO_LANE_VEL && shows("velocity"));
    turn(2, -2);
    assert(ro_point(&pat(), RO_LANE_VEL, 6) == 10);
    turn(1, -1);
    click(2, 1);
    assert(!ro_lane_used(&pat(), RO_LANE_GATE) && ro_lane_used(&pat(), RO_LANE_VEL) && shows("gate lane cleared") && "shift + grey click clears the lane");
    press(KEY_UNDO);
    assert(ro_lane_used(&pat(), RO_LANE_GATE) && "and undoes");
    for (int k = 0; k < RO_POINTS / 2; ++k) pat().lane[0][k] = pat().lane[1][k] = 0;
    forget();
    puts("auto: lanes for gate and velocity, a point a 1/16, ramps, drawing, clearing");

    tap(KEY_T4); tap(KEY_T4);
    assert(st.page == PAGE_LOOP && shows("bars") && shows("quantize") && shows("100%") && shows("swing on"));
    turn(0, 1);
    assert(pat().bars == 2);
    click(0);
    assert(pat().bars == 4 && ro_count(&pat()) == 8 && "blue click doubles");
    press(KEY_UNDO); press(KEY_UNDO);
    assert(pat().bars == 1 && ro_count(&pat()) == 4);
    turn(1, -4); turn(2, 6); turn(3, 1);
    assert(pat().loose == 4 && pat().swing == 6 && pat().swing_grid == 1 && shows("50%") && shows("63%") && shows("1/8"));
    press(KEY_UNDO);
    assert(pat().loose == 0 && pat().swing == 0 && pat().swing_grid == 0 && "a run of feel turns undoes in one go");
    pat().note[ro_at(&pat(), 0, 60)].off = 5;
    click(1);
    assert(at(pat(), 0, 60).off == 0 && "ochre click snaps");
    click(1);
    assert(shows("on the grid already"));
    forget();
    puts("loop: bars, double, quantize, swing, its grid, snap");

    ro_put(&pat(), 64, 4, 72, 90);
    turn(0, 1, 1);
    assert(pat().first == 1 && pat().bars == 1 && st.view == RO_BAR && shows("1 from 2") && "shift blue: the loop's first bar");
    ons.clear();
    tick(OP1F_CLOCK_TAPE, 1);
    for (int i = 1; i < 384 * 2; ++i) tick(OP1F_CLOCK_TAPE);
    {
        int first = 0, before = 0;
        for (int n : ons) { first += n == 72; before += n == 60; }
        assert(first == 2 && before == 0 && "the loop plays from its first bar, and not the bar before");
    }
    stop_all();
    turn(0, 2);
    assert(pat().bars == 3 && shows("3 from 2"));
    turn(0, 2000, 1);
    assert(pat().first == RO_BARS_MOST - 3 && "the first bar keeps the loop inside the pattern");
    turn(0, 5);
    assert(pat().bars == 3 && "bars keep the loop inside the pattern");
    press(KEY_UNDO);
    assert(pat().first == 1 && pat().bars == 3);
    press(KEY_UNDO); press(KEY_UNDO);
    assert(pat().first == 0 && pat().bars == 1 && shows("1") && "a run of first-bar turns undoes in one go");
    ro_drop(&pat(), ro_at(&pat(), 64, 72));
    forget();
    puts("loop: shift blue moves the loop's first bar, the view along; it plays from there and undoes");

    click(3);
    assert(print_arm && shows("print: once from the next start"));
    ons.clear();
    tick(OP1F_CLOCK_TAPE, 1);
    assert(!print_arm && printing == 1);
    for (int i = 1; i < 384 * 2; ++i) tick(OP1F_CLOCK_TAPE);
    int heard = 0;
    for (int n : ons) heard += n == 60;
    assert(printing == 2 && heard == 1 && "the loop plays once, then rests");
    frame();
    assert(shows("printed"));
    stop_all();
    tick(OP1F_CLOCK_TAPE, 1);
    assert(printing == 0 && "the next start plays as usual");
    stop_all();
    puts("print: orange click on loop, one take, then quiet till the tape starts again");

    settle();
    tap(KEY_T3);
    assert(st.page == PAGE_FILES && shows("open") && shows("new") && shows("copy") && shows("delete") && shows("synth 01") && "files: the tabs and the list");
    assert(st.file == 0 && !shows("open ") && "the open file is marked, and opening it does nothing");
    click(1);
    assert(shows("already open"));
    turn(0, 1);
    assert(st.tab == TAB_NEW && shows("+ synth 02") && shows("new pattern"));
    click(1);
    assert(disk.count("synth 02.mid") && same(st.name[0], "synth 02.mid") && tape["roll_synth"] == "\"synth 02.mid\"" && ro_count(&pat()) == 0 && st.page == PAGE_ROLL && "new: an empty file, opened");
    assert(shows("new: synth 02.mid"));
    click(0);
    settle();
    assert(disk["synth 02.mid"].size() > 30);
    go_page(PAGE_FILES);
    turn(0, -1);
    turn(1, -9);
    assert(st.file == 0 && shows("4 notes, 1 bar") && "the list shows what a file holds");
    click(1);
    assert(same(st.name[0], "synth 01.mid") && ro_count(&pat()) == 4 && st.page == PAGE_ROLL && shows("opened synth 01.mid") && tape["roll_synth"] == "\"synth 01.mid\"" && "open: the tape plays it from now on");
    press(KEY_UNDO);
    assert(shows("nothing to undo") && ro_count(&pat()) == 4 && "a file opened starts its own history");
    go_page(PAGE_FILES);
    turn(0, 2);
    assert(st.tab == TAB_COPY && st.file == 0 && shows("copy and open"));
    click(1);
    assert(disk.count("synth 03.mid") && same(st.name[0], "synth 03.mid") && ro_count(&pat()) == 4 && shows("copied to synth 03.mid"));
    go_page(PAGE_FILES);
    turn(0, 3);
    assert(st.tab == TAB_DELETE && st.file == 2);
    click(1);
    assert(st.ask && shows("delete synth 03.mid?") && shows("no") && shows("yes") && "delete asks");
    click(1);
    assert(!st.ask && disk.count("synth 03.mid") && shows("kept") && "no keeps it");
    click(1); turn(1, 1); click(3);
    assert(st.ask && "only ochre answers");
    click(1);
    assert(!disk.count("synth 03.mid") && shows("deleted") && st.files == 2 && !st.name[0][0] && ro_count(&pat()) == 0 && tape["roll_synth"] == "\"\"" && "deleting the open file leaves the roll empty");
    frame();
    assert(shows("no file"));
    click(1); turn(0, -1);
    assert(!st.ask && "blue away: no question");
    puts("files: open, new, copy and delete (it asks), the open file marked");

    disk["notes.txt"] = "x";
    disk["Take.MID"] = disk["synth 02.mid"];
    tap(KEY_T4); tap(KEY_T3);
    assert(st.files == 3 && "only .mid files are listed");
    disk_open = 1;
    turn(0, -9);
    click(1);
    assert(shows("disk mode is open") && "nothing done while the disk mode is open");
    disk_open = 0;
    frame();
    turn(1, -9);
    click(1);
    assert(same(st.name[0], "Take.MID") && st.page == PAGE_ROLL);
    {
        RoPattern p;
        ro_empty(&p);
        ro_put(&p, 0, 16, 72, 90);
        int n = ro_mid_write(&p, mem->mid, 500000, mem->keys, mem->room);
        disk_open = 1;
        frame();
        click(0);
        settle();
        assert(st.dirty[0] && disk["Take.MID"] == disk["synth 02.mid"] && "edits wait while the disk mode is open");
        ro_undo(&mem->history[0], &pat());
        st.dirty[0] = 0;
        disk["Take.MID"] = std::string((const char*)mem->mid, n);
        disk_open = 0;
        frame();
        assert(has(pat(), 0, 72) && ro_count(&pat()) == 1 && "after disk mode, a file changed on a computer reloads");
    }
    puts("disk mode: nothing written while it's open; the open file reloads after");

    tape["roll_synth"] = "\"gone.mid\"";
    roll_changed(OP1F_KEEP_TAPE, 0, OP1F_KEPT_LOADED);
    frame();
    assert(ro_count(&pat()) == 0 && shows("gone.mid is missing") && "a missing file: says so, starts empty");
    disk["bad.mid"] = "not a .mid file";
    tape["roll_synth"] = "\"bad.mid\"";
    roll_changed(OP1F_KEEP_TAPE, 0, OP1F_KEPT_LOADED);
    frame();
    assert(ro_count(&pat()) == 0 && shows("bad.mid: can't read it") && !st.name[0][0] && "a file roll can't read: says so, starts empty");
    click(0);
    settle();
    assert(disk["bad.mid"] == "not a .mid file" && st.name[0][0] && disk.count(st.name[0]) && "an edit goes to a new file, the unread one left as it is");
    disk.erase(st.name[0]);
    disk.erase("bad.mid");
    tape["roll_synth"] = "\"synth 01.mid\"";
    roll_changed(OP1F_KEEP_TAPE, 0, OP1F_KEPT_MADE);
    frame();
    assert(ro_count(&pat()) == 4 && !same(st.name[0], "synth 01.mid") && disk.count(st.name[0]) && tape["roll_synth"] == "\"" + std::string(st.name[0]) + "\"" && "a copied tape gets its own copy of the file");
    {
        static const char ABC[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        unsigned w = 4u << 22 | 1u << 14 | 64u << 7 | 99u;
        std::string v1 = "{\"v\":1,\"bars\":2,\"n\":\"";
        for (int k = 4; k >= 0; --k) v1 += ABC[w >> (6 * k) & 63u];
        tape["roll_drum"] = v1 + "\"}";
    }
    roll_changed(OP1F_KEEP_TAPE, 0, OP1F_KEPT_LOADED);
    frame();
    assert(has(pat(1), 8, 64) && at(pat(1), 8, 64).len == 4 && pat(1).bars == 2 && same(st.name[1], "drum 01.mid") && "roll 4's tape pattern becomes a new file");
    settle();
    assert(disk.count("drum 01.mid") && tape["roll_drum"] == "\"drum 01.mid\"");
    puts("tape: names its files; a missing one starts empty; a copied tape copies them; roll 4's patterns move to files");

    wipe(); forget();
    for (int i = 0; i < RO_NOTES; ++i) ro_put(&pat(), i, 1, 30, 100);
    home();
    turn(1, 12);
    click(0);
    assert(shows("full: 1000 notes"));
    wipe(); forget();
    puts("a full pattern says so");

    wipe(); forget();
    st.grid = 1;
    pat().bars = 1;
    for (int i = 0; i < 49; ++i) tick(OP1F_CLOCK_TAPE, i == 0);
    assert(key(62, OP1F_DOWN, 3, 0) == 0 && "the tape running, a key only plays");
    press(KEY_REC);
    tick(OP1F_CLOCK_TAPE);
    int down = player[0].pos;
    assert(shows("rec") && key(62, OP1F_DOWN, 3) == 1 && "REC: roll takes the key to record");
    for (int i = 0; i < 40; ++i) tick(OP1F_CLOCK_TAPE);
    key(62, OP1F_UP, 3);
    frame();
    assert(has(pat(), on_grid(down, 2), 62) && at(pat(), on_grid(down, 2), 62).len == 8 && "on the nearest 1/32, held 40 pulses is 1/8");
    for (int i = 0; i < 10; ++i) tick(OP1F_CLOCK_TAPE);
    down = player[0].pos;
    key(65, OP1F_DOWN, 5); key(65, OP1F_UP, 5);
    frame();
    assert(at(pat(), on_grid(down, 2), 65).len == 2 && "a tap is a grid step long");
    stop_all();
    assert(!st.take && ro_count(&pat()) == 2);
    press(KEY_UNDO);
    assert(ro_count(&pat()) == 0 && "the take undoes in one go");
    puts("recording: notes at the playhead, on the grid, held lengths, one undo a take");

    wipe(); forget();
    pat().first = 2;
    for (int i = 0; i < 49; ++i) tick(OP1F_CLOCK_TAPE, i == 0);
    press(KEY_REC);
    tick(OP1F_CLOCK_TAPE);
    down = player[0].pos;
    key(62, OP1F_DOWN, 3); key(62, OP1F_UP, 3);
    frame();
    assert(has(pat(), 2 * RO_BAR + on_grid(down, 2), 62) && ro_count(&pat()) == 1 && "REC lands in the loop, from its first bar");
    stop_all();
    wipe(); forget();
    pat().first = 0;
    puts("recording: a loop from a later bar records into that bar");

    press(KEY_REC);
    assert(own[0] == OWN_COUNT && shows("count-in") && shows("4") && "arming counts in a bar");
    for (int i = 0; i < COUNT_IN - 1; ++i) tick(OP1F_CLOCK_OWN);
    frame();
    assert(!running[0] && shows("1") && key(60) == 0 && "the count-in's last beat; keys only sound");
    while (q_head != q_tail) q_head = q_head + 1;
    tick(OP1F_CLOCK_OWN);
    assert(running[0] && own[0] == OWN_PLAY);
    for (int i = 0; i < 24; ++i) tick(OP1F_CLOCK_OWN);
    assert(key(67, OP1F_DOWN, 7) == 1);
    for (int i = 0; i < 24; ++i) tick(OP1F_CLOCK_OWN);
    key(67, OP1F_UP, 7);
    frame();
    assert(shows("rec") && has(pat(), 4, 67) && "on roll's own clock, keys record");
    press(KEY_REC);
    assert(running[0] && own[0] == OWN_PLAY && !rec_on && !st.take && shows("play") && "REC again: recording off, the loop plays on");
    { Op1fInput e = {36, OP1F_DOWN, KEY_STOP, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&e) == 1 && "STOP is roll's while it plays"); frame(); e.what = OP1F_UP; roll_input(&e); }
    tick(OP1F_CLOCK_OWN);
    frame();
    assert(!running[0] && own[0] == OWN_OFF);
    { Op1fInput e = {36, OP1F_DOWN, KEY_STOP, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&e) == 0 && "STOP with roll stopped is the unit's"); }
    wipe(); forget();
    puts("REC: a bar counted in, recording on roll's own clock; REC again: off; STOP: stop");

    ro_put(&pat(), 0, 4, 48, 100);
    st.publish[0] = 1;
    frame();
    ons.clear(); click_due = 0;
    { Op1fInput e = {36, OP1F_DOWN, KEY_PLAY, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&e) == 1 && "PLAY with the tape stopped is roll's"); frame(); e.what = OP1F_UP; roll_input(&e); }
    tick(OP1F_CLOCK_OWN);
    assert(running[0] && own[0] == OWN_PLAY && ons.size() == 1 && ons[0] == 48 && "straight from the top, no count-in");
    for (int i = 0; i < 384; ++i) tick(OP1F_CLOCK_OWN);
    frame();
    assert(ons.size() == 2 && click_due == 0 && shows("play") && "round the loop, no click");
    tap(KEY_T4);
    press(KEY_REC);
    assert(rec_on && "REC works on every page");
    press(KEY_STOP);
    tick(OP1F_CLOCK_OWN);
    frame();
    assert(!running[0] && !rec_on && "and STOP");
    tap(KEY_T3);
    puts("PLAY: roll on its own clock from the top; REC and STOP on every page");

    click_due = 0;
    press(KEY_REC);
    tick(OP1F_CLOCK_OWN);
    assert(click_due == 2 && "the count-in's first beat clicks, accented");
    static int lb[64], rb[64];
    Op1fBlock blk = {36, 3, 2, 64, lb, rb, 0, 0, 0};
    roll_process(&blk);
    assert(click_due == 0 && lb[0] == CLICK_LOUD && rb[0] == CLICK_LOUD && lb[CLICK_HIGH] < 0 && "a square, high, on both sides");
    for (int i = 0; i < 40; ++i) { for (int k = 0; k < 64; ++k) lb[k] = rb[k] = 0; roll_process(&blk); }
    assert(click_amp == 0 && "and it dies away");
    press(KEY_REC, 1);
    assert(!click_on && shows("click off"));
    press(KEY_REC, 1);
    press(KEY_STOP);
    tick(OP1F_CLOCK_OWN);
    frame();
    puts("the click: the count-in's beats, accented; shift + REC turns it off");

    wipe(); forget();
    ro_put(&pat(), 0, 4, 48, 100); ro_put(&pat(), 16, 4, 50, 100);
    st.publish[0] = 1;
    frame();
    ons.clear(); offs.clear();
    tick(OP1F_CLOCK_TAPE, 1);
    for (int i = 1; i < 90; ++i) tick(OP1F_CLOCK_TAPE);
    tick(OP1F_CLOCK_TAPE, 0, 10);
    assert(ons.size() == 2 && ons[1] == 50 && player[0].pos == 101 && "skipped pulses are played late");
    ms += 500;
    tick(OP1F_CLOCK_TAPE);
    assert(offs.back() == 50 && player[0].pos == 102 && "a gap in the ticks ends what sounds, and the place is kept");
    while (player[0].pos != 380) tick(OP1F_CLOCK_TAPE);
    press(KEY_REC);
    Op1fKey m = {32, OP1F_DOWN, 0, 5, 65, 90, 0, OP1F_FROM_MIDI};
    assert(roll_key(&m) == 1 && "a MIDI keyboard records too");
    tick(OP1F_CLOCK_TAPE);
    m.what = OP1F_UP; roll_key(&m);
    frame();
    ons.clear();
    for (int i = 0; i < 10; ++i) tick(OP1F_CLOCK_TAPE);
    int i65 = 0;
    for (int n : ons) i65 += n == 65;
    assert(has(pat(), 0, 65) && i65 == 0 && "played just before the loop's end: on its first step, not heard twice");
    stop_all();
    puts("the clock: late pulses caught up, a gap ends notes; MIDI records; a note rounded on is not heard twice");

    wipe(); forget();
    pat().bars = 40;
    home();
    press(KEY_RIGHT, 1);
    assert(st.step == 64 && "shift + right: a bar on");
    press(KEY_LEFT, 1); press(KEY_LEFT, 1);
    assert(st.step == 0 && "shift + left: back, not past the top");
    st.zoom = 1;
    for (int i = 0; i < 20; ++i) press(KEY_RIGHT, 1);
    frame();
    assert(st.map_at > 0 && shows("<") && shows(">") && "the strip follows the view, with arrows for more");
    home();
    frame();
    assert(st.map_at == 0 && !shows("<") && shows(">"));
    for (int p = 0; p < PAGES; ++p) {
        go_page(p);
        Op1fInput e = {36, OP1F_DOWN, KEY_HELP, 0, 0, 0, 0, 1, nullptr, 0};
        assert(roll_input(&e) == 1 && "help is taken, so the firmware's help stays shut");
        frame();
        assert(shows("T3 T4") && shows(HELP[p].note) && "help held: each page's controls");
        e.what = OP1F_UP; e.mine = 0; roll_input(&e); frame();
        assert(!shows("T3 T4") && "help let go (its up comes back with mine 0): it goes");
    }
    go_page(PAGE_ROLL);
    pat().bars = 2;
    {
        auto held = [&](unsigned pic) { said.clear(); Op1fFrameHeld f = {{48, 0, ms += 16, 0, 0, 0, 0, &op1f_card_roll, 0, (void*)1}, 1, pic}; roll_frame(&f.frame); };
        for (int i = 0; i < 300; ++i) frame();
        held(0);
        held(1);
        int was = holds;
        held(0);
        held(1);
        assert(said.empty() && holds == was + 2 && "a held picture that has not changed is left as it is, and held on");
        turn(1, 1);
        held(1);
        assert(shows("T1: one") && "a change paints the other picture too");
        held(0);
        assert(said.empty());
        held(1);
        assert(said.empty());
        running[0] = 1;
        held(0);
        held(1);
        assert(shows("time") && "playing: painted whole once in each picture");
        int c0 = copies, b0 = blocks;
        player[0].pos += 6 * RO_UNIT;
        held(0);
        assert(said.empty() && blocks == b0 + 2 && copies == c0 + 2 && "roll page, only the playhead moved: put back what lay under it and under the strip's, keep what is under the new ones");
        held(1);
        held(0);
        assert(said.empty() && blocks == b0 + 4 && "and nothing while it stands");
        for (int k = 0; k < 8; ++k) ro_put(&pat(), k * 4, 4, st.low + 2 + k, 100);
        static unsigned char kept_fb[PAGE_H][PAGE_W][3];
        for (int pg : {PAGE_ROLL, PAGE_LOOP, PAGE_AUTO}) {
            go_page(pg);
            frame();
            player[0].pos = 0;
            for (int i = 0; i < 40; ++i) { held(0); player[0].pos += 2; }
            assert(said.empty() && "only the playhead and what it passes are painted");
            memcpy(kept_fb, fb, sizeof fb);
            player[0].pos -= 2;
            frame();
            assert(!memcmp(kept_fb, fb, sizeof fb) && "a picture moved on a pixel at a time is the one painted whole (roll, loop, auto)");
        }
        for (int k = 0; k < 8; ++k) ro_drop(&pat(), ro_at(&pat(), k * 4, st.low + 2 + k));
        go_page(PAGE_AUTO);
        player[0].pos = 16 * RO_UNIT;
        held(0);
        held(1);
        int b1 = blocks;
        player[0].pos += 1;
        held(0);
        player[0].pos += 1;
        held(0);
        assert(said.empty() && blocks > b1 && "auto: the playhead moves a pixel at a time, the rest left as it is");
        go_page(PAGE_ROLL);
        running[0] = 0;
        turn(1, -1);
    }
    {
        home();
        int was = st.step;
        Op1fInput e = {36, OP1F_TURN, 0, 3 * 1024, 0, 0, 0, 1, nullptr, 0};
        ms += 1000;
        roll_input(&e);
        frame();
        assert(st.step == was + 3 * GRIDS[st.grid] && "three steps handed at once, slowly, move three");
        was = st.step;
        e.turn = 1024;
        for (int i = 0; i < 4; ++i) { ms += 10; roll_input(&e); }
        frame();
        assert(st.step == was + 15 * GRIDS[st.grid] && "cranked, the cursor moves up to four a detent (three, then four)");
        st.zoom = 0;
        e.key = 1; e.shift = 1; e.turn = -1024;
        for (int i = 0; i < 2; ++i) { ms += 10; roll_input(&e); }
        frame();
        assert(st.zoom == 2 && "zoom moves one a detent, however fast");
        st.zoom = 1;
        e.shift = 0;
        e.turn = -1024;
        e.key = 0;
        for (int i = 0; i < 4; ++i) { ms += 10; roll_input(&e); }
        frame();
    }
    puts("shift + arrows move a bar; the strip of 16 bars follows; help on every page; long knobs speed up cranked, the others step");

    roll_shown(1, OP1F_SHOWN_UP);
    frame();
    assert(shows("drum") && shows("drum 01"));
    roll_shown(0, OP1F_SHOWN_UP);
    frame();

    if (argc > 1) {
        wipe(); forget();
        pat().bars = 2;
        ro_put(&pat(), 0, 16, 60, 100); ro_put(&pat(), 16, 8, 64, 60, 0, 6); ro_put(&pat(), 24, 4, 67, 30, 0, 3); ro_put(&pat(), 32, 32, 72, 127);
        ro_put(&pat(), 80, 12, 62, 90, 0, 9); ro_put(&pat(), 104, 8, 65, 80);
        for (int k = 0; k < 32; ++k) ro_set_point(&pat(), RO_LANE_GATE, k, 4 + (k >> 2));
        st.zoom = 1; st.grid = 2;
        home();
        turn(0, 4);
        frame();
        picture(argv[1]);
        if (argc > 2) {                                   // each page, for a look
            st.pick = PICK_ALL;
            tap(KEY_CHOOSE);
            for (int k = 0; k < PAGES; ++k) {
                go_page(k);
                std::string n = std::string(argv[2]) + PAGE_NAME[k] + ".ppm";
                picture(n.c_str());
            }
        }
    }
    puts("ok: roll's page checks passed");
}
