#include "../smash.cpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "../../shot.h"

extern "C" const Op1fCard op1f_card_smash = {0};
extern "C" const unsigned op1f_parts_1 = 1;

static std::string svg;
static std::map<std::string, int> ids;
static std::map<void*, std::string> names;
static std::map<std::string, int> shown_now, moves;
static std::map<std::string, std::array<int, 9>> mats;
static std::map<std::string, std::string> kept_text;
static int missing, knobs[4] = {70, 70, 20, 30};

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "smash.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
// Which top-level part each id sits in, the parts changed this frame, and the rectangles named this frame.
static std::map<std::string, std::string> top_of;
static std::set<std::string> changed;
static std::vector<std::array<int, 4>> named_rects;
static std::map<std::string, long> weight;
static int asked, frames_whole, frames_held, worst_rects, worst_parts, rects_this, parts_this;
static long cost_now, cost_full;
static int top_rects;
extern "C" void op1f_move(void* p, const int* m) { memcpy(mats[names[p]].data(), m, sizeof(int) * 9); ++moves[names[p]]; changed.insert(top_of[names[p]]); }
extern "C" void op1f_show(void* p, int on) { if (shown_now.count(names[p]) && shown_now[names[p]] == on) return; shown_now[names[p]] = on; changed.insert(top_of[names[p]]); }
static int index_of(const std::string& n) { for (int i = 0; i < SM_PARTS; ++i) if (n == SM_PART[i].name) return i; return -1; }
extern "C" int op1f_page_parts(const Op1fCard*) { ++asked; return 1; }
extern "C" int op1f_page_redraw(const Op1fCard*, int x, int y, int w, int h, void* const* parts, unsigned count) {
    assert(w > 0 && h > 0 && x >= 0 && y >= 0 && x + w <= 480 && y + h <= 224);
    assert(count > 0 && "a rectangle names something");
    const SmPart& o = SM_PART[index_of(names[parts[0]])];
    assert(o.ox1 > o.ox0 && o.ox0 <= x && o.oy0 <= y && o.ox1 >= x + w && o.oy1 >= y + h && "each rectangle starts from a part that covers it whole");
    for (unsigned i = 1; i < count; ++i) assert(index_of(names[parts[i - 1]]) < index_of(names[parts[i]]) && "parts in the document's order");
    for (unsigned i = 0; i < count; ++i) cost_now += weight[names[parts[i]]];
    for (int i = 0; i < SM_PARTS; ++i)
        if (part[i].on && part[i].x1 > x && part[i].x0 < x + w && part[i].y1 > y && part[i].y0 < y + h) cost_full += weight[SM_PART[i].name];
    if (y < 2) {
        bool lid = false;
        for (unsigned i = 0; i < count; ++i) lid = lid || names[parts[i]] == "lid";
        assert(lid && "a rectangle at the top edge draws the black strip over it");
        ++top_rects;
    }
    named_rects.push_back({x, y, x + w, y + h});
    ++rects_this;
    parts_this += (int)count;
    return 1;
}
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
static unsigned ms_now = 0, ms_each = 1000;
extern "C" unsigned op1f_ms() { return ms_now += ms_each; }
extern "C" int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { knobs[i] = v; return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void* document) { assert(document); return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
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
        for (int k = 0; k < KNOBS; ++k) more_vals[place][k] = SM_START[SM_LOW + k];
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

// Some blocks of sound at a level (dB below full scale; silence below -200), then one frame of the page.
static void play(int blocks, double db) {
    static SmState state;
    static unsigned n;
    double amp = db < -200 ? 0 : pow(10, db / 20) * 2147483647.0;
    for (int b = 0; b < blocks; ++b) {
        int l[SM_FRAMES], r[SM_FRAMES];
        for (int k = 0; k < SM_FRAMES; ++k, ++n) l[k] = r[k] = (int)(amp * (sin(n * 0.0085) + 0.6 * sin(n * 0.31) + 0.6 * sin(n * 1.7)) / 2.2);
        Op1fEffectBlock block = {44, PLACE, SM_FRAMES, l, r, knobs, 1, 0, 0, 1, &state};
        smash_process(&block);
    }
    Part before[SM_PARTS];
    memcpy(before, part, sizeof part);
    changed.clear();
    named_rects.clear();
    rects_this = parts_this = 0;
    int was = asked;
    Op1fFrame now = {40, 0, 0, 0, 0, shift_held, 0, &op1f_card_smash, 0, nullptr};
    smash_frame(&now);
    // the screen swaps between two pictures: what changed on a whole frame is in only one of them, so the next frame
    // draws it again
    static std::vector<std::pair<std::string, Part>> carried;
    auto inside = [](const Part& b) {
        int x0 = b.x0 < 0 ? 0 : b.x0, y0 = b.y0 < 0 ? 0 : b.y0, x1 = b.x1 > 480 ? 480 : b.x1, y1 = b.y1 > 224 ? 224 : b.y1;
        if (x1 <= x0 || y1 <= y0) return true;
        for (auto& r : named_rects) if (r[0] <= x0 && r[1] <= y0 && r[2] >= x1 && r[3] >= y1) return true;
        return false;
    };
    if (asked == was) {
        ++frames_whole;
        carried.clear();
        for (const std::string& t : changed) carried.push_back({t, before[index_of(t)]});
        return;
    }
    for (auto& [t, box] : carried) {
        int i = index_of(t);
        if ((box.on && !inside(box)) || (part[i].on && !inside(part[i]))) printf("%s changed on the last whole frame and was not drawn again\n", t.c_str());
        assert((!box.on || inside(box)) && (!part[i].on || inside(part[i])) && "a whole frame's changes are drawn again on the next");
    }
    carried.clear();
    ++frames_held;
    worst_rects = rects_this > worst_rects ? rects_this : worst_rects;
    worst_parts = parts_this > worst_parts ? parts_this : worst_parts;
    // Whatever changed is drawn again where it was and where it is now.
    for (const std::string& t : changed) {
        int i = index_of(t);
        assert(i >= 0);
        const Part* boxes[2] = {&before[i], &part[i]};
        for (const Part* b : boxes) {
            int x0 = b->x0 < 0 ? 0 : b->x0, y0 = b->y0 < 0 ? 0 : b->y0, x1 = b->x1 > 480 ? 480 : b->x1, y1 = b->y1 > 224 ? 224 : b->y1;
            if (x1 <= x0 || y1 <= y0) continue;
            int in = 0;
            for (auto& r : named_rects) in |= r[0] <= x0 && r[1] <= y0 && r[2] >= x1 && r[3] >= y1;
            if (!in) printf("%s (%d,%d)-(%d,%d) is not drawn again\n", t.c_str(), x0, y0, x1, y1);
            assert(in && "a changed part is inside a rectangle drawn again");
        }
    }
}

// What a dial's drum shows once it has settled: the digit each column has up, left to right.
static std::string drum(int i) {
    std::string out;
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d)
            if (shown_now["dg_" + std::to_string(i) + "_" + std::to_string(c) + "_" + std::to_string(d)]) out += std::to_string(d);
    return out;
}
static std::string drums() { return drum(0) + " " + drum(1) + " " + drum(2) + " " + drum(3); }
static int pose(const char* layer) { int on = -1, count = 0; for (int k = 0; k < SM_POSES; ++k) if (shown_now[std::string(layer) + std::to_string(k)]) { on = k; ++count; } assert(count <= 1 && "one pose a part"); return on; }
static int names_shown(int layer) { int n = 0; for (int i = 0; i < 4; ++i) n += shown_now["name_" + std::to_string(i) + "_" + std::to_string(layer)]; return n; }

int main(int argc, char** argv) {
    if (argc > 2) shot_knobs(argv + 2, knobs, sizeof knobs / sizeof *knobs);
    FILE* f = fopen("../smash.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    for (size_t at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) {
        size_t end = svg.find('"', at + 4);
        ids[svg.substr(at + 4, end - at - 4)] = 0;
    }
    {
        int depth = 0;
        std::string top;
        for (size_t at = svg.find("<g", svg.find("id=\"bg\"") - 6); at != std::string::npos;) {
            size_t open = svg.find("<g ", at), close = svg.find("</g>", at);
            if (open != std::string::npos && open < close) {
                size_t q = svg.find("id=\"", open), end = svg.find('"', q + 4);
                std::string id = svg.substr(q + 4, end - q - 4);
                if (depth == 0) { top = id; weight[id] = (long)(svg.find("</g>", end) - end); }
                top_of[id] = top;
                ++depth;
                at = open + 3;
            } else if (close != std::string::npos) {
                if (--depth < 0) break;
                at = close + 4;
            } else break;
        }
        for (int i = 0; i < SM_PARTS; ++i) {
            size_t a = svg.find("id=\"" + std::string(SM_PART[i].name) + "\"");
            int d = 0;
            size_t e = a;
            do { size_t o = svg.find("<g ", e), c = svg.find("</g>", e); if (o < c) { ++d; e = o + 3; } else { --d; e = c + 4; } } while (d > 0 && e < svg.size());
            weight[SM_PART[i].name] = (long)(e - a);
        }
    }
    smash_shown(PLACE, OP1F_SHOWN_UP);
    play(1, -300);
    assert(missing == 0 && "every part the page uses is in the picture");
    assert(shown_now.count("status_off") && !shown_now["status_off"] && "the off card is hidden from the first frame");
    // The unit may draw a part the picture marks hidden, so the page must have told each one itself.
    int told = 0, on = 0;
    for (auto& [id, v] : ids)
        if (id.rfind("dg_", 0) == 0 || id.rfind("name_", 0) == 0 || id.rfind("patty_", 0) == 0 || id.rfind("cheese_", 0) == 0 || id.rfind("tomato_", 0) == 0 || id.rfind("bun_", 0) == 0) {
            assert(shown_now.count(id) && "every part that can hide is set by the page");
            ++told;
            on += shown_now[id];
        }
    printf("the first frame sets %d hideable parts, %d of them showing\n", told, on);
    assert(on == 4 + 4 + 9 && "one pose each of four parts, four names, and the nine digits of 70 70 21 157");
    for (int i = 0; i < 20; ++i) play(1, -300);
    printf("drums: %s\n", drums().c_str());
    assert(drums() == "70 70 21 157" && names_shown(0) == 4 && names_shown(1) == 0 && "downward, upward, attack in ms and release in ms");
    if (argc > 1) return shot(argv[1], shown_now, mats), 0;
    printf("the downward pointer turns to %.0f degrees\n", atan2(mats["ptr_0"][1], mats["ptr_0"][0]) * 180 / M_PI);
    assert(mats["ptr_0"][6] == SM_DIAL_X[0] && mats["ptr_0"][7] == SM_DIAL_Y && "each pointer turns on its dial's middle");

    for (int i = 0; i < 20; ++i) play(4, -300);
    assert(pose("patty_") == 4 && pose("cheese_") == 4 && pose("bun_") == 4 && "in silence the burger rests");

    int cook_rest = mats["cook"][7];
    for (int i = 0; i < 60; ++i) play(4, -1);
    printf("loud: patty %d, cheese %d, bun %d; the spatula %.1f px lower\n", pose("patty_"), pose("cheese_"), pose("bun_"), (mats["cook"][7] - cook_rest) / 1024.0);
    assert(pose("patty_") < 4 && pose("cheese_") < 4 && "downward squashes the loud bands");
    assert(mats["cook"][7] > cook_rest && "the spatula comes down as the bands are pushed");
    for (int i = 0; i < 60; ++i) play(4, -44);
    printf("quiet: patty %d, cheese %d, bun %d\n", pose("patty_"), pose("cheese_"), pose("bun_"));
    assert(pose("patty_") > 4 && pose("bun_") > 4 && "upward puffs the quiet bands");
    assert(mats["bun"][7] < 0 && "the bun rides up on what is under it");

    knobs[2] = 100;
    play(1, -44);
    assert(drum(2) != "100" && "the drum rolls rather than jumps");
    for (int i = 0; i < 30; ++i) play(1, -44);
    printf("attack at 100: %s\n", drum(2).c_str());
    assert(drum(2) == "100");
    knobs[2] = 20;
    for (int i = 0; i < 30; ++i) play(1, -44);

    shift_held = 1;
    for (int i = 0; i < 30; ++i) play(1, -44);
    printf("with shift: %s\n", drums().c_str());
    assert(drums() == "50 50 50 80" && names_shown(1) == 4 && names_shown(0) == 0 && "shift shows low, mid, high and mix");
    Op1fInput turn = {40, OP1F_TURN, 3, -1024, 0, 0, 1, 1, nullptr, 0};
    assert(smash_input(&turn) == 1);
    for (int i = 0; i < 30; ++i) play(1, -44);
    printf("mix one tick down: %s, kept %s\n", drum(3).c_str(), more_text(PLACE).c_str());
    assert(drum(3) == "79" && more_text(PLACE) == "[50,50,50,79]" && "one a detent");
    turn.turn = -3072;
    smash_input(&turn);
    play(1, -44);
    assert(more_text(PLACE) == "[50,50,50,76]" && "a turn of three steps in one event moves three");
    turn.shift = 0;
    int release = knobs[3], downward = knobs[0], upward = knobs[1];
    assert(smash_input(&turn) == 1 && "without shift the pack turns the knob too");
    Op1fInput crank = {40, OP1F_TURN, 0, 1024, 0, 0, 0, 1, nullptr, 0};
    smash_input(&crank);
    ms_each = 10;
    smash_input(&crank), smash_input(&crank), smash_input(&crank);
    crank.key = 1;
    smash_input(&crank);
    ms_each = 50;
    smash_input(&crank), smash_input(&crank), smash_input(&crank);
    ms_each = 1000;
    play(1, -44);
    printf("slow, cranked and brisk turns: release %d, downward %d, upward %d\n", knobs[3] - release, knobs[0] - downward, knobs[1] - upward);
    assert(knobs[3] == release - 3 && "one a detent turned slowly");
    assert(knobs[0] == downward + 1 + 12 && "four a detent cranked");
    assert(knobs[1] == upward + 1 + 6 && "two a detent at a brisk turn");
    knobs[3] = release, knobs[0] = downward, knobs[1] = upward;

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "smash_shift")] = "[0,100,50,100]";
    smash_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    for (int i = 0; i < 30; ++i) play(1, -44);
    assert(drums() == "0 100 50 100" && "a loaded sound's values");

    {
        knobs[2] = 0; knobs[3] = 100;
        int fast = 0, at = mats["steam_0"][7];
        for (int i = 0; i < 10; ++i) { play(1, -44); fast += at - mats["steam_0"][7] > 0 ? at - mats["steam_0"][7] : 0; at = mats["steam_0"][7]; }
        knobs[2] = 100;
        int slow = 0;
        at = mats["steam_0"][7];
        for (int i = 0; i < 10; ++i) { play(1, -44); slow += at - mats["steam_0"][7] > 0 ? at - mats["steam_0"][7] : 0; at = mats["steam_0"][7]; }
        printf("steam: %.1f px in 10 frames at attack 0, %.1f at attack 100\n", fast / 1024.0, slow / 1024.0);
        assert(fast > 2 * slow && "a quick attack sends the steam up faster");
        knobs[2] = 20; knobs[3] = 30;
        at = mats["steam_0"][7];
        play(4, -300);
        assert(mats["steam_0"][7] != at && "the steam keeps rising in silence too");
    }
    int before = 0;
    for (auto& [k, v] : moves) before += v;
    shift_held = 0;
    for (int i = 0; i < 30; ++i) play(1, -300);
    for (int i = 0; i < 10; ++i) play(4, -300);
    int settled = 0;
    for (auto& [k, v] : moves) if (k.rfind("steam_", 0) != 0 && k.rfind("ticket_", 0) != 0) settled += v;
    for (int i = 0; i < 10; ++i) play(4, -300);
    int after = 0;
    for (auto& [k, v] : moves) if (k.rfind("steam_", 0) != 0 && k.rfind("ticket_", 0) != 0) after += v;
    printf("a still page in silence sends %d moves in 10 frames, beyond the steam's and the tickets'\n", after - settled);
    assert(after == settled && "nothing that has not changed is sent again");
    (void)before;

    {
        frames_whole = frames_held = worst_rects = worst_parts = 0;
        cost_now = cost_full = 0;
        for (int i = 0; i < 120; ++i) play(4, i % 30 < 15 ? -1 : -44);
        printf("two seconds pumping: %d frames held, %d whole; worst frame %d rectangles, %d parts\n", frames_held, frames_whole, worst_rects, worst_parts);
        printf("drawn a second: %ld KB of the picture's markup, against %ld KB naming every part from the ground up, and %ld KB drawing it whole\n",
               cost_now / 2 / 1024, cost_full / 2 / 1024, (long)svg.size() * 60 / 1024);
        assert(frames_whole == 0 && "the page stays held while it plays");
        double tilt = 0;
        for (int i = 0; i < 40; ++i) { play(1, -1); double t = fabs(atan2(mats["ticket_1"][1], mats["ticket_1"][0])) * 180 / M_PI; tilt = t > tilt ? t : tilt; }
        printf("the tickets swing up to %.1f degrees while the spatula presses\n", tilt);
        assert(tilt > 2 && tilt < 8 && "the tickets sway, a little");
    }
    smash_shown(PLACE, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
    play(1, -300);
    assert(shown_now["status_off"] && "switched off says so");
    printf("%d rectangles at the top edge, each with the black strip over it\n", top_rects);
    assert(top_rects > 0);
    puts("ok: smash's page checks passed");
}
