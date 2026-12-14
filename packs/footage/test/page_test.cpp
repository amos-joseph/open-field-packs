#include <array>
#include "../footage.cpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include "../../shot.h"

extern "C" const Op1fCard op1f_card_footage = {0};
extern "C" const unsigned op1f_parts_1 = 1;

static std::string svg;
static std::map<std::string, int> ids;
static std::map<void*, std::string> names;
static std::map<std::string, int> shown_now;
static std::map<std::string, std::array<int, 9>> mats;
static std::map<std::string, std::string> kept_text;
static int missing, knobs[4] = {0, 20, 70, 50}, whole_frames, partial_frames;
static std::vector<std::array<int, 4>> redrawn;
static std::vector<std::string> changed;
static int top_rects;
static unsigned frame_parts, band_parts, band_frames, plain_parts, plain_frames;

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "footage.svg") == 0 ? (void*)&svg : nullptr; }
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
    if (y < 2) {
        bool lid = false;
        for (unsigned i = 0; i < count; ++i) lid = lid || names[parts[i]] == "lid";
        assert(lid && "a rectangle at the top edge draws the black strip over it");
        ++top_rects;
    }
    redrawn.push_back({x, y, x + w, y + h});
    frame_parts += count;
    return 1;
}

static int index_of(const std::string& n) {
    for (int i = 0; i < FT_PARTS; ++i)
        if (n == FT_PART[i].name) return i;
    return -1;
}
// Where a top-level part's box lands under the matrix the page last sent it.
static std::array<int, 4> box_of(const std::string& n) {
    const FtPart& r = FT_PART[index_of(n)];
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
    return n == "leg_n_w" || n == "leg_f_w" || n == "arm_n_w" || n == "arm_f_w" || n == "eyes" || n == "eye_side" ? "fig_w" : n;
}
static bool on_of(const std::string& t) { return !shown_now.count(t) ? !FT_PART[index_of(t)].hidden : shown_now[t]; }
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
        for (int k = 0; k < KNOBS; ++k) more_vals[place][k] = VH_START[VH_TONE + k];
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
    static VhState state;
    for (int b = 0; b < blocks; ++b) {
        int l[VH_FRAMES], r[VH_FRAMES];
        for (int k = 0; k < VH_FRAMES; ++k) l[k] = r[k] = (k & 1 ? level : -level);
        Op1fEffectBlock block = {44, PLACE, VH_FRAMES, l, r, knobs, 1, 0, (unsigned)(44100.0 * 60 / 120 / 96 * 262144), 1, &state};
        footage_process(&block);
    }
    std::map<std::string, std::array<int, 4>> before;
    std::map<std::string, bool> was;
    for (int i = 0; i < FT_PARTS; ++i) before[FT_PART[i].name] = box_of(FT_PART[i].name), was[FT_PART[i].name] = on_of(FT_PART[i].name);
    changed.clear();
    redrawn.clear();
    frame_parts = 0;
    unsigned whole = page.whole, up = page.up;
    Op1fFrame now = {40, 0, 0, 0, 0, shift_held, 0, &op1f_card_footage, 0, nullptr};
    footage_frame(&now);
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
    if (shown_now["band"]) band_parts += frame_parts, ++band_frames;
    else plain_parts += frame_parts, ++plain_frames;
    for (const std::string& n : changed) {
        std::string t = top_of(n);
        if ((was[t] && !covered(before[t])) || (on_of(t) && !covered(box_of(t)))) {
            printf("%s changed outside the redrawn rectangles\n", n.c_str());
            assert(false);
        }
    }
}

static std::string cell(int i) {
    static const char* MODE[5] = {"VHS", "TAPE", "I", "II", "I+II"};
    static const char* RATE[6] = {"4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8"};
    std::string out;
    if (i == 0) for (int k = 0; k < 5; ++k) if (shown_now["mode_" + std::to_string(k)]) out += MODE[k];
    if (i == 1) for (int k = 0; k < 6; ++k) if (shown_now["rate_" + std::to_string(k)]) out += RATE[k];
    if (i == 1 && shown_now["rate_hz"]) {
        std::string hz;
        for (int c = 0; c < 3; ++c) for (int d = 0; d < 10; ++d) if (shown_now["rnum_" + std::to_string(c) + "_" + std::to_string(d)]) hz += std::to_string(d);
        out += hz.substr(0, 1) + "." + hz.substr(1) + " HZ";
    }
    std::string digits;
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d)
            if (shown_now["num_" + std::to_string(i) + "_" + std::to_string(c) + "_" + std::to_string(d)]) digits += std::to_string(d);
    if (i & 1) digits = std::string(digits.rbegin(), digits.rend());
    return out + digits;
}
static std::string spine() { return cell(0) + " " + cell(1) + " " + cell(2) + " " + cell(3); }
static int names_shown(int layer) { int n = 0; for (int i = 0; i < 4; ++i) n += shown_now["name_" + std::to_string(i) + "_" + std::to_string(layer)]; return n; }
static double angle_of(const char* part) { const std::array<int, 9>& m = mats[part]; return atan2(m[1], m[0]); }
static std::string counter() { std::string out; for (int c = 0; c < 5; ++c) for (int d = 0; d < 10; ++d) if (shown_now["tc_" + std::to_string(c) + "_" + std::to_string(d)]) out += std::to_string(d); return out; }

int main(int argc, char** argv) {
    if (argc > 2) shot_knobs(argv + 2, knobs, sizeof knobs / sizeof *knobs);
    FILE* f = fopen("../footage.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    for (size_t at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) {
        size_t end = svg.find('"', at + 4);
        ids[svg.substr(at + 4, end - at - 4)] = 0;
    }
    footage_shown(PLACE, OP1F_SHOWN_UP);
    play(1, 1 << 28);
    assert(missing == 0 && "every part the page uses is in the picture");
    assert(shown_now.count("status_off") && !shown_now["status_off"] && "the off card is hidden from the first frame");
    printf("spine: %s\n", spine().c_str());
    assert(spine() == "VHS 0.25 HZ 70 50" && names_shown(0) == 4 && names_shown(1) == 0);
    if (argc > 1) {
        page.walk = 0x7c000000u;
        play(1, 1 << 28);
        return shot(argv[1], shown_now, mats), 0;
    }

    shift_held = 1;
    play(1, 1 << 28);
    printf("with shift: %s\n", spine().c_str());
    assert(spine() == "50 0 50 100" && names_shown(1) == 4 && names_shown(0) == 0 && "shift shows tone, hiss, track and width");

    Op1fInput turn = {40, OP1F_TURN, 0, 1024, 0, 0, 1, 1, nullptr, 0};
    assert(footage_input(&turn) == 1 && footage_input(&turn) == 1);
    turn.key = 3;
    turn.turn = -1024;
    assert(footage_input(&turn) == 1);
    play(1, 1 << 28);
    printf("after two ticks of tone and one back of width: %s, kept %s\n", spine().c_str(), more_text(PLACE).c_str());
    assert(spine() == "52 0 50 99" && more_text(PLACE) == "[52,0,50,99]" && "shift turns are kept with the sound");
    turn.key = 1;
    turn.turn = 3072;
    footage_input(&turn);
    play(1, 1 << 28);
    assert(spine() == "52 3 50 99" && "a turn of three steps in one event moves three");

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] = "[10,0,100,40]";
    footage_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    play(1, 1 << 28);
    printf("a loaded sound's values: %s\n", spine().c_str());
    assert(spine() == "10 0 100 40" && vh_extra_of(PLACE, 3) == 40 && "a load is read back and reaches the sound");

    shift_held = 0;
    turn.shift = 0;
    turn.key = 0;
    turn.turn = 1024;
    assert(footage_input(&turn) == 1);
    turn.key = 2;
    assert(footage_input(&turn) == 1 && "the pack turns depth too");
    turn.turn = -1024;
    footage_input(&turn);
    knobs[1] = 84;
    play(1, 1 << 28);
    printf("mode up one, rate at 84: %s\n", spine().c_str());
    assert(spine() == "TAPE 1/4 70 50");
    knobs[1] = 49;
    play(1, 1 << 28);
    printf("rate at 49: %s, its name %.2f px left\n", spine().c_str(), -mats["name_1_0"][6] / 1024.0);
    assert(spine() == "TAPE 9.99 HZ 70 50" && mats["name_1_0"][6] == -(51118 + 5652) && "the free half shows its speed");
    knobs[1] = 84;
    play(1, 1 << 28);
    printf("the rate's name moved %.2f px left for 1/4\n", -mats["name_1_0"][6] / 1024.0);
    assert(mats["name_1_0"][6] == -(21135 + 5652) && mats["name_3_0"][6] == -(2 * 8110 - 1966 + 5652) && "right-hand names sit a space left of their values");

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] = "[50,30,50,100]";
    footage_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    knobs[1] = 0;
    knobs[3] = 0;
    int x0 = mats["fig_w"][6], legs_moved = 0;
    double l0 = angle_of("leg_n_w");
    for (int i = 0; i < 60; ++i) {
        play(12, 1 << 28);
        if (angle_of("leg_n_w") != l0) ++legs_moved;
        l0 = angle_of("leg_n_w");
        assert(!shown_now["eyes"] && shown_now["eye_side"] && "at mix 0 he never looks");
    }
    int x1 = mats["fig_w"][6];
    printf("loud: bigfoot walked %.1f px, his near leg moved on %d of 60 frames, the clock reads %s\n",
           (x1 - x0) / 1024.0, legs_moved, counter().c_str());
    assert(x1 > x0 && legs_moved >= 50 && "he walks every frame");
    assert(counter() == "30401" && "the clock runs a second for every 60 frames");
    const unsigned spots[4] = {0x10000000u, 0x50000000u, 0x7c000000u, 0x80000000u};
    knobs[3] = 84;
    for (unsigned at : spots) {
        page.walk = at;
        play(1, 1 << 28);
        assert(!shown_now["eyes"] && shown_now["eye_side"] && "under mix 85 he never looks");
    }
    knobs[3] = 85;
    page.walk = 0x50000000u;
    play(1, 1 << 28);
    assert(!shown_now["eyes"] && "at mix 85 he looks only as he passes the middle");
    page.walk = 0x7c000000u;
    play(1, 1 << 28);
    assert(shown_now["eyes"] && !shown_now["eye_side"]);
    knobs[3] = 100;
    for (unsigned at : spots) {
        page.walk = at;
        play(1, 1 << 28);
        assert(shown_now["eyes"] && !shown_now["eye_side"] && "at mix 100 he stares the whole way");
    }
    for (int i = 0; i < 4; ++i) play(40, 0);
    int still_x = mats["fig_w"][6];
    for (int i = 0; i < 32; ++i) play(12, 0);
    assert(mats["fig_w"][6] != still_x && "he keeps walking in silence");
    assert(!mats.count("scene") && !shown_now["band"] && !shown_now["speck_0"] && "silence stops the glitches and the snow");

    page.walk = 0xff000000u;
    for (int i = 0; i < 4; ++i) play(1, 0);
    int end_x = 240 + mats["fig_w"][6] / 1024;
    page.walk = 0;
    for (int i = 0; i < 4; ++i) play(1, 0);
    int start_x = 240 + mats["fig_w"][6] / 1024;
    printf("the loop: he leaves at x %d and comes back at x %d\n", end_x, start_x);
    assert(end_x - 23 > 480 && start_x + 43 < 0 && "he walks off one side and on at the other, out of sight");


    {
        knobs[0] = 0; knobs[2] = 70; knobs[3] = 50;
        double cost[2];
        int glitches = 0;
        for (int t = 0; t < 2; ++t) {
            kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] = t ? "[50,30,100,100]" : "[50,30,0,100]";
            footage_changed(OP1F_KEEP_SYNTH, PLACE, 1);
            band_parts = band_frames = plain_parts = plain_frames = 0;
            bool was = false;
            for (int i = 0; i < 2000; ++i) {
                play(12, 1 << 28);
                glitches += t && shown_now["band"] && !was;
                was = shown_now["band"];
            }
            cost[t] = (band_parts + plain_parts) / (double)(band_frames + plain_frames);
        }
        printf("a walk across: %.1f parts a frame at track 0, %.1f at track 100 with %d tracking glitches\n", cost[0], cost[1], glitches);
        assert(glitches >= 15 && glitches <= 40 && "track 100 glitches about once a second");
        kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] = "[50,30,10,100]";
        footage_changed(OP1F_KEEP_SYNTH, PLACE, 1);
        int rare = 0;
        bool on = false;
        for (int i = 0; i < 2000; ++i) {
            play(12, 1 << 28);
            rare += shown_now["band"] && !on;
            on = shown_now["band"];
        }
        printf("track 10: %d tracking glitches in the same time\n", rare);
        assert(rare >= 2 && rare * 3 < glitches && "higher track glitches more often");
        assert(cost[1] < cost[0] * 1.25 && "a still band costs only as it comes and goes");
    }
    {
        // rate sets how quick his steps are, width how wide his arms swing, depth how much his pace wavers
        struct Walk { int steps; double arm, slowest, fastest; };
        auto walk = [](int rate, int width, int depth) {
            knobs[0] = 0; knobs[1] = rate; knobs[2] = depth; knobs[3] = 50;
            char kept[40];
            snprintf(kept, sizeof kept, "[50,0,0,%d]", width);
            kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] = kept;
            footage_changed(OP1F_KEEP_SYNTH, PLACE, 1);
            page.walk = 0x20000000u;
            Walk w = {0, 0, 1e9, 0};
            double was = angle_of("leg_n_w");
            int last_x = mats["fig_w"][6];
            for (int i = 0; i < 600; ++i) {
                play(12, 1 << 28);
                double leg = angle_of("leg_n_w");
                w.steps += (leg > 0) != (was > 0);
                was = leg;
                w.arm = fmax(w.arm, fabs(angle_of("arm_f_w")));
                double moved = (mats["fig_w"][6] - last_x) / 1024.0;
                last_x = mats["fig_w"][6];
                if (i > 0) w.slowest = fmin(w.slowest, moved), w.fastest = fmax(w.fastest, moved);
            }
            return w;
        };
        Walk slow = walk(0, 100, 0), quick = walk(100, 100, 0), close = walk(20, 0, 0), deep = walk(20, 100, 100);
        printf("10 s: %d steps at rate 0, %d at 100; arms to %.1f deg at width 0, %.1f at 100; pace %.2f to %.2f px a frame at depth 0, %.2f to %.2f at 100\n",
               slow.steps, quick.steps, close.arm * 180 / M_PI, slow.arm * 180 / M_PI, slow.slowest, slow.fastest, deep.slowest, deep.fastest);
        assert(quick.steps > slow.steps * 2 && "rate quickens his steps");
        assert(close.arm < slow.arm * 0.4 && "width 0 keeps his arms close");
        assert(deep.fastest - deep.slowest > 4 * (slow.fastest - slow.slowest) && "depth makes his pace waver");
    }
    for (int tone : {0, 30, 50, 80, 100}) {
        char kept[40];
        snprintf(kept, sizeof kept, "[%d,0,0,100]", tone);
        kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] = kept;
        footage_changed(OP1F_KEEP_SYNTH, PLACE, 1);
        play(1, 0);
        int on = -1, count = 0;
        for (int k = 0; k < 5; ++k)
            if (shown_now["moon_" + std::to_string(k)]) on = k, ++count;
        printf("tone %d: moon phase %d\n", tone, on);
        assert(count == 1 && on == (tone * 41) / 1024 && "tone picks one moon, new at 0, full at 100");
    }
    printf("%d frames redrawn in parts, %d whole\n", partial_frames, whole_frames);
    assert(partial_frames > 90 && whole_frames <= 4 && "after the first frames only the changed parts are drawn");

    footage_shown(PLACE, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
    play(1, 0);
    assert(shown_now["status_off"] && "switched off says so");
    printf("%d rectangles at the top edge, each with the black strip over it\n", top_rects);
    assert(top_rects > 0);
    puts("ok: footage's page checks passed");
}
