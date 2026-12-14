#pragma once
// Host-only stand-in for open-field's card header, so the page can be drawn into a PPM on a 64-bit Mac.

#define OP1F_NAMED(x)
#define OP1F_COLOUR(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))
enum { OP1F_SHOWN_UP = 1, OP1F_SHOWN_OFF = 2 };
enum { OP1F_PLACE_DRUM = 8, OP1F_PLACE_MASTER = 16, OP1F_PLACE_HOSTED = 32 };
struct Op1fCard { int unused; };
struct Op1fFrame { unsigned bytes, frame, ms, mode, screen, shift, popup; const Op1fCard* page; unsigned disk; void* canvas; };
struct Op1fEffectBlock { unsigned bytes, place, frames; int* left; int* right; const int* values;
                         unsigned on, fresh, period, playing; void* state; };
struct Op1fEffectBlockMore { Op1fEffectBlock block; const int* more; unsigned more_count; };
static inline const int* op1f_more_of_effect(const Op1fEffectBlock* now, unsigned* count) {
    if (now->bytes < 52u) { *count = 0; return 0; }
    *count = ((const Op1fEffectBlockMore*)now)->more_count;
    return ((const Op1fEffectBlockMore*)now)->more;
}
extern "C" void op1f_paint_box(void* canvas, int x, int y, int w, int h, unsigned colour);
extern "C" void op1f_paint_line(void* canvas, int x0, int y0, int x1, int y1, int width, unsigned colour);
extern "C" int op1f_paint_text(void* canvas, int x, int y, const char* text, unsigned colour, int scale);
enum { OP1F_DOWN = 1, OP1F_DOWN_SHIFT = 2, OP1F_UP = 3, OP1F_TURN = 4 };
struct Op1fInput { unsigned bytes, what, key; int turn; unsigned mode, screen, shift, mine; const unsigned* record; unsigned thread; };
extern "C" int op1f_param_get(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
extern "C" int op1f_param_set(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int value);
extern "C" int op1f_more_get(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
extern "C" int op1f_more_set(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int value);
extern "C" unsigned op1f_ms();
extern "C" int op1f_param_heard(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
extern "C" int op1f_page_stand_in(const Op1fCard* card, unsigned ask, void* document);
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...);
enum { OP1F_LEFT = 0, OP1F_CENTRE = 1, OP1F_RIGHT = 2 };
extern "C" void* op1f_picture(const Op1fCard* card, const char* name);
extern "C" void* op1f_node(void* document, const char* name);
extern "C" void op1f_move(void* part, const int* matrix);
extern "C" void op1f_show(void* part, int on);
extern "C" int op1f_text_set(void* document, const char* part, const char* text, int width, unsigned align);
extern "C" void* op1f_text_node(void* document, const char* part);
enum { OP1F_KEEP_SYNTH = 1, OP1F_KEEP_DRUM = 2, OP1F_KEEP_TAPE = 4, OP1F_KEEP_MASTER = 8, OP1F_KEEP_HOSTED = 16 };
extern "C" int op1f_value_get(const Op1fCard* card, unsigned where, unsigned which, const char* key, char* out, unsigned room);
extern "C" int op1f_value_set(const Op1fCard* card, unsigned where, unsigned which, const char* key, const char* text);
enum { OP1F_REDRAWS_MOST = 8, OP1F_REDRAW_PARTS_MOST = 160 };
extern "C" int op1f_page_parts(const Op1fCard* card);
extern "C" int op1f_page_redraw(const Op1fCard* card, int x, int y, int w, int h, void* const* parts, unsigned count);
extern "C" const unsigned op1f_parts_1;
