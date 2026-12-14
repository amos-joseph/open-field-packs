#pragma once
#include "sf2go_tables.h"

typedef unsigned int sg_u32;
typedef unsigned short sg_u16;

enum { SG_BANKS = 16, SG_KITS = 128, SG_NONE = 0xffff };

// One sample played over a key and velocity range, with the font's generators already summed. Times are in blocks
// of 128 frames at 88,200 Hz; rates in fixed point. A pitch is m * 2^-sh: the step times it is the position's step.
struct SgZone {
    sg_u32 start, end, loop_start, loop_end;
    sg_u32 pitch_m, fixed_inc;
    sg_u32 attack, decay, release;
    sg_u16 delay, hold, sustain, atten;
    sg_u16 gl, gr;
    short pitch_sh, spare0;
    unsigned char key_lo, key_hi, vel_lo, vel_hi, mode, spare[7];
};
static_assert(sizeof(SgZone) == 64, "a zone is 64 bytes, so that the room for them is counted with a shift");

struct SgPreset { sg_u16 bank, program, zones, ready; sg_u32 first; char name[20]; };

struct SgFont {
    const short* smpl;
    sg_u32 samples, presets, zones, room, banks;
    SgPreset* preset;
    SgZone* zone;
    sg_u16 bank[SG_BANKS];
    sg_u16 lookup[SG_BANKS][128];
};

struct SgValue { sg_u32 m; int e; };

static inline sg_u32 sg_mulhi(sg_u32 a, sg_u32 b) {
    sg_u32 ah = a >> 16, al = a & 0xffffu, bh = b >> 16, bl = b & 0xffffu;
    sg_u32 mid = (al * bh >> 16) + (ah * bl >> 16) + (((al * bh & 0xffffu) + (ah * bl & 0xffffu) + (al * bl >> 16)) >> 16);
    return ah * bh + mid;
}

static inline SgValue sg_norm(sg_u32 m, int e) {
    if (!m) return SgValue{0, -999};
    while (!(m & 0x80000000u)) { m <<= 1; --e; }
    return SgValue{m, e};
}

static inline SgValue sg_mul(SgValue a, SgValue b) {
    if (!a.m || !b.m) return SgValue{0, -999};
    return sg_norm(sg_mulhi(a.m, b.m), a.e + b.e + 32);
}

// 2^(c/1200), for any c.
static inline SgValue sg_cents(int c) {
    int o = 0;
    while (c < 0) { c += 1200; --o; }
    while (c >= 1200) { c -= 1200; ++o; }
    return SgValue{SG_CENTS[c], o - 31};
}

static inline sg_u32 sg_int(SgValue v, sg_u32 most) {
    if (!v.m || v.e <= -32) return 0;
    if (v.e >= 0) return most;
    sg_u32 r = v.m >> -v.e;
    return r > most ? most : r;
}

static const SgValue SG_PER_STEP = {0x94f2094fu, -56};
static const SgValue SG_PER_RATE = {0xbe37c63bu, -32};
static const SgValue SG_ATTACK = {0xbe37c63bu, -17};
static const SgValue SG_FALL = {0xb25449d7u, -15};
static const SgValue SG_BLOCKS = {0xac440000u, -22};

static inline sg_u32 sg_rd32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (sg_u32)p[3] << 24; }
static inline sg_u32 sg_rd16(const unsigned char* p) { return p[0] | p[1] << 8; }
static inline int sg_is(const unsigned char* p, const char* id) { return p[0] == id[0] && p[1] == id[1] && p[2] == id[2] && p[3] == id[3]; }

struct SgChunk { const unsigned char* at; sg_u32 size; };

static SgChunk sg_find(const unsigned char* at, sg_u32 size, const char* id, const char* list = 0) {
    sg_u32 o = 0;
    while (o + 8 <= size) {
        sg_u32 n = sg_rd32(at + o + 4);
        if (n > size - o - 8) return SgChunk{0, 0};
        if (sg_is(at + o, id) && (!list || (n >= 4 && sg_is(at + o + 8, list))))
            return list ? SgChunk{at + o + 12, n - 4} : SgChunk{at + o + 8, n};
        o += 8 + n + (n & 1u);
    }
    return SgChunk{0, 0};
}

enum {
    G_START = 0, G_END = 1, G_LSTART = 2, G_LEND = 3, G_START_C = 4, G_END_C = 12, G_PAN = 17,
    G_DELAY = 33, G_ATTACK = 34, G_HOLD = 35, G_DECAY = 36, G_SUSTAIN = 37, G_RELEASE = 38,
    G_INST = 41, G_KEYS = 43, G_VELS = 44, G_LSTART_C = 45, G_LEND_C = 50, G_ATTEN = 48,
    G_COARSE = 51, G_FINE = 52, G_SAMPLE = 53, G_MODES = 54, G_SCALE = 56, G_ROOT = 58, G_COUNT = 61
};

struct SgGens { short v[G_COUNT]; unsigned char set[G_COUNT]; };

static void sg_defaults(SgGens* g) {
    for (int i = 0; i < G_COUNT; ++i) { g->v[i] = 0; g->set[i] = 0; }
    g->v[G_DELAY] = g->v[G_ATTACK] = g->v[G_HOLD] = g->v[G_DECAY] = g->v[G_RELEASE] = -12000;
    g->v[G_KEYS] = g->v[G_VELS] = (short)0x7f00;
    g->v[G_SCALE] = 100;
    g->v[G_ROOT] = -1;
}

static void sg_take(SgGens* g, const unsigned char* gen, sg_u32 from, sg_u32 to) {
    for (sg_u32 i = from; i < to; ++i) {
        sg_u32 op = sg_rd16(gen + i * 4);
        if (op < (sg_u32)G_COUNT) { g->v[op] = (short)sg_rd16(gen + i * 4 + 2); g->set[op] = 1; }
    }
}

static inline int sg_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static sg_u32 sg_time(int tc, SgValue scale, sg_u32 most) { return sg_int(sg_mul(scale, sg_cents(tc)), most); }

// Parses a font's pdta list (its presets, instruments and sample headers), for f->samples samples, and writes the
// presets and zones into `room` bytes at `table`, each preset ready. Answers 1 when at least one preset sounds.
static int sg_parse_pdta(SgFont* f, SgChunk pdta, unsigned char* table, sg_u32 room) {
    f->presets = f->zones = f->banks = 0;
    SgChunk ph = sg_find(pdta.at, pdta.size, "phdr"), pb = sg_find(pdta.at, pdta.size, "pbag"), pg = sg_find(pdta.at, pdta.size, "pgen");
    SgChunk in = sg_find(pdta.at, pdta.size, "inst"), ib = sg_find(pdta.at, pdta.size, "ibag"), ig = sg_find(pdta.at, pdta.size, "igen");
    SgChunk sh = sg_find(pdta.at, pdta.size, "shdr");
    if (!ph.at || !pb.at || !pg.at || !in.at || !ib.at || !ig.at || !sh.at) return 0;
    sg_u32 nph = 0, npb = pb.size >> 2, npg = pg.size >> 2, nin = 0, nib = ib.size >> 2, nig = ig.size >> 2, nsh = 0;
    for (sg_u32 s = 0; s + 38 <= ph.size; s += 38) ++nph;
    for (sg_u32 s = 0; s + 22 <= in.size; s += 22) ++nin;
    for (sg_u32 s = 0; s + 46 <= sh.size; s += 46) ++nsh;
    if (nph < 2 || nin < 2 || nsh < 2 || !npb || !nib) return 0;
    --nph; --nin; --nsh;

    sg_u32 most_presets = nph > 1024u ? 1024u : nph;
    f->preset = (SgPreset*)table;
    sg_u32 used = most_presets * (sg_u32)sizeof(SgPreset);
    if (used >= room) return 0;
    f->zone = (SgZone*)(table + used);
    f->room = (room - used) >> 6;

    for (sg_u32 p = 0; p < most_presets; ++p) {
        const unsigned char* h = ph.at + p * 38;
        sg_u32 pb0 = sg_rd16(h + 24), pb1 = sg_rd16(h + 38 + 24);
        if (pb1 > npb - 1 || pb0 > pb1) continue;
        SgPreset* pr = &f->preset[f->presets];
        pr->bank = (sg_u16)sg_rd16(h + 22);
        if (pr->bank > SG_KITS) pr->bank = SG_KITS;
        pr->program = (sg_u16)sg_rd16(h + 20);
        pr->ready = 1;
        for (int k = 0; k < 20; ++k) pr->name[k] = (char)h[k];
        pr->name[19] = 0;
        pr->first = f->zones;
        SgGens pglob;
        sg_defaults(&pglob);
        for (int k = 0; k < G_COUNT; ++k) pglob.v[k] = 0;
        pglob.v[G_KEYS] = pglob.v[G_VELS] = (short)0x7f00;
        for (sg_u32 z = pb0; z < pb1; ++z) {
            sg_u32 g0 = sg_rd16(pb.at + z * 4), g1 = sg_rd16(pb.at + z * 4 + 4);
            if (g1 > npg || g0 > g1) continue;
            SgGens pz = pglob;
            for (int k = 0; k < G_COUNT; ++k) pz.set[k] = 0;
            sg_take(&pz, pg.at, g0, g1);
            if (!pz.set[G_INST]) { if (z == pb0) pglob = pz; continue; }
            sg_u32 i = (sg_u16)pz.v[G_INST];
            if (i >= nin) continue;
            sg_u32 ib0 = sg_rd16(in.at + i * 22 + 20), ib1 = sg_rd16(in.at + i * 22 + 22 + 20);
            if (ib1 > nib - 1 || ib0 > ib1) continue;
            SgGens iglob;
            sg_defaults(&iglob);
            for (sg_u32 y = ib0; y < ib1; ++y) {
                sg_u32 h0 = sg_rd16(ib.at + y * 4), h1 = sg_rd16(ib.at + y * 4 + 4);
                if (h1 > nig || h0 > h1) continue;
                SgGens iz = iglob;
                sg_take(&iz, ig.at, h0, h1);
                if (!iz.set[G_SAMPLE] || (h1 > h0 && sg_rd16(ig.at + (h1 - 1) * 4) != (sg_u32)G_SAMPLE)) {
                    if (y == ib0) iglob = iz;
                    continue;
                }
                sg_u32 s = (sg_u16)iz.v[G_SAMPLE];
                if (s >= nsh || f->zones >= f->room) continue;
                const unsigned char* sd = sh.at + s * 46;
                if (sg_rd16(sd + 44) & 0x8000u) continue;
                int kl = sg_clamp(iz.v[G_KEYS] & 0xff, 0, 127), kh = sg_clamp((iz.v[G_KEYS] >> 8) & 0xff, 0, 127);
                int vl = sg_clamp(iz.v[G_VELS] & 0xff, 0, 127), vh = sg_clamp((iz.v[G_VELS] >> 8) & 0xff, 0, 127);
                int pkl = pz.v[G_KEYS] & 0xff, pkh = (pz.v[G_KEYS] >> 8) & 0xff, pvl = pz.v[G_VELS] & 0xff, pvh = (pz.v[G_VELS] >> 8) & 0xff;
                kl = kl > pkl ? kl : pkl; kh = kh < pkh ? kh : pkh; vl = vl > pvl ? vl : pvl; vh = vh < pvh ? vh : pvh;
                if (kl > kh || vl > vh) continue;
                int a[G_COUNT];
                for (int k = 0; k < G_COUNT; ++k) a[k] = iz.v[k] + pz.v[k];
                sg_u32 st = sg_rd32(sd + 20), en = sg_rd32(sd + 24), ls = sg_rd32(sd + 28), le = sg_rd32(sd + 32), rate = sg_rd32(sd + 36);
                if ((st | en | ls | le) >= 0x10000000u) continue;
                int start = (int)st + iz.v[G_START] + iz.v[G_START_C] * 32768, end = (int)en + iz.v[G_END] + iz.v[G_END_C] * 32768;
                int lstart = (int)ls + iz.v[G_LSTART] + iz.v[G_LSTART_C] * 32768, lend = (int)le + iz.v[G_LEND] + iz.v[G_LEND_C] * 32768;
                if (start < 0 || end > (int)f->samples || end - start < 2 || rate < 400u || rate > 200000u) continue;
                SgZone* zn = &f->zone[f->zones];
                zn->start = (sg_u32)start; zn->end = (sg_u32)end;
                zn->mode = (unsigned char)(iz.v[G_MODES] & 3);
                if (zn->mode == 2) zn->mode = 0;
                if (lstart < start || lend > end || lend - lstart < 2) zn->mode = 0;
                zn->loop_start = zn->mode ? (sg_u32)lstart : 0;
                zn->loop_end = zn->mode ? (sg_u32)lend : 0;
                zn->key_lo = (unsigned char)kl; zn->key_hi = (unsigned char)kh; zn->vel_lo = (unsigned char)vl; zn->vel_hi = (unsigned char)vh;
                int root = iz.v[G_ROOT] >= 0 && iz.v[G_ROOT] <= 127 ? iz.v[G_ROOT] : sd[40] <= 127 ? sd[40] : 60;
                int tune = a[G_COARSE] * 100 + a[G_FINE] + (signed char)sd[41];
                SgValue r = sg_norm(rate, 0);
                if (iz.v[G_SCALE] == 0) {
                    zn->pitch_m = 0; zn->pitch_sh = 0;
                    zn->fixed_inc = sg_int(sg_mul(sg_mul(r, SG_PER_RATE), sg_cents(tune)), 0x7fffffffu);
                } else {
                    SgValue m = sg_mul(sg_mul(r, SG_PER_STEP), sg_cents(6900 - root * 100 + tune));
                    zn->pitch_m = m.m; zn->pitch_sh = (short)sg_clamp(-m.e, 32, 95); zn->fixed_inc = 0;
                }
                zn->delay = (sg_u16)sg_time(sg_clamp(a[G_DELAY], -12000, 5000), SG_BLOCKS, 65535u);
                zn->hold = (sg_u16)sg_time(sg_clamp(a[G_HOLD], -12000, 8000), SG_BLOCKS, 65535u);
                zn->attack = sg_time(-sg_clamp(a[G_ATTACK], -12000, 8000), SG_ATTACK, 1u << 24);
                zn->decay = sg_time(-sg_clamp(a[G_DECAY], -12000, 8000), SG_FALL, 960u << 16);
                zn->release = sg_time(-sg_clamp(a[G_RELEASE], -12000, 8000), SG_FALL, 960u << 16);
                if (!zn->attack) zn->attack = 1;
                if (!zn->decay) zn->decay = 1;
                if (!zn->release) zn->release = 1;
                zn->sustain = (sg_u16)sg_clamp(a[G_SUSTAIN], 0, 960);
                zn->atten = (sg_u16)sg_clamp((a[G_ATTEN] * 26214) >> 16, 0, 960);
                int pan = sg_clamp(a[G_PAN], -500, 500);
                zn->gl = (sg_u16)sg_clamp(((500 - pan) * 2147) >> 6, 0, 32767);
                zn->gr = (sg_u16)sg_clamp(((500 + pan) * 2147) >> 6, 0, 32767);
                ++f->zones;
            }
        }
        pr->zones = (sg_u16)(f->zones - pr->first);
        if (pr->zones) ++f->presets;
    }

    for (sg_u32 b = 0; b < (sg_u32)SG_BANKS; ++b)
        for (int k = 0; k < 128; ++k) f->lookup[b][k] = SG_NONE;
    for (sg_u32 p = 0; p < f->presets; ++p) {
        SgPreset* pr = &f->preset[p];
        if (pr->program > 127) continue;
        sg_u32 b = 0;
        while (b < f->banks && f->bank[b] != pr->bank) ++b;
        if (b == f->banks) {
            if (f->banks == (sg_u32)SG_BANKS) continue;
            f->bank[f->banks++] = pr->bank;
        }
        if (f->lookup[b][pr->program] == SG_NONE) f->lookup[b][pr->program] = (sg_u16)p;
    }
    return f->presets > 0;
}

// Parses the .sf2 that lies whole in `file` (it stays there: the samples are played from it).
static int sg_parse(SgFont* f, const unsigned char* file, sg_u32 bytes, unsigned char* table, sg_u32 room) {
    f->presets = f->zones = f->samples = f->banks = 0;
    f->smpl = 0;
    if (bytes < 12 || !sg_is(file, "RIFF") || !sg_is(file + 8, "sfbk")) return 0;
    sg_u32 size = sg_rd32(file + 4);
    if (size > bytes - 8) size = bytes - 8;
    if (size < 4) return 0;
    const unsigned char* body = file + 12;
    size -= 4;
    SgChunk sdta = sg_find(body, size, "LIST", "sdta"), pdta = sg_find(body, size, "LIST", "pdta");
    if (!sdta.at || !pdta.at) return 0;
    SgChunk smpl = sg_find(sdta.at, sdta.size, "smpl");
    if (!smpl.at || ((sg_u32)(smpl.at - file) & 1u)) return 0;
    f->smpl = (const short*)smpl.at;
    f->samples = smpl.size >> 1;
    return sg_parse_pdta(f, pdta, table, room);
}

// The preset for a bank and program: the bank's own, else bank 0's (bank 128's for a kit), else none.
static inline sg_u32 sg_preset_of(const SgFont* f, sg_u32 bank, sg_u32 program) {
    if (program > 127) return SG_NONE;
    sg_u32 fallback = SG_NONE;
    for (sg_u32 b = 0; b < f->banks; ++b) {
        if (f->bank[b] == bank && f->lookup[b][program] != SG_NONE) return f->lookup[b][program];
        if (f->bank[b] == (bank >= (sg_u32)SG_KITS ? (sg_u32)SG_KITS : 0u)) fallback = f->lookup[b][program];
    }
    return fallback;
}
