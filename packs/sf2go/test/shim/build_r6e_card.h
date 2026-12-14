#pragma once
// Host-only stand-in for open-field's card header, so the page can be drawn on a 64-bit Mac.
#define OP1F_NAMED(x)
#define OP1F_COLOUR(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))
enum { OP1F_SHOWN_UP = 1, OP1F_SHOWN_OFF = 2 };
enum { OP1F_TURN = 4 };
enum { OP1F_VOICE_BEGINS = 1, OP1F_VOICE_ENDS = 2, OP1F_VOICE_FRESH = 4 };
enum { OP1F_NO_FILE = -1, OP1F_TOO_LARGE = -2, OP1F_NOT_NOW = -3, OP1F_READ_PART_FRAME = 256 << 10 };
enum { OP1F_KEEP_SYNTH = 1, OP1F_KEPT_SAVED = 3 };
struct Op1fCard { unsigned mark; };
struct Op1fFrame { unsigned bytes, frame, ms, mode, screen, shift, popup; const Op1fCard* page; unsigned disk; void* canvas; };
struct Op1fInput { unsigned bytes, what, key; int turn; unsigned mode, screen, shift, mine; const unsigned* record; unsigned thread; };
struct Op1fVoiceBlock { unsigned bytes, slot, voice, frames, rate; int* out; const int* values; unsigned step; int velocity; unsigned events, period, playing; void* state; };
extern "C" {
void op1f_log(int, const char*, int, const char*, ...);
unsigned op1f_ms();
int op1f_list(const Op1fCard*, unsigned, char*, unsigned);
int op1f_read(const Op1fCard*, unsigned, const char*, void*, unsigned);
void op1f_paint_box(void*, int, int, int, int, unsigned);
void op1f_paint_block(void*, int, int, int, int, const unsigned short*, int, int);
int op1f_paint_text(void*, int, int, const char*, unsigned, int);
int op1f_page_stand_in(const Op1fCard*, unsigned, void*);
void* op1f_memory(const Op1fCard*, unsigned);
int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char*, char*, unsigned);
int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char*, const char*);
int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned, int*);
int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned, int);
}
