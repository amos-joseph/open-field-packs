#pragma once
// Host-only stand-in for open-field's card header, so the page can run and be drawn on a 64-bit Mac.
#define OP1F_NAMED(x)
#define OP1F_COLOUR(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))
enum { OP1F_SHOWN_UP = 1, OP1F_SHOWN_OFF = 2 };
enum { OP1F_DOWN = 1, OP1F_DOWN_SHIFT = 2, OP1F_UP = 3, OP1F_TURN = 4 };
enum { OP1F_SEEN = 2 };
enum { OP1F_CLOCK_OWN = 0, OP1F_CLOCK_TAPE = 1, OP1F_CLOCK_MIDI = 2 };
enum { OP1F_RUN_STOP = 0, OP1F_RUN_START = 1 };
enum { OP1F_FROM_KEYS = 0, OP1F_FROM_MIDI = 1 };
enum { OP1F_KEEP_SYNTH = 1, OP1F_KEEP_DRUM = 2, OP1F_KEEP_TAPE = 4 };
enum { OP1F_KEPT_LOADED = 1, OP1F_KEPT_MADE = 2, OP1F_KEPT_START = 3 };
enum { OP1F_NO_FILE = -1, OP1F_TOO_LARGE = -2, OP1F_NOT_NOW = -3 };
struct Op1fCard { int unused; };
struct Op1fFrame { unsigned bytes, frame, ms, mode, screen, shift, popup; const Op1fCard* page; unsigned disk; void* canvas; };
struct Op1fFrameHeld { Op1fFrame frame; unsigned held, picture; };
static inline unsigned op1f_frame_held(const Op1fFrame* now) { return now && now->bytes >= 48u ? ((const Op1fFrameHeld*)now)->held : 0u; }
static inline unsigned op1f_frame_picture(const Op1fFrame* now) { return now && now->bytes >= 48u ? ((const Op1fFrameHeld*)now)->picture : 0u; }
extern "C" int op1f_paint_copy(void* canvas, int x, int y, int w, int h, unsigned short* pixels, int stride);
extern "C" void op1f_paint_block(void* canvas, int x, int y, int w, int h, const unsigned short* pixels, int stride, int key);
extern "C" int op1f_page_hold(const Op1fCard* card, unsigned redraw);
extern "C" const unsigned op1f_hold_1;
struct Op1fInput { unsigned bytes, what, key; int turn; unsigned mode, screen, shift, mine; const unsigned* record; unsigned thread; };
struct Op1fTick { unsigned bytes, host, pulse, count, tempo, us, clock, jumped; };
struct Op1fTapeNow { unsigned bytes, place, fraction, loop_in, loop_out, flags, track, blocks; };
struct Op1fBlock { unsigned bytes, point, host, frames; int* left; int* right; unsigned period, playing, block; };
struct Op1fKey { unsigned bytes, what, host; int key; unsigned note, velocity, shift, from; };
extern "C" void op1f_paint_box(void* canvas, int x, int y, int w, int h, unsigned colour);
extern "C" int op1f_paint_text(void* canvas, int x, int y, const char* text, unsigned colour, int scale);
extern "C" int op1f_page_stand_in(const Op1fCard* card, unsigned ask, void* document);
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...);
extern "C" int op1f_value_get(const Op1fCard* card, unsigned where, unsigned which, const char* key, char* out, unsigned room);
extern "C" int op1f_value_set(const Op1fCard* card, unsigned where, unsigned which, const char* key, const char* text);
extern "C" int op1f_note_on(const Op1fCard* card, unsigned pitch, unsigned vel, unsigned flags);
extern "C" unsigned op1f_ms();
extern "C" int op1f_list(const Op1fCard* card, unsigned folder, char* names, unsigned room);
extern "C" int op1f_read(const Op1fCard* card, unsigned folder, const char* name, void* buffer, unsigned room);
extern "C" int op1f_write(const Op1fCard* card, unsigned folder, const char* name, const void* data, unsigned bytes);
extern "C" int op1f_remove(const Op1fCard* card, unsigned folder, const char* name);
extern "C" void* op1f_memory(const Op1fCard* card, unsigned ask);
extern "C" void op1f_note_off(const Op1fCard* card, unsigned pitch, unsigned flags);
