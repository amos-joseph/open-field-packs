#include "../laundromat.cpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "../../shot.h"

extern "C" const Op1fCard op1f_card_laundromat = {0};
extern "C" const unsigned op1f_parts_1 = 1;

static std::string svg;
static std::map<std::string, int> ids;
static std::map<void*, std::string> names;
static std::map<std::string, int> shown_now;
static std::map<std::string, std::array<int, 9>> mats;
static std::map<std::string, std::string> kept_text;
static int missing, knobs[4] = {66, 55, 60, 60}, whole_frames, partial_frames, most_rects, most_parts;
static std::vector<std::array<int, 4>> redrawn;
static std::vector<std::string> changed;
static unsigned frame_rects, frame_parts, asked;

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "laundromat.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
extern "C" void op1f_move(void* p, const int* m) { memcpy(mats[names[p]].data(), m, sizeof(int) * 9); changed.push_back(names[p]); }
extern "C" void op1f_show(void* p, int on) { shown_now[names[p]] = on; changed.push_back(names[p]); }
static unsigned ms_now = 0, ms_each = 1000;
extern "C" unsigned op1f_ms() { return ms_now += ms_each; }
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { knobs[i] = v; return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void* document) { assert(document); return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_page_parts(const Op1fCard*) { asked = 1; return 1; }
extern "C" int op1f_page_redraw(const Op1fCard*, int x, int y, int w, int h, void* const* parts, unsigned count) {
    assert(count && x >= 0 && y >= 0 && x + w <= 480 && y + h <= 224);
    std::set<std::string> seen;
    for (unsigned i = 0; i < count; ++i) {
        assert(parts[i] && "no part is 0");
        assert(seen.insert(names[parts[i]]).second && "no part twice in one rectangle");
    }
    redrawn.push_back({x, y, x + w, y + h});
    ++frame_rects;
    frame_parts += count;
    return 1;
}
static std::string slot(unsigned where, unsigned which, const char* key) { return std::to_string(where) + "/" + std::to_string(which) + "/" + key; }
extern "C" int op1f_value_get(const Op1fCard*, unsigned where, unsigned which, const char* key, char* out, unsigned room) {
    auto it = kept_text.find(slot(where, which, key));
    if (it == kept_text.end()) return -1;
    assert(it->second.size() + 1 <= room);
    strcpy(out, it->second.c_str());
    return (int)it->second.size();
}
extern "C" int op1f_value_set(const Op1fCard*, unsigned where, unsigned which, const char* key, const char* text) {
    if (!text) kept_text.erase(slot(where, which, key));
    else kept_text[slot(where, which, key)] = text;
    return 0;
}
static std::map<unsigned, std::array<int, 5>> more_vals;
extern "C" int op1f_more_get(const Op1fCard*, unsigned, unsigned place, unsigned i, int* out) {
    if (!more_vals.count(place))
        for (int k = 0; k < LA_EXTRAS; ++k) more_vals[place][k] = LA_START[LA_TEMP + k];
    *out = more_vals[place][i];
    return 0;
}
extern "C" int op1f_more_set(const Op1fCard* c, unsigned a, unsigned place, unsigned i, int v) {
    int was = 0;
    op1f_more_get(c, a, place, i, &was);
    more_vals[place][i] = v;
    return 0;
}
static std::string more_text(unsigned place) {
    std::string t = "[";
    for (int k = 0; k < LA_EXTRAS; ++k) {
        int v = 0;
        op1f_more_get(nullptr, 0, place, (unsigned)k, &v);
        t += std::to_string(v) + (k + 1 < LA_EXTRAS ? "," : "]");
    }
    return t;
}

// Where a part of the page lies: a washer's front, the clock, or the dials.
static std::array<int, 4> region_of(const std::string& n) {
    static const char* WASHER[] = {"eye_", "mouth_", "water_", "waters_", "bubs_", "bub_", "drum_", "wash_", "steam_", "frost_", "face_", "rim_", "door_"};
    for (const char* stem : WASHER)
        if (n.compare(0, strlen(stem), stem) == 0) {
            int m = atoi(n.c_str() + strlen(stem));
            return {LA_ROW_X + m * LA_ROW_W + 1, LA_FRONT_Y, LA_ROW_X + m * LA_ROW_W + LA_ROW_W - 1, LA_FRONT_Y + LA_FRONT_H};
        }
    if (n.compare(0, 5, "hand_") == 0) return {LA_CLOCK_X, LA_CLOCK_Y, LA_CLOCK_X + LA_CLOCK_S, LA_CLOCK_Y + LA_CLOCK_S};
    if (n == "status_off") return {0, 0, 480, 224};
    return {LA_DIALS_X, LA_DIALS_Y, LA_DIALS_X + LA_DIALS_W, LA_DIALS_Y + LA_DIALS_H};
}
static bool covered(const std::array<int, 4>& b) {
    for (auto& r : redrawn)
        if (r[0] <= b[0] && r[1] <= b[1] && b[2] <= r[2] && b[3] <= r[3]) return true;
    return false;
}

static const unsigned PLACE = 3;
static unsigned shift_held;
static LaState state;

static void frame(int blocks, int level) {
    for (int b = 0; b < blocks; ++b) {
        int l[LA_FRAMES], r[LA_FRAMES];
        for (int k = 0; k < LA_FRAMES; ++k) l[k] = r[k] = (k & 1 ? level : -level);
        Op1fEffectBlock block = {44, PLACE, LA_FRAMES, l, r, knobs, 1, 0, (unsigned)(44100.0 * 60 / 120 / 96 * 262144), 1, &state};
        laundromat_process(&block);
    }
    changed.clear();
    redrawn.clear();
    frame_rects = frame_parts = asked = 0;
    Op1fFrame now = {40, 0, 0, 0, 0, shift_held, 0, &op1f_card_laundromat, 0, nullptr};
    laundromat_frame(&now);
    // The screen swaps between two pictures: what changed on a whole frame is in only one of them, so a partial frame
    // right after it draws it again (two whole frames in a row draw both).
    static std::vector<std::string> carried;
    if (!asked) {
        assert(!frame_rects && "no rectangles in a frame that does not ask");
        ++whole_frames;
        carried = changed;
        return;
    }
    ++partial_frames;
    assert(frame_rects <= OP1F_REDRAWS_MOST && "the base takes at most 8 rectangles a frame");
    assert(frame_parts <= OP1F_REDRAW_PARTS_MOST && "the base takes at most 160 parts a frame");
    most_rects = std::max(most_rects, (int)frame_rects);
    most_parts = std::max(most_parts, (int)frame_parts);
    for (const std::string& n : carried)
        if (!covered(region_of(n))) { printf("%s changed on a whole frame and was not drawn again\n", n.c_str()); assert(false); }
    carried.clear();
    for (const std::string& n : changed)
        if (!covered(region_of(n))) { printf("%s changed outside the redrawn rectangles\n", n.c_str()); assert(false); }
}

static std::string dials() {
    std::string out;
    for (int i = 0; i < 4; ++i) {
        for (int l = 0; l < 2; ++l)
            if (shown_now["name_" + std::to_string(i) + "_" + std::to_string(l)]) out += (l ? "^" : "");
        for (int k = 0; k < LA_RATES; ++k) if (shown_now["rate_" + std::to_string(k)]) out += i == 0 ? "r" + std::to_string(k) : "";
        for (int k = 0; k < LA_LOADS; ++k) if (i == 2 && shown_now["load_" + std::to_string(k)]) out += "load" + std::to_string(k);
        for (int c = 0; c < 3; ++c)
            for (int d = 0; d < 10; ++d)
                if (shown_now["num_" + std::to_string(i) + "_" + std::to_string(c) + "_" + std::to_string(d)]) out += std::to_string(d);
        out += i < 3 ? " " : "";
    }
    return out;
}

int main(int argc, char** argv) {
    if (argc > 2) shot_knobs(argv + 2, knobs, sizeof knobs / sizeof *knobs);
    FILE* f = fopen("../laundromat.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    for (size_t at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) {
        size_t end = svg.find('"', at + 4);
        ids[svg.substr(at + 4, end - at - 4)] = 0;
    }
    la_clear(&state);
    laundromat_shown(PLACE, OP1F_SHOWN_UP);
    frame(1, 0);
    assert(missing == 0 && "every part the page uses is in the picture");
    printf("dials: %s\n", dials().c_str());
    assert(dials() == "r2 55 60 60" && "cycle 66 is 1/8, then suds, soak and rinse");
    if (argc > 1) return shot(argv[1], shown_now, mats), 0;

    shift_held = 1;
    frame(1, 0);
    printf("with shift: %s\n", dials().c_str());
    assert(dials() == "^58 ^20 ^load0 ^0" && "shift shows temp (in degrees), wobble, load and tumble");
    Op1fInput turn = {40, OP1F_TURN, 3, 1024, 0, 0, 1, 1, nullptr, 0};
    assert(laundromat_input(&turn) == 1 && laundromat_input(&turn) == 1);
    frame(1, 0);
    printf("two ticks of tumble: %s, kept %s\n", dials().c_str(), more_text(PLACE).c_str());
    assert(dials() == "^58 ^20 ^load0 ^2" && more_text(PLACE) == "[55,20,0,2,0]" && "one a detent");
    turn.turn = 3072;
    laundromat_input(&turn);
    frame(1, 0);
    assert(dials() == "^58 ^20 ^load0 ^5" && "a turn of three steps in one event moves three");
    turn.turn = -3072;
    laundromat_input(&turn);
    frame(1, 0);
    assert(dials() == "^58 ^20 ^load0 ^2");

    shift_held = 0;
    Op1fInput click = {40, OP1F_DOWN, SPIN_CLICK, 0, 0, 0, 0, 1, nullptr, 1};
    assert(laundromat_input(&click) == 1 && "the orange knob's click is the pack's");
    click.what = OP1F_UP;
    assert(laundromat_input(&click) == 1);
    frame(1, 0);
    printf("a click of the orange knob: kept %s, eyes dizzy %d\n", more_text(PLACE).c_str(), shown_now["eye_0_3"]);
    assert(la_extra_of(PLACE, LA_SPIN - LA_TEMP) == 1 && more_text(PLACE) == "[55,20,0,2,1]");
    for (int i = 0; i < 4; ++i) frame(1, 0);
    assert(shown_now["eye_0_3"] && shown_now["water_0_6_0"] && "spin: the washers get dizzy and drain");
    assert(shown_now["spin_on"] && !shown_now["name_3_0"] && "rinse's name reads spin while it's on");
    click.what = OP1F_DOWN_SHIFT;
    assert(laundromat_input(&click) == 0 && "shift and click goes on to the firmware");
    click.what = OP1F_DOWN;
    laundromat_input(&click);
    frame(1, 0);
    assert(la_extra_of(PLACE, LA_SPIN - LA_TEMP) == 0 && "a second click stops it");
    assert(!shown_now["spin_on"] && shown_now["name_3_0"]);
    turn.shift = 0;
    turn.key = 3;
    assert(laundromat_input(&turn) == 1 && "the pack turns rinse too");
    turn.turn = -turn.turn;
    laundromat_input(&turn);

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, KEY)] = "[30,40,2,1]";
    laundromat_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    frame(1, 0);
    printf("a version 1 sound kept [30,40,2,1]: temp %d wobble %d load %d tumble %d spin %d\n", la_extra_of(PLACE, 0), la_extra_of(PLACE, 1),
           la_extra_of(PLACE, 2), la_extra_of(PLACE, 3), la_extra_of(PLACE, 4));
    assert(la_extra_of(PLACE, 0) == 30 && la_extra_of(PLACE, 1) == 40 && la_extra_of(PLACE, 2) == 2 && la_extra_of(PLACE, 3) == 0 && la_extra_of(PLACE, 4) == 1);

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, KEY)] = "[90,100,2,100,0]";
    laundromat_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    knobs[2] = 70;
    knobs[3] = 100;
    int shook = 0, sloshed = 0, steam_flips = 0, last_steam = -1, most_dx = 0;
    for (int i = 0; i < 400; ++i) {
        frame(12, i % 40 < 4 ? 1 << 29 : 0);
        int dx = mats["door_0"][6];
        most_dx = std::max(most_dx, abs(dx));
        shook += dx != 0;
        sloshed += mats["waters_0"][1] != 0;
        int s = shown_now["steam_2_1"];
        steam_flips += last_steam >= 0 && s != last_steam;
        last_steam = s;
        if (i < 4) continue;
        assert(shown_now["wash_0_2"] && !shown_now["wash_0_0"] && "a large load");
        assert(!shown_now["frost_0"] && (shown_now["steam_0_0"] || shown_now["steam_0_1"]) && "hot: steam");
        assert(shown_now["water_0_4_2"] && "soak 70 at the fifth level, rinse 100 with the highest waves");
    }
    printf("wobble 100: the first washer shook on %d of 400 frames (at most %.2f px), its water sloshed on %d, the steam swayed %d times\n",
           shook, most_dx / 1024.0, sloshed, steam_flips);
    assert(shook > 20 && sloshed > 20 && steam_flips > 10 && most_dx <= 1024 && "the washers shake and slosh as their repeats play");

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, KEY)] = "[10,0,0,0,0]";
    laundromat_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    for (int i = 0; i < 8; ++i) frame(12, 0);
    assert(shown_now["frost_5"] && !shown_now["steam_5_0"] && !shown_now["steam_5_1"] && shown_now["wash_5_0"] && "cold: frost, and a small load");

    laundromat_shown(PLACE, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
    frame(1, 0);
    frame(1, 0);
    laundromat_shown(PLACE, OP1F_SHOWN_UP);
    for (int i = 0; i < 60; ++i) frame(12, i % 10 < 2 ? 1 << 29 : 0);
    printf("%d frames redrawn in parts (at most %d rectangles and %d parts), %d whole\n", partial_frames, most_rects, most_parts, whole_frames);
    puts("ok: laundromat's page checks passed");
}
