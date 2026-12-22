/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket Bass — a capture on the Bass build as the pedal runs it (v49). The start-up timing works with no factory model
 * (up to v48 it timed nothing: one core, no routine by hand, twice the time there is); then the two-core pipeline with the
 * network split by layers (firmware/px_audio.h dsp_lp_run), with every pedal of the board on and a cabinet IR, gives the
 * one-core output bit for bit, a block later. An optional argument: a file of the capture's weights (floats) to use.
 *   cc -O1 -DPXN_EMUVEC -DPX_USER_EXTERN=1 -DPX_BASS=1 -DPX_SR=48000.0f -DPX_IR_LEN=4096 -Iengine tests/engine/bass_nam_test.c firmware/px_math.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int px_nam_user(int slot, char *name12, float *level_db, float *w);
int px_ir_user(int slot, char *name12, float *h);
#include "../../engine/px_dsp.c"
static float W[PXN_NW];
int px_nam_user(int slot, char *n, float *lv, float *w) { if (slot) return 0; strcpy(n, "CAPTURE"); if (lv) *lv = 0.0f; if (w) memcpy(w, W, sizeof W); return 1; }
int px_ir_user(int slot, char *n, float *h) { if (slot) return 0; strcpy(n, "IR"); if (h) for (int i = 0; i < PX_IR_LEN; i++) h[i] = expf(-(float)i / 700.0f) * sinf((float)i * 0.05f + 0.3f); return 1; }
static uint32_t clk;
static uint32_t ticks(void) { return clk += 997u; }
static int hrun(void (*fn)(uint32_t), uint32_t arg) { fn(arg); return 1; }
static int hnone(void (*fn)(uint32_t), uint32_t arg) { (void)fn; (void)arg; return 1; }   /* (a helper that never runs: the waits do its work) */
static int hwait(void) { return 0; }
enum { FR = 128, AB = 150 };
static px_engine e;
static float sg[FR * AB], rf[FR * AB], gt[FR * AB], nb[2][FR], cl[2][FR];
#define FAIL(...) do { printf("bass_nam_test FAILED: " __VA_ARGS__); printf("\n"); return 1; } while (0)
int main(int argc, char **argv)
{
    static uint8_t lpm[PX_NAM_LP_BYTES] __attribute__((aligned(8)));
    uint32_t r = 99u;
    for (int i = 0; i < PXN_NW; i++) { r = r * 1103515245u + 12345u; W[i] = (float)((int32_t)r >> 8) * (0.2f / 8388608.0f); }
    if (argc > 1) { FILE *f = fopen(argv[1], "rb"); if (!f || fread(W, 4, PXN_NW, f) != PXN_NW) FAIL("no weights in %s", argv[1]); fclose(f); }
    px_nam_lp_mem(lpm, sizeof lpm);
    px_nam_helper(hrun, hwait);
    px_nam_check(ticks);
    if (!pxn_frame_ticks() || !px_nam_tuned(0)) FAIL("the start-up timing has no model: the network stays on its slowest way");
    int two = 0; for (int m = 0; m < PXN_MODES; m++) if (PXN_MC[m].h && px_nam_tuned(m)) two++;
    if (!two) FAIL("no two-core way was timed");
    pxn_mode_v = 5; pxn_rd = 1;                        /* (this clock counts calls, it cannot choose: the way the pedal picks) */
    px_nam_helper(hnone, hwait);
    { const int d = px_nam_lp_equiv(); if (d) FAIL("the layer split differs from one core (%d)", d); }
    px_nam_helper(hrun, hwait);
    for (int i = 0; i < FR * AB; i++) sg[i] = 0.12f * expf(-(float)(i % 9000) / 5000.0f) * (sinf((float)i * 0.0081f) + 0.5f * sinf((float)i * 0.0162f));
    int n = 0;
    for (int v = 0; v < 4; v++) {                      /* the pedals: none, all (each EQ and octave of the Bass) */
        px_preset_t p;
        px_preset_factory(&p, 1);
        static const uint8_t EQ[4] = {PX_EQ_BASS, PX_EQ_BASS, PX_EQ_G7, PX_EQ_PARAM}, OC[4] = {PX_PIT_BASSOCT, PX_PIT_BASSOCT, PX_PIT_OC2, PX_PIT_POLYOCT};
        p.on[PX_B_AMP] = p.on[PX_B_CAB] = 1; p.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(PX_NAM_NFACT); p.p[PX_B_CAB][0] = (uint8_t)px_ir_knob(0); p.p[PX_B_CAB][3] = v == 2 ? 60 : 100;
        p.type[PX_B_EQ] = EQ[v]; p.type[PX_B_PITCH] = OC[v]; px_g7_init(&p); *px_g7_at(&p, 2) = 80;
        p.on[PX_B_GATE] = p.on[PX_B_COMP] = p.on[PX_B_PITCH] = p.on[PX_B_EQ] = (uint8_t)(v > 0);
        pxn_mode_v = 0;
        px_engine_init(&e, PX_SR); px_engine_set(&e, &p);
        if (!px_nam_m.ready || !ir_ok) FAIL("the capture or the IR did not load");
        for (int b = 0; b < AB * 2; b++) px_engine_process(&e, sg + 64 * b, rf + 64 * b, 64);
        memset(&pxb, 0, sizeof pxb);
        px_engine_init(&e, PX_SR); px_engine_set(&e, &p);
        pxn_mode_v = 5;
        if (!px_nam_dual(&e) || !px_nam_lp(&e, 1)) FAIL("the capture does not run on two cores");
        memset(gt, 0, sizeof gt);
        int cur = 0;
        for (int b = 0; b < AB; b++) {
            r = r * 1103515245u + 12345u;
            if ((r >> 24) < 60) px_nam_lp_split((int)((r >> 8) % PXN_NL));
            for (uint32_t k = px_nam_lp_queued(); k; k--) px_nam_lp_b(&e);
            if (b) for (int o = 0; o < FR; o += 64) { px_cln_r = cl[cur ^ 1] + o; px_engine_part(&e, nb[cur ^ 1] + o, gt + FR * (b - 1) + o, 64, PX_PART_POST); }
            for (int o = 0; o < FR; o += 64) { px_cln_w = cl[cur] + o; px_engine_part(&e, sg + FR * b + o, nb[cur] + o, 64, PX_PART_PRE); }
            for (int o = 0; o < FR; o += 64) { px_engine_part(&e, nb[cur] + o, nb[cur] + o, 64, PX_PART_NAM); for (unsigned k = (r >> (4 + o / 32)) & 3u; k; k--) px_nam_lp_b(&e); }
            cur ^= 1;
        }
        px_nam_lp(&e, 0); px_cln_w = 0; px_cln_r = 0;
        double er = 0, en = 0; for (int i = 0; i < FR * (AB - 1); i++) { er += (rf[i] - gt[i]) * (rf[i] - gt[i]); en += rf[i] * rf[i]; }
        if (!(en > 1e-6)) FAIL("silence");
        if (er > en * 1e-8) { int i = 0; while (rf[i] == gt[i]) i++; FAIL("board %d differs from sample %d on (%.1f dB)", v, i, 10 * log10(er / en)); }
        n++;
        memset(&pxb, 0, sizeof pxb);
    }
    {   /* v52: a capture just loaded, nothing played: no thump (pxn_settle), and the network stands still there */
        px_preset_t p; float z[64] = {0}, y[64], d = 0;
        px_preset_factory(&p, 1);
        p.on[PX_B_AMP] = 1; p.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(PX_NAM_NFACT);
        pxn_mode_v = 0;
        px_engine_init(&e, PX_SR); px_engine_set(&e, &p);
        for (int b = 0; b < 100; b++) {
            pxn_process(&px_nam_m, z, y, 64);
            static float y0; if (!b) y0 = y[0];
            for (int i = 0; i < 64; i++) if (fabsf(y[i] - y0) > d) d = fabsf(y[i] - y0);
        }
        if (d > 0.0f) FAIL("the network moves after its start with nothing played (%g)", d);
    }
    printf("bass_nam_test ok: timed at start-up (%d two-core ways), %d boards the same on two cores as on one\n", two, n);
    return 0;
}
