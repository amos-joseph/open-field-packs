#include <array>
#include "../flamingo.cpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include "../../shot.h"

extern "C" const Op1fCard op1f_card_flamingo = {0};
extern "C" const unsigned op1f_parts_1 = 1;

static std::string svg;
static std::map<std::string, int> ids;
static std::map<void*, std::string> names;
static std::map<std::string, int> shown_now;
static std::map<std::string, std::array<int, 9>> mats;
static std::map<std::string, std::string> kept_text;
static int missing, knobs[4] = {0, 20, 70, 75}, whole_frames, partial_frames;
static std::vector<std::array<int, 4>> redrawn;
static std::vector<std::string> changed;
static unsigned frame_parts, most_parts;

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "flamingo.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
extern "C" void op1f_move(void* p, const int* m) { memcpy(mats[names[p]].data(), m, sizeof(int) * 9); changed.push_back(names[p]); }
extern "C" void op1f_show(void* p, int on) { shown_now[names[p]] = on; changed.push_back(names[p]); }
extern "C" int op1f_text_set(void*, const char*, const char*, int, unsigned) { assert(!"the page draws its own letters"); return 0; }
extern "C" void* op1f_text_node(void*, const char* part) { return op1f_node(nullptr, part); }
static unsigned ms_now = 0, ms_each = 1000;
extern "C" unsigned op1f_ms() { return ms_now += ms_each; }
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { knobs[i] = v; return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void* document) { assert(document); return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_page_parts(const Op1fCard*) { return 1; }
extern "C" int op1f_page_redraw(const Op1fCard*, int x, int y, int w, int h, void* const* parts, unsigned count) {
    assert(count && names[parts[0]] == "bg" && "each rectangle starts from the black ground");
    assert(count <= OP1F_REDRAW_PARTS_MOST && x >= 0 && y >= 0 && x + w <= 480 && y + h <= 224);
    for (unsigned i = 1; i < count; ++i) assert(names[parts[i]] != "bg");
    redrawn.push_back({x, y, x + w, y + h});
    frame_parts += count;
    return 1;
}

static int index_of(const std::string& n) {
    for (int i = 0; i < FL_PARTS; ++i)
        if (n == FL_PART[i].name) return i;
    return -1;
}
// Where a top-level part's box lands under the matrix the page last sent it.
static std::array<int, 4> box_of(const std::string& n) {
    const FlPart& r = FL_PART[index_of(n)];
    std::array<int, 9> m = mats.count(n) ? mats[n] : std::array<int, 9>{1024, 0, 0, 0, 1024, 0, 0, 0, 1024};
    double lx = 1e9, ly = 1e9, hx = -1e9, hy = -1e9;
    for (int k = 0; k < 4; ++k) {
        double x = k & 1 ? r.x1 : r.x0, y = k & 2 ? r.y1 : r.y0;
        double tx = (m[0] * x + m[3] * y + m[6]) / 1024.0, ty = (m[1] * x + m[4] * y + m[7]) / 1024.0;
        lx = fmin(lx, tx); hx = fmax(hx, tx); ly = fmin(ly, ty); hy = fmax(hy, ty);
    }
    return {(int)floor(lx), (int)floor(ly), (int)ceil(hx), (int)ceil(hy)};
}
static bool covered(const std::array<int, 4>& b) {
    int x0 = std::max(b[0], 0), y0 = std::max(b[1], 0), x1 = std::min(b[2], 480), y1 = std::min(b[3], 224);
    if (x1 <= x0 || y1 <= y0) return true;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            bool in = false;
            for (auto& r : redrawn) in = in || (r[0] <= x && x < r[2] && r[1] <= y && y < r[3]);
            if (!in) return false;
        }
    return true;
}
static std::string top_of(const std::string& n) {
    if (n.rfind("neck_", 0) == 0) return "necks";
    if (n.rfind("num_", 0) == 0) return "digits_" + n.substr(4, 1);
    return n;
}
static bool on_of(const std::string& t) { return !shown_now.count(t) ? !FL_PART[index_of(t)].hidden : shown_now[t]; }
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
        for (int k = 0; k < KNOBS; ++k) more_vals[place][k] = FL_START[FL_MANUAL + k];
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
    for (int k = 0; k < KNOBS; ++k) {
        int v = 0;
        op1f_more_get(nullptr, 0, place, (unsigned)k, &v);
        t += std::to_string(v) + (k + 1 < KNOBS ? "," : "]");
    }
    return t;
}

static const unsigned PLACE = 2;
static unsigned shift_held;

static void play(int blocks, int level) {
    static FlState state;
    for (int b = 0; b < blocks; ++b) {
        int l[FL_FRAMES], r[FL_FRAMES];
        for (int k = 0; k < FL_FRAMES; ++k) l[k] = r[k] = (k & 1 ? level : -level);
        Op1fEffectBlock block = {44, PLACE, FL_FRAMES, l, r, knobs, 1, 0, (unsigned)(44100.0 * 60 / 120 / 96 * 262144), 1, &state};
        flamingo_process(&block);
    }
    std::map<std::string, std::array<int, 4>> before;
    std::map<std::string, bool> was;
    for (int i = 0; i < FL_PARTS; ++i) before[FL_PART[i].name] = box_of(FL_PART[i].name), was[FL_PART[i].name] = on_of(FL_PART[i].name);
    changed.clear();
    redrawn.clear();
    frame_parts = 0;
    unsigned whole = page.whole, up = page.up;
    Op1fFrame now = {40, 0, 0, 0, 0, shift_held, 0, &op1f_card_flamingo, 0, nullptr};
    flamingo_frame(&now);
    // the screen swaps between two pictures: what changed on a whole frame is in only one of them, so the next frame has
    // to draw it again
    static std::vector<std::pair<std::string, std::array<int, 4>>> carried;
    static std::map<std::string, bool> carried_was;
    if (whole || page.whole || !up) {
        ++whole_frames;
        carried.clear();
        for (const std::string& n : changed) carried.push_back({top_of(n), before[top_of(n)]}), carried_was[top_of(n)] = was[top_of(n)];
        return;
    }
    ++partial_frames;
    for (auto& [t, box] : carried)
        if ((carried_was[t] && !covered(box)) || (on_of(t) && !covered(box_of(t)))) {
            printf("%s changed on the last whole frame and was not drawn again\n", t.c_str());
            assert(false);
        }
    carried.clear();
    assert(frame_parts <= OP1F_REDRAW_PARTS_MOST && "the base takes at most 160 parts a frame");
    most_parts = frame_parts > most_parts ? frame_parts : most_parts;
    for (const std::string& n : changed) {
        std::string t = top_of(n);
        if ((was[t] && !covered(before[t])) || (on_of(t) && !covered(box_of(t)))) {
            printf("%s changed outside the redrawn rectangles\n", n.c_str());
            assert(false);
        }
    }
}

static void frames(int n) { for (int i = 0; i < n; ++i) play(12, 1 << 28); }

static std::string cell(int i) {
    static const char* MODE[3] = {"STRUT", "DUNK", "SING"};
    static const char* RATE[6] = {"4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8"};
    static const char* NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    std::string out;
    if (i == 0) for (int k = 0; k < 3; ++k) if (shown_now["mode_" + std::to_string(k)]) out += MODE[k];
    if (i == 0) for (int k = 0; k < 12; ++k) if (shown_now["note_" + std::to_string(k)]) out += NOTE[k];
    if (i == 0) for (int k = 2; k < 6; ++k) if (shown_now["oct_" + std::to_string(k)]) out += std::to_string(k);
    if (i == 1) for (int k = 0; k < 6; ++k) if (shown_now["rate_" + std::to_string(k)]) out += RATE[k];
    if (i == 1 && shown_now["rate_hz"]) {
        std::string hz;
        for (int c = 0; c < 3; ++c) for (int d = 0; d < 10; ++d) if (shown_now["rnum_" + std::to_string(c) + "_" + std::to_string(d)]) hz += std::to_string(d);
        out += hz.substr(0, 1) + "." + hz.substr(1) + " HZ";
    }
    if (i == 3 && shown_now["sign_minus"]) out += "-";
    if (i == 3 && shown_now["sign_plus"]) out += "+";
    std::string digits;
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d)
            if (shown_now["num_" + std::to_string(i) + "_" + std::to_string(c) + "_" + std::to_string(d)]) digits += std::to_string(d);
    if (i == 3) digits = std::string(digits.rbegin(), digits.rend());
    return out + digits;
}
static std::string corners() { return cell(0) + " " + cell(1) + " " + cell(2) + " " + cell(3); }
static int names_shown(int layer) { int n = 0; for (int i = 0; i < 4; ++i) n += shown_now["name_" + std::to_string(i) + "_" + std::to_string(layer)]; return n; }

int main(int argc, char** argv) {
    if (argc > 2) shot_knobs(argv + 2, knobs, sizeof knobs / sizeof *knobs);
    FILE* f = fopen("../flamingo.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    for (size_t at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) {
        size_t end = svg.find('"', at + 4);
        ids[svg.substr(at + 4, end - at - 4)] = 0;
    }
    flamingo_shown(PLACE, OP1F_SHOWN_UP);
    play(1, 1 << 28);
    assert(missing == 0 && "every part the page uses is in the picture");
    assert(shown_now.count("status_off") && !shown_now["status_off"] && "the off card is hidden from the first frame");
    printf("corners: %s\n", corners().c_str());
    assert(corners() == "STRUT 0.25 HZ 70 +50" && names_shown(0) == 4 && names_shown(1) == 0);
    if (argc > 1) {
        kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "flamingo_shift")] = "[40,80,60,30]";
        flamingo_changed(OP1F_KEEP_SYNTH, PLACE, 1);
        frames(8);
        return shot(argv[1], shown_now, mats), 0;
    }
    printf("depth's digits shift %.2f px to centre; color's sign sits %.2f px left of the edge\n", -mats["digits_2"][6] / 1024.0, -mats["sign_plus"][6] / 1024.0);
    assert(mats["digits_2"][6] == -((2 * 8786 - 2130) >> 1) && mats["sign_plus"][6] == -(2 * 8786 - 2130 + 2130) && "the row is justified");

    knobs[3] = 20;
    play(1, 1 << 28);
    assert(cell(3) == "-60" && "below the middle, color is hollow and shows a minus");
    knobs[3] = 50;
    play(1, 1 << 28);
    assert(cell(3) == "0" && !shown_now["sign_plus"] && !shown_now["sign_minus"]);
    knobs[3] = 75;

    shift_held = 1;
    play(1, 1 << 28);
    printf("with shift: %s\n", corners().c_str());
    assert(corners() == "40 50 60 30" && names_shown(1) == 4 && names_shown(0) == 0 && "shift shows manual, mix, tone and width");

    Op1fInput turn = {40, OP1F_TURN, 0, 1024, 0, 0, 1, 1, nullptr, 0};
    assert(flamingo_input(&turn) == 1);
    turn.key = 3;
    turn.turn = -1024;
    assert(flamingo_input(&turn) == 1);
    play(1, 1 << 28);
    printf("after a tick of manual and one back of width: %s, kept %s\n", corners().c_str(), more_text(PLACE).c_str());
    assert(corners() == "41 50 60 29" && more_text(PLACE) == "[41,50,60,29]" && "one a detent");
    turn.key = 1;
    turn.turn = 3072;
    flamingo_input(&turn);
    play(1, 1 << 28);
    assert(corners() == "41 53 60 29" && "a turn of three steps in one event moves three");

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "flamingo_shift")] = "[30,100,20,0]";
    flamingo_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    knobs[0] = FL_TUNE;
    play(1, 1 << 28);
    printf("a loaded sound in tune mode: %s\n", corners().c_str());
    assert(corners() == "A#2 100 20 0" && "in tune mode, manual is a note");
    assert(more_text(PLACE) == "[30,100,20,0]" && !kept_text.count(slot(OP1F_KEEP_SYNTH, PLACE, "flamingo_shift")) &&
           "an old sound's shift values move to more values once");

    {
        static FlState state;
        int l[FL_FRAMES] = {}, r[FL_FRAMES] = {}, more[4] = {11, 12, 13, 14};
        Op1fEffectBlockMore block = {{52, PLACE, FL_FRAMES, l, r, knobs, 1, 0, 1u << 20, 1, &state}, more, 4};
        flamingo_process(&block.block);
        assert(fl_extra_of(PLACE, 0) == 11 && fl_extra_of(PLACE, 3) == 14 && "process plays the more values it is handed");
        block.block.place = OP1F_PLACE_HOSTED;
        fl_extra[OP1F_PLACE_HOSTED][0] = 0;
        flamingo_process(&block.block);
        assert(fl_extra_of(OP1F_PLACE_HOSTED, 0) == FL_START[FL_MANUAL] && "a wagon keeps its own saved values");
        for (int k = 0; k < KNOBS; ++k) op1f_more_get(nullptr, 0, PLACE, (unsigned)k, &more[k]), fl_extra[PLACE][k] = more[k] + 1;
    }

    shift_held = 0;
    turn.shift = 0;
    turn.key = 0;
    turn.turn = -1024;
    assert(flamingo_input(&turn) == 1);
    turn.key = 2;
    assert(flamingo_input(&turn) == 1 && "the pack turns depth too");
    turn.turn = 1024;
    flamingo_input(&turn);
    knobs[1] = 84;
    play(1, 1 << 28);
    printf("mode down one, rate at 84: %s\n", corners().c_str());
    assert(corners() == "DUNK 1/4 70 +50");

    knobs[0] = FL_JET;
    knobs[2] = 100;
    frames(8);
    auto visible = [] { std::string on; int count = shown_now["neck_still"]; if (count) on = "neck_still"; for (auto& [k, v] : shown_now) if (v && k.rfind("neck_", 0) == 0 && k != "neck_still") { ++count; on = k; } return std::make_pair(count, on); };
    std::string last = visible().second;
    int changes = 0;
    for (int i = 0; i < 64; ++i) {
        frames(1);
        auto [count, on] = visible();
        assert(count == 1 && "one neck at a time");
        if (on != last) ++changes;
        last = on;
    }
    printf("depth 100: the neck changed pose %d times in 64 frames, now %s\n", changes, last.c_str());
    assert(changes >= 4 && last.rfind("neck_2_", 0) == 0 && "a wave runs up the neck, in the biggest size");
    knobs[2] = 0;
    frames(8);
    assert(visible() == std::make_pair(1, std::string("neck_still")) && "depth 0 holds the neck still");
    assert(shown_now["ring_0"] && !shown_now["ring_3"] && "color +50 sends two rings");
    knobs[3] = 50;
    frames(4);
    assert(!shown_now["ring_0"] && "no color, no rings");

    knobs[3] = 75;
    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "flamingo_shift")] = "[100,80,20,100]";
    flamingo_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    frames(8);
    printf("manual 100 wades %.1f px; width 100 spreads the pads %.1f px each way\n", mats["bird"][6] / 1024.0, mats["pads_r"][6] / 1024.0);
    assert(mats["bird"][6] == 50 * 819 && mats["pads_l"][6] == -100 * 256 && mats["pads_r"][6] == 100 * 256 && "manual wades, width spreads the pads");
    assert(shown_now["flock_0"] && shown_now["flock_1"] && "mix 80 brings both friends");
    assert(shown_now["moon"] && !shown_now["sun"] && mats["moon"][7] == 40 * 1024 && "a dark tone is night, the moon up by how dark");
    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "flamingo_shift")] = "[50,20,90,0]";
    flamingo_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    frames(8);
    assert(!shown_now["flock_0"] && shown_now["sun"] && !shown_now["moon"] && mats["sun"][7] == 30 * 1024 && "mix 20 is alone; a bright tone is a high sun");

    knobs[0] = FL_TAPE;
    knobs[2] = 100;
    knobs[1] = 49;
    int dunks = 0;
    for (int i = 0; i < 64; ++i) { frames(1); dunks += shown_now["neck_dunk"]; }
    printf("dunk: the head was in the pond on %d of 64 frames\n", dunks);
    assert(dunks > 0 && dunks < 48 && "dunk mode dips at the bottom of each sweep");
    knobs[0] = FL_TUNE;
    frames(8);
    int y0 = mats["sing_0"][7];
    frames(4);
    assert(shown_now["sing_0"] && shown_now["sing_1"] && !shown_now["neck_dunk"] && mats["sing_0"][7] != y0 && "sing sends notes up from the beak");
    knobs[0] = FL_JET;
    frames(4);
    assert(!shown_now["sing_0"] && "only sing has notes");

    flamingo_shown(PLACE, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
    play(1, 0);
    assert(shown_now["status_off"] && "switched off says so");
    printf("%d frames redrawn in parts, %d whole, at most %u parts a frame\n", partial_frames, whole_frames, most_parts);
    assert(partial_frames > 150 && whole_frames <= 2 && "after the first frames only the changed parts are drawn");

    flamingo_shown(PLACE, 0);
    play(1, 0);
    flamingo_shown(PLACE, OP1F_SHOWN_UP);
    int before = whole_frames;
    frames(4);
    assert(whole_frames == before + 2 && shown_now["status_off"] == 0 && "the page comes back up whole, then in parts");
    puts("ok: flamingo's page checks passed");
}
