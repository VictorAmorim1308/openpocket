/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket Bass — the cabinet IRs in flash (firmware/px_irs.h, v48) on a PC, with a 1 MiB flash in memory: long ones (4056
 * samples at 48 kHz) over two slots, short ones, the slot after a long one, the update loader's bytes, the earlier 44.1 kHz
 * records brought to the engine's rate, and what the engine then plays.
 *   cc -O1 -DPX_BASS=1 -DPX_SR=48000.0f -DPX_IR_LEN=4096 -Iengine -Ifirmware tests/test_irs.c firmware/px_math.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int px_ir_user(int slot, char *name12, float *h);
#define PX_IR_USER_GIVEN 1
#include "../engine/px_dsp.c"
static uint8_t fl[0x100000];
static int fails;
#define CHECK(c, ...) do { printf("  %s ", (c) ? "ok   " : "FAIL "); printf(__VA_ARGS__); printf("\n"); if (!(c)) fails++; } while (0)
static int ota_fread(uint32_t a, void *b, uint32_t n) { if (a + n > sizeof fl) return 1; memcpy(b, fl + a, n); return 0; }
static int fl_write(uint32_t a, const void *b, uint32_t n) { const uint8_t *s = b; if (a + n > sizeof fl) return 1; for (uint32_t i = 0; i < n; i++) { if (fl[a + i] != 0xFF) return 1; fl[a + i] = s[i]; } return 0; }
static int fl_erase4k(uint32_t a, uint32_t *k) { (void)k; if (a & 0xFFFu) return 1; memset(fl + a, 0xFF, 0x1000); return 0; }
static uint32_t ota_crc16(const uint8_t *b, uint32_t n, uint32_t c) { while (n--) { c ^= (uint32_t)*b++ << 8; for (int k = 0; k < 8; k++) c = c & 0x8000u ? ((c << 1) ^ 0x1021u) & 0xFFFFu : (c << 1) & 0xFFFFu; } return c; }
static void st_audio_hold(int on) { (void)on; }
static uint8_t nm_stage[8176] __attribute__((aligned(4)));
static void nm_name_clean(char *d, const char *s) { char t[12]; int i = 0; for (; i < 11 && s[i]; i++) t[i] = s[i]; for (; i < 12; i++) t[i] = 0; memcpy(d, t, 12); }
static uint32_t nm_unpack7(const uint8_t *p, uint32_t n, uint8_t *o, uint32_t w) { (void)p; (void)n; (void)o; return w; }
#include "../firmware/px_irs.h"

static void stage(int ver, const char *nm, const float *h)
{
    ir_hdr_t *d = (ir_hdr_t *)nm_stage; int16_t *s = (int16_t *)(nm_stage + IR_HDR); float pk = 0;
    memset(nm_stage, 0, sizeof nm_stage);
    d->magic = IR_MAGIC; d->ver = (uint16_t)ver; d->n = ver == 3 ? 4056 : ver == 1 ? 1024 : 2000; strcpy(d->name, nm);
    for (int i = 0; i < d->n; i++) if (fabsf(h[i]) > pk) pk = fabsf(h[i]);
    d->scale = pk; for (int i = 0; i < d->n; i++) s[i] = (int16_t)lrintf(h[i] / pk * 32767.0f);
    d->crc = (uint16_t)ota_crc16(nm_stage + IR_HDR, d->n * 2u, 0);
}
/* a cabinet: a few decaying modes, at any rate */
static void cab(float *h, int n, double sr) { static const double F[5] = {70, 180, 900, 2600, 4200}, T[5] = {.030, .015, .004, .002, .001}, A[5] = {.5, .4, 1, .8, .6};
    for (int i = 0; i < n; i++) { double t = i / sr, v = 0; for (int k = 0; k < 5; k++) v += A[k] * exp(-t / T[k]) * sin(6.283185307179586 * F[k] * t); h[i] = (float)v; } }
static double mag(const float *h, int n, double f, double sr) { double c = 0, s = 0; for (int i = 0; i < n; i++) { c += h[i] * cos(6.283185307179586 * f * i / sr); s += h[i] * sin(6.283185307179586 * f * i / sr); } return sqrt(c * c + s * s); }
static px_engine E;
int main(void)
{
    static float a[4056], out[2 * PX_IR_LEN];
    char nm[12]; int guard = 1;
    memset(fl, 0xFF, sizeof fl);
    ir_scan();
    cab(a, 4056, 48000);
    stage(3, "LONG", a);
    CHECK(ir_commit(2) == 0 && ir_cache[2].ok && ir_cache[2].lng && ir_cache[3].cont && !ir_cache[3].ok, "a long IR in slot 3 takes slot 4 too");
    CHECK(px_ir_user(2, nm, out) && !strcmp(nm, "LONG"), "it is read back, its check sum right");
    double e = 0, m = 0; for (int i = 0; i < 4000; i++) { e += (out[i] - a[i]) * (out[i] - a[i]); m += a[i] * a[i]; }
    CHECK(PX_IR_LEN < 4096 || 10 * log10(e / m) < -80, "its samples as sent (%.0f dB)", 10 * log10(e / m));
    CHECK(!px_ir_name(3, nm) && !px_ir_user(3, nm, 0), "slot 4 is no slot of its own");
    CHECK(ir_erase(3) == 1 && ir_cache[2].ok, "it cannot be emptied alone");
    stage(4, "SHORT", a);
    CHECK(ir_commit(3) == 4 && ir_cache[2].ok, "nor written over");
    CHECK(ir_commit(5) == 0 && ir_cache[5].ok && !ir_cache[5].lng && !ir_cache[6].cont, "a short one in slot 6 takes one slot");
    stage(3, "LONG2", a);
    CHECK(ir_commit(4) == 4 && !ir_cache[4].ok && ir_cache[5].ok, "a long one does not go where the next slot is taken");
    CHECK(ir_commit(19) == 4, "nor in the last slot");
    CHECK(ir_commit(7) == 0 && ir_cache[8].cont && px_ir_user(7, nm, out), "a long one over two parts of the flash (slots 8 and 9)");
    CHECK(ir_rename(7, "RENAMED") == 0 && px_ir_name(7, nm) && !strcmp(nm, "RENAMED") && px_ir_user(7, nm, out), "renamed, its samples kept");
    stage(4, "SHORT2", a);
    CHECK(ir_commit(7) == 0 && !ir_cache[8].cont && fl[ir_addr(8)] == 0xFF, "a short one over it frees the slot after it");
    CHECK(ir_erase(2) == 0 && !ir_cache[2].ok && !ir_cache[3].cont && fl[ir_addr(3)] == 0xFF, "emptied, both slots are free");
    for (int v = 1; v <= 4; v++) { stage(v == 1 ? 2 : v, "GUARD", a); if (ir_commit(10) ) guard = 0; for (int s = 0; s < 20; s++) for (int i = 0xF00; i < 0xF08; i++) if (fl[ir_addr(s) + i] != 0xFF) guard = 0; }
    CHECK(guard, "the update loader's bytes stay erased in every sector");
    nm_stage[IR_HDR + 77] ^= 4; CHECK(ir_commit(12) == 1 && !ir_cache[12].ok, "a damaged one is refused");
    /* an earlier record, at 44.1 kHz: the same cabinet at the engine's rate */
    static float b[2000]; cab(b, 2000, 44100); for (int i = 0; i < 400; i++) b[1600 + i] *= 0.5f + 0.5f * cosf(3.14159f * (float)i / 400.0f); stage(2, "OLD", b);
    CHECK(ir_commit(0) == 0 && px_ir_user(0, nm, out), "a 44.1 kHz record of an earlier version still loads");
    double worst = 0; for (double f = 50; f < 12000; f *= 1.15) { const double d = 20 * log10(mag(out, PX_IR_LEN, f, PX_SR) / (mag(b, 2000, f, 44100))); if (getenv("V")) printf("%.0f:%.2f ", f, d); if (fabs(d) > worst) worst = fabs(d); }
    CHECK(worst < 0.5, "it sounds the same at the engine's rate: 50 Hz to 12 kHz within %.2f dB", worst);
    /* the engine: the long one, convolved over its whole length */
    stage(3, "PLAY", a); ir_commit(14);
    px_preset_t p; px_preset_factory(&p, 1); for (int i = 0; i < PX_NBLK; i++) p.on[i] = 0;
    p.on[PX_B_CAB] = 1; p.type[PX_B_CAB] = PX_CAB_IR; p.p[PX_B_CAB][0] = (uint8_t)px_ir_knob(14); p.p[PX_B_CAB][1] = p.p[PX_B_CAB][2] = 0;
#if PX_BASS
    p.p[PX_B_CAB][3] = 100; p.p[PX_B_CAB][4] = 50;
#endif
    px_engine_init(&E, PX_SR); px_engine_set(&E, &p);
    static float y[2][8192], ref[8192]; float x[64];
    for (int r = 0; r < 2; r++) {                      /* r 1: an IR of one sample: what the block does round the convolution */
        if (r) { static float one[2000]; one[0] = 1.0f; stage(4, "ONE", one); ir_commit(16); p.p[PX_B_CAB][0] = (uint8_t)px_ir_knob(16); px_engine_init(&E, PX_SR); px_engine_set(&E, &p); }
        for (int k = 0; k < 8192; k += 64) { memset(x, 0, sizeof x); if (k == 1024) x[0] = 0.5f; px_engine_process(&E, x, y[r] + k, 64); }
    }
    px_ir_user(14, nm, out);
    for (int i = 0; i < 8192; i++) { double v = 0; for (int k = 0; k < PX_IR_LEN && k <= i; k++) v += (double)out[k] * y[1][i - k]; ref[i] = (float)v; }
    double g = 0, q = 0; for (int i = 0; i < 8192; i++) { g += y[0][i] * ref[i]; q += ref[i] * ref[i]; } g /= q;
    double er = 0, en = 0, te = 0, tl = 0; for (int i = 0; i < 8192; i++) { const double d = y[0][i] - g * ref[i]; er += d * d; en += y[0][i] * y[0][i]; if (i > 1024 + PX_IR_LEN / 2) { te += d * d; tl += y[0][i] * y[0][i]; } }
    if (getenv("V")) for (int i = 1024; i < 8192; i += 256) printf("%d %.5f %.5f\n", i - 1024, y[0][i], g * ref[i]);
    CHECK(10 * log10(er / en) < -45 && 10 * log10(te / tl) < -45, "an impulse comes out as the whole IR (%.0f dB apart; its second half %.0f dB, itself %.0f dB down)", 10 * log10(er / en), 10 * log10(te / tl), 10 * log10(tl / en));
    printf(fails ? "irs: %d FAILED\n" : "irs: OK\n", fails);
    return fails != 0;
}
