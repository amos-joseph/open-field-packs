#include "../sf2go.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef unsigned char u8;
enum { GLYPH_WIDE = 5, GLYPH_TALL = 7, ADVANCE = 6, FIRST_GLYPH = 0x20, LAST_GLYPH = 0x7e, GLYPHS = LAST_GLYPH - FIRST_GLYPH + 1 };
#include "font.h"

enum { W = 480, H = 224 };
extern "C" const Op1fCard op1f_card_sf2go = {0};
extern "C" const unsigned op1f_memory_2 = 1;
static unsigned char fb[H][W][3];
static int words = 1;
static const char* font_path;
static void put(int i, int j, unsigned c) {
    if (i >= 0 && i < W && j >= 0 && j < H) { fb[j][i][0] = (c >> 8) & 0xf8; fb[j][i][1] = (c >> 3) & 0xfc; fb[j][i][2] = (c << 3) & 0xf8; }
}
extern "C" void op1f_paint_box(void*, int x, int y, int w, int h, unsigned c) {
    for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) put(i, j, c);
}
extern "C" void op1f_paint_block(void*, int x, int y, int w, int h, const unsigned short* px, int stride, int key) {
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) if (px[j * stride + i] != key) put(x + i, y + j, px[j * stride + i]);
}
extern "C" int op1f_paint_text(void* canvas, int x, int y, const char* s, unsigned c, int scale) {
    int n = 0;
    for (; s && s[n]; ++n) {
        if (!canvas || !words) continue;
        unsigned g = (unsigned char)s[n];
        if (g < FIRST_GLYPH || g > LAST_GLYPH) g = '?';
        for (int r = 0; r < GLYPH_TALL; ++r)
            for (int b = 0; b < GLYPH_WIDE; ++b)
                if (FONT[g - FIRST_GLYPH][r] & (0x10u >> b)) op1f_paint_box(canvas, x + (n * ADVANCE + b) * scale, y + r * scale, scale, scale, c);
    }
    return n ? (n * ADVANCE - 1) * scale : 0;
}
static unsigned ms = 1000;
extern "C" unsigned op1f_ms() { return ms; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" void* op1f_memory(const Op1fCard*, unsigned ask) {
    static unsigned char* m = (unsigned char*)calloc(33u << 20, 1);
    return ask == 1 ? m + (17u << 20) : ask == 2 ? m + (16u << 20) : ask == 4 ? m : 0;
}
static const char NAMES[] = "PocketSongsGM.sf2\0my kit.sf2\0piano.sf2\0";
extern "C" int op1f_list(const Op1fCard*, unsigned, char* names, unsigned room) { memcpy(names, NAMES, sizeof NAMES); return 3; }
extern "C" int op1f_read(const Op1fCard*, unsigned, const char* name, void* buf, unsigned room) {
    if (strcmp(name, "PocketSongsGM.sf2")) return OP1F_NO_FILE;
    FILE* f = fopen(font_path, "rb");
    if (!f) return OP1F_NO_FILE;
    int n = (int)fread(buf, 1, room, f);
    fclose(f);
    return n;
}
extern "C" const unsigned op1f_read_part_1 = 1;
extern "C" int op1f_read_part(const Op1fCard*, unsigned, const char* name, unsigned offset, void* buf, unsigned bytes) {
    if (bytes > OP1F_READ_PART_FRAME) return OP1F_TOO_LARGE;
    if (strcmp(name, "PocketSongsGM.sf2")) return OP1F_NO_FILE;
    FILE* f = fopen(font_path, "rb");
    if (!f) return OP1F_NO_FILE;
    fseek(f, offset, SEEK_SET);
    int n = (int)fread(buf, 1, bytes, f);
    fclose(f);
    return n;
}
extern "C" int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char*, char*, unsigned) { return OP1F_NO_FILE; }
extern "C" int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char*, const char*) { return 0; }
static int vals[8] = {4, 0, 72, 50, 0, 50, 25, 40};
extern "C" int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = vals[i]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { vals[i] = v; return 0; }

static void save(const char* path) {
    FILE* o = fopen(path, "wb");
    fprintf(o, "P6 %d %d 255\n", W, H);
    fwrite(fb, 1, sizeof fb, o);
    fclose(o);
}

static void frame(unsigned step) {
    Op1fFrame f = {40, 0, ms += step, 0, 0, 0, 0, &op1f_card_sf2go, 0, (void*)1};
    sf2go_frame(&f);
}

// With a fourth argument N, writes N frames of a little scene (<path>0.ppm ...): the selection steps through a few
// sounds while notes light the voice dots and the gorilla waves.
int main(int argc, char** argv) {
    font_path = argv[1];
    words = argc > 3 ? atoi(argv[3]) : 1;
    int frames = argc > 4 ? atoi(argv[4]) : 0;
    sf2go_shown(0, OP1F_SHOWN_UP);
    for (int i = 0; i < 12; ++i) frame(16);
    if (!frames) { save(argv[2]); return 0; }
    static const int sound[8] = {4, 4, 5, 5, 6, 6, 5, 4};
    static const unsigned dots[8] = {0, 1, 3, 3, 7, 6, 4, 0};
    ms = 4096;
    for (int i = 0; i < frames; ++i) {
        vals[0] = sound[i & 7];
        sounding = dots[i & 7];
        if (dots[i & 7]) sg_held = sg_held + 1u;
        frame(256);
        char path[512];
        snprintf(path, sizeof path, "%s%d.ppm", argv[2], i);
        save(path);
    }
}
