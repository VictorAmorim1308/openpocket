/* OpenPocket Bass: the bass additions against what they promise.
 *  1. USER IR's BLEND through the two-core pipeline (PRE/NAM/POST with the clean signal handed over in cln_w/cln_r,
 *     double-buffered as firmware/px_audio.h does) gives the plain engine's output bit for bit, one block later;
 *  2. BLEND 0 leaves the output as it was without the clean path; BLEND 100 is the clean signal, upside down with
 *     CLN PHASE at INVERT;
 *  3. BLEND 50 with each factory NAM model: with CLN PHASE set the better way the low E is not cancelled (some amps
 *     turn the lows upside down: what CLN PHASE is for);
 *  4. BASS CHORUS keeps a 41 Hz low E untouched and moves a 1 kHz tone;
 *  5. BASS PEQ's mid reaches 40 Hz and its texts read in Hz;
 *  5b, 5c. BASS OCTAVE and OC-2: a plucked note comes out at half, a quarter or twice its pitch, with the octave's own
 *     partials and nothing between them; 5d. they sound from the attack on, on every note of a fast line;
 *  6. the tuner (firmware/px_audio.h, its code copied here) reads the strings of a 5-string bass within 2 cents. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define PX_IR_USER_GIVEN
#include "../../engine/px_dsp.c"

static float cab_ir[PX_IR_LEN];
int px_ir_user(int slot, char *name12, float *h)       /* slot 0: a dark, short bass-cab-like IR; the others empty */
{
    if (slot != 0) return 0;
    if (name12) strcpy(name12, "TEST 8X10");
    if (h) memcpy(h, cab_ir, sizeof cab_ir);
    return 1;
}

#define FR 128
#define NB 200
static px_engine e;
static float sig[FR * NB], ref[FR * NB], got[FR * NB];
static int fails;
#define CHECK(c, m) do { if (c) printf("  ok    %s\n", m); else { printf("  FAIL  %s\n", m); fails++; } } while (0)

static void bass_preset(px_preset_t *p, int blend, int clv, int nam_on)
{
    memset(p, 0, sizeof *p);
    px_order_default(p->order);
    p->on[PX_B_GATE] = 1; p->p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
    p->on[PX_B_AMP] = (uint8_t)nam_on; p->type[PX_B_AMP] = PX_AMP_NAM;
    p->p[PX_B_AMP][0] = (uint8_t)px_nam_knob(0); p->p[PX_B_AMP][1] = 50; p->p[PX_B_AMP][2] = 50;
    p->p[PX_B_AMP][3] = 50; p->p[PX_B_AMP][4] = 50;
    p->on[PX_B_CAB] = 1; p->type[PX_B_CAB] = PX_CAB_IR;
    p->p[PX_B_CAB][0] = (uint8_t)px_ir_knob(0); p->p[PX_B_CAB][1] = 0; p->p[PX_B_CAB][2] = 0;
    p->p[PX_B_CAB][3] = (uint8_t)blend; p->p[PX_B_CAB][4] = (uint8_t)clv;
#if PX_BASS
    p->p[PX_B_CAB][4] = 50;                              /* (Bass: LEVEL 0 dB; BLEND SRC is gone) */
    p->p[PX_AMP_LVL_B][PX_AMP_LVL_K] = 50;               /* the amp's LEVEL, 0 dB */
#endif
}

static void run_plain(const px_preset_t *p, const float *in, float *out, int nfr)
{
    px_engine_init(&e, 44100.0f); px_engine_set(&e, p);
    for (int o = 0; o < nfr; o += 64) px_engine_process(&e, in + o, out + o, 64);
}

static float rms(const float *x, int n) { double s = 0; for (int i = 0; i < n; i++) s += (double)x[i] * x[i]; return (float)sqrt(s / n); }

static float tone(const float *x, float hz)            /* a partial's level over the test note's 0.25..1.25 s */
{
    const float co = 2.0f * cosf(6.2831853f * hz / 44100.0f);
    double s0, s1 = 0, s2 = 0;
    for (int i = 55125; i < 99225; i++) { const float w = 0.5f - 0.5f * cosf(6.2831853f * (float)(i - 55125) / 44100.0f); s0 = x[i] * w + co * s1 - s2; s2 = s1; s1 = s0; }
    return (float)sqrt(s1 * s1 + s2 * s2 - co * s1 * s2) + 1e-9f;
}

/* the tuner, as in firmware/px_audio.h (between its markers) */
static uint32_t pxc_status __attribute__((unused));
#define PXC_READY 1
#define OP_BLE_TEST 0
#include "tuner_copy.h"

int main(void)
{
    for (int i = 0; i < PX_IR_LEN; i++) {               /* a decaying, low-passed noise burst: a cabinet of sorts */
        static unsigned s = 99;
        s = s * 1103515245u + 12345u;
        cab_ir[i] = (((s >> 8) & 65535) / 32768.0f - 1.0f) * expf(-(float)i / 60.0f) * 0.2f;
    }
    for (int i = 1; i < PX_IR_LEN; i++) cab_ir[i] = 0.7f * cab_ir[i - 1] + 0.3f * cab_ir[i];
    cab_ir[0] += 0.5f;
    unsigned s = 7;
    for (int i = 0; i < FR * NB; i++) {
        s = s * 1103515245u + 12345u;
        sig[i] = 0.3f * sinf((float)i * 0.0157f) * (i % 9000 < 5000) + 0.02f * (((s >> 8) & 65535) / 32768.0f - 1.0f);
    }

    printf("1. BLEND through the pipeline\n");
    {
        const int cases[][2] = {{50, 0}, {100, 100}, {30, 60}, {0, 0}};
        for (unsigned c = 0; c < sizeof cases / sizeof cases[0]; c++) {
            px_preset_t p;
            bass_preset(&p, cases[c][0], cases[c][1], 1);
            run_plain(&p, sig, ref, FR * NB);
            px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
            static float nb[2][FR], cl[2][FR];
            int cur = 0;
            memset(got, 0, sizeof got);
            for (int b = 0; b < NB; b++) {
                if (b) for (int o = 0; o < FR; o += 64) {
                    px_cln_r = cl[cur ^ 1] + o;
                    px_engine_part(&e, nb[cur ^ 1] + o, got + FR * (b - 1) + o, 64, PX_PART_POST);
                }
                for (int o = 0; o < FR; o += 64) {
                    px_cln_w = cl[cur] + o;
                    px_engine_part(&e, sig + FR * b + o, nb[cur] + o, 64, PX_PART_PRE);
                }
                for (int o = 0; o < FR; o += 64) px_engine_part(&e, nb[cur] + o, nb[cur] + o, 64, PX_PART_NAM);
                cur ^= 1;
            }
            char m[96];
            snprintf(m, sizeof m, "BLEND %d CLN PHASE %d: the pipeline's output = the plain one, one block later",
                     cases[c][0], cases[c][1]);
            CHECK(!memcmp(ref, got, sizeof(float) * FR * (NB - 1)), m);
        }
    }

#if PX_BASS
    printf("2. OpenPocket Bass: CAB MIX (the cabinet alone), NAM LEVEL and GAIN, AMP and CAB of one type\n");
    {
        static float a[FR * NB], b[FR * NB];
        char m[200];
        px_preset_t pm; bass_preset(&pm, 0, 0, 1);       /* MIX 0: the IR's input alone, as the cabinet off */
        run_plain(&pm, sig, a, FR * NB);
        px_preset_t q = pm; q.on[PX_B_CAB] = 0;
        run_plain(&q, sig, b, FR * NB);
        double e2 = 0, r2 = 0;
        for (int i = 4096; i < FR * NB; i++) { e2 += (a[i] - b[i]) * (a[i] - b[i]); r2 += (double)b[i] * b[i]; }
        snprintf(m, sizeof m, "MIX 0: the amp without the IR (difference %.1f dB)", 10 * log10(e2 / r2 + 1e-30));
        CHECK(e2 / r2 < 1e-6, m);
        bass_preset(&pm, 100, 0, 1);                      /* MIX 100: whatever BLEND SRC said, all IR */
        run_plain(&pm, sig, a, FR * NB);
        bass_preset(&q, 100, 0, 1); q.p[PX_B_CAB][4] = 25;   /* CAB LEVEL 25: -6 dB at MIX 100 */
        run_plain(&q, sig, b, FR * NB);
        { double ea = 0, eb = 0; for (int i = 4096; i < FR * NB; i++) { ea += (double)a[i] * a[i]; eb += (double)b[i] * b[i]; }
          snprintf(m, sizeof m, "CAB LEVEL 25 at MIX 100: %.1f dB", 10 * log10(eb / ea));
          CHECK(10 * log10(eb / ea) < -5.0 && 10 * log10(eb / ea) > -6.5, m); }   /* (the 0 dB one meets the output soft clipper a little) */
        CHECK(px_nparams(PX_B_CAB, PX_CAB_IR) == 5 && !strcmp(px_param_name(PX_B_CAB, PX_CAB_IR, 3), "MIX") &&
              !strcmp(px_param_name(PX_B_CAB, PX_CAB_IR, 4), "LEVEL"), "CAB: IR, LOW CUT, HIGH CUT, MIX, LEVEL");
        static float nb2[2][FR], cl2[2][FR];              /* MIX 50 through the pipeline */
        bass_preset(&pm, 50, 0, 1);
        run_plain(&pm, sig, ref, FR * NB);
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &pm);
        int cur = 0; memset(got, 0, sizeof got);
        for (int bb = 0; bb < NB; bb++) {
            if (bb) for (int o = 0; o < FR; o += 64) { px_cln_r = cl2[cur ^ 1] + o; px_engine_part(&e, nb2[cur ^ 1] + o, got + FR * (bb - 1) + o, 64, PX_PART_POST); }
            for (int o = 0; o < FR; o += 64) { px_cln_w = cl2[cur] + o; px_engine_part(&e, sig + FR * bb + o, nb2[cur] + o, 64, PX_PART_PRE); }
            for (int o = 0; o < FR; o += 64) px_engine_part(&e, nb2[cur] + o, nb2[cur] + o, 64, PX_PART_NAM);
            cur ^= 1;
        }
        CHECK(!memcmp(ref, got, sizeof(float) * FR * (NB - 1)), "MIX 50: the pipeline = the plain engine, one block later");
        /* NAM: LEVEL 0 is -12 dB, 25 -6 dB (above 50 this loud test signal meets the output's soft clipper) */
        CHECK(!strcmp(px_param_name(PX_B_AMP, PX_AMP_NAM, 1), "GAIN") && !strcmp(px_param_name(PX_B_AMP, PX_AMP_NAM, 2), "LOW 100 HZ") &&
              !strcmp(px_param_name(PX_B_AMP, PX_AMP_NAM, 3), "MID 600 HZ") && !strcmp(px_param_name(PX_B_AMP, PX_AMP_NAM, 4), "HIGH 3 KHZ"),
              "NAM: MODEL, GAIN, LOW 100 HZ, MID 600 HZ, HIGH 3 KHZ (and LEVEL in the SFX block's 1st)");
        double lv[3];
        for (int j = 0; j < 3; j++) {
            bass_preset(&pm, 0, 0, 1); pm.on[PX_B_CAB] = 0; pm.p[PX_AMP_LVL_B][PX_AMP_LVL_K] = (uint8_t)(j * 25);
            run_plain(&pm, sig, a, FR * NB);
            double en = 0; for (int i = 4096; i < FR * NB; i++) en += (double)a[i] * a[i];
            lv[j] = 10 * log10(en + 1e-30);
        }
        snprintf(m, sizeof m, "NAM LEVEL 0 / 25: %.1f / %.1f dB against 50", lv[0] - lv[2], lv[1] - lv[2]);
        CHECK(fabs(lv[0] - lv[2] + 12.0) < 0.3 && fabs(lv[1] - lv[2] + 6.0) < 0.3, m);
        lv[1] = lv[2];
        /* GAIN 100 drives the capture 12 dB harder; half of that is taken back at its output */
        bass_preset(&pm, 0, 0, 1); pm.on[PX_B_CAB] = 0; pm.p[PX_B_AMP][1] = 100; pm.p[PX_AMP_LVL_B][PX_AMP_LVL_K] = 50;
        run_plain(&pm, sig, a, FR * NB);
        double en = 0; for (int i = 4096; i < FR * NB; i++) en += (double)a[i] * a[i];
        snprintf(m, sizeof m, "NAM GAIN 100: %+.1f dB against 50 (12 dB in, 6 dB taken back: at most +6)", 10 * log10(en + 1e-30) - lv[1]);
        CHECK(10 * log10(en + 1e-30) - lv[1] < 6.5, m);
        /* the amp's bands are fixed (a test build moved them with the SFX block's 1..3: that setting changes nothing now) and
         * px_tone_bq is what the sound does: a quiet sine at 60 Hz and at 1 kHz, LOW +12, with SFX 1 at 50 then at 0 */
        {
            static float si[44100], so0[44100], so1[44100];
            const float fq[2] = {60.0f, 1000.0f};
            int good = 1; char why[160] = "";
            for (int fi = 0; fi < 2; fi++) for (int bf = 0; bf < 2; bf++) {
                for (int i = 0; i < 44100; i++) si[i] = 0.002f * sinf(2.0f * 3.14159265f * fq[fi] * i / 44100.0f);
                px_preset_t p0; bass_preset(&p0, 0, 0, 1); p0.on[PX_B_CAB] = 0; p0.p[PX_AMP_LVL_B][1] = (uint8_t)(bf ? 0 : 50);
                px_preset_t p1 = p0; p1.p[PX_B_AMP][2] = 100;
                run_plain(&p0, si, so0, 44032); run_plain(&p1, si, so1, 44032);
                double e0 = 0, e1 = 0; for (int i = 22050; i < 44032; i++) { e0 += (double)so0[i] * so0[i]; e1 += (double)so1[i] * so1[i]; }
                px_bq f[5]; px_tone_bq(PX_B_AMP, &p1, f);
                const double want = px_bq_db(&f[0], fq[fi]), got = 10 * log10(e1 / e0);
                if (fabs(want - got) > 0.6) good = 0;
                snprintf(why + strlen(why), sizeof why - strlen(why), " %g Hz/%s %.1f:%.1f", fq[fi], bf ? "sfx0" : "sfx50", got, want);
            }
            snprintf(m, sizeof m, "AMP LOW +12 at 100 Hz (whatever SFX 1 says): the sound against the curve, dB%s", why);
            CHECK(good && px_amp_band_hz(0, 0) == 100.0f && px_amp_band_hz(1, 100) == 600.0f && px_amp_band_hz(2, 50) == 3000.0f, m);
        }
        /* a preset that says another amp or cabinet still plays NAM and the USER IR */
        bass_preset(&pm, 100, 0, 1);
        run_plain(&pm, sig, a, FR * NB);
        q = pm; q.type[PX_B_AMP] = 0; q.type[PX_B_CAB] = 0;
        run_plain(&q, sig, b, FR * NB);
        CHECK(px_type_fixed(PX_B_AMP) == PX_AMP_NAM && px_type_fixed(PX_B_CAB) == PX_CAB_IR && !memcmp(a, b, sizeof a),
              "AMP is always NAM and CAB always USER IR, whatever the preset says");
    }

#else
    printf("2. BLEND 0 and 100\n");
    {
        px_preset_t p0, p100, pdi;
        bass_preset(&p0, 0, 0, 1);
        static float a[FR * NB], b[FR * NB];
        run_plain(&p0, sig, a, FR * NB);
        bass_preset(&pdi, 0, 100, 1);                   /* at BLEND 0 the clean path is not heard */
        run_plain(&pdi, sig, b, FR * NB);
        CHECK(!memcmp(a, b, sizeof a), "BLEND 0: BLEND SRC changes nothing");
        bass_preset(&p100, 100, 0, 1);                  /* BLEND 100: the same as amp off + cab off */
        run_plain(&p100, sig, a, FR * NB);
        px_preset_t q = p100; q.on[PX_B_AMP] = 0; q.on[PX_B_CAB] = 0;
        run_plain(&q, sig, b, FR * NB);
        double err = 0, ref2 = 0;
        for (int i = 4096; i < FR * NB; i++) { err += (a[i] - b[i]) * (a[i] - b[i]); ref2 += (double)b[i] * b[i]; }
        char m[96];
        snprintf(m, sizeof m, "BLEND 100: the clean signal alone (difference %.1f dB)", 10 * log10(err / ref2 + 1e-30));
        CHECK(err / ref2 < 1e-6, m);
        bass_preset(&p100, 100, 100, 1);                /* CLN PHASE INVERT: the clean signal upside down */
        run_plain(&p100, sig, a, FR * NB);
        err = 0;
        for (int i = 4096; i < FR * NB; i++) err += (a[i] + b[i]) * (a[i] + b[i]);
        snprintf(m, sizeof m, "BLEND SRC DI INV: the clean signal upside down (difference %.1f dB)", 10 * log10(err / ref2 + 1e-30));
        CHECK(err / ref2 < 1e-6, m);
        char t[16];
        px_param_text(PX_B_CAB, PX_CAB_IR, 4, 0, t);  CHECK(!strcmp(t, "DI"), "BLEND SRC at 0 reads DI (was CLN PHASE NORMAL)");
        px_param_text(PX_B_CAB, PX_CAB_IR, 4, 100, t); CHECK(!strcmp(t, "DI INV"), "BLEND SRC at 100 reads DI INV (was INVERT)");
        px_param_text(PX_B_CAB, PX_CAB_IR, 4, 33, t); CHECK(!strcmp(t, "AMP"), "BLEND SRC at 33 reads AMP");
        px_param_text(PX_B_CAB, PX_CAB_IR, 4, 60, t); CHECK(!strcmp(t, "AMP INV"), "BLEND SRC at 60 reads AMP INV");
        /* AMP: BLEND 100 is the amp alone, the IR left out (only the cabinet is dosed) */
        {
            px_preset_t pa; bass_preset(&pa, 100, 33, 1);
            run_plain(&pa, sig, a, FR * NB);
            px_preset_t qa = pa; qa.on[PX_B_CAB] = 0;
            run_plain(&qa, sig, b, FR * NB);
            double e2 = 0, r2 = 0;
            for (int i = 4096; i < FR * NB; i++) { e2 += (a[i] - b[i]) * (a[i] - b[i]); r2 += (double)b[i] * b[i]; }
            snprintf(m, sizeof m, "BLEND SRC AMP, BLEND 100: the amp without the IR (difference %.1f dB)", 10 * log10(e2 / r2 + 1e-30));
            CHECK(e2 / r2 < 1e-6, m);
            static float nb2[2][FR], cl2[2][FR];          /* and through the pipeline, at BLEND 50 */
            bass_preset(&pa, 50, 33, 1);
            run_plain(&pa, sig, ref, FR * NB);
            px_engine_init(&e, 44100.0f); px_engine_set(&e, &pa);
            int cur = 0; memset(got, 0, sizeof got);
            for (int bb = 0; bb < NB; bb++) {
                if (bb) for (int o = 0; o < FR; o += 64) { px_cln_r = cl2[cur ^ 1] + o; px_engine_part(&e, nb2[cur ^ 1] + o, got + FR * (bb - 1) + o, 64, PX_PART_POST); }
                for (int o = 0; o < FR; o += 64) { px_cln_w = cl2[cur] + o; px_engine_part(&e, sig + FR * bb + o, nb2[cur] + o, 64, PX_PART_PRE); }
                for (int o = 0; o < FR; o += 64) px_engine_part(&e, nb2[cur] + o, nb2[cur] + o, 64, PX_PART_NAM);
                cur ^= 1;
            }
            CHECK(!memcmp(ref, got, sizeof(float) * FR * (NB - 1)), "BLEND SRC AMP: the pipeline = the plain engine, one block later");
        }
    }

#endif
    printf("3. BLEND 50 on a 41 Hz low E with every factory NAM model: the lows with the better CLN PHASE\n");
    {
        /* the amp and the clean signal at a 41 Hz low E (empty IR slot: passes): with CLN PHASE set the way that sounds
         * fuller, BLEND 50 must not lose the low E against the louder of the two alone by more than 3 dB */
        static float in[44100], o[44100];
        for (int i = 0; i < 44100; i++) in[i] = 0.1f * sinf(2.0f * 3.14159265f * 41.2f * i / 44100.0f);
        for (int mo = 0; mo < PX_NAM_NFACT; mo++) {
            px_preset_t p;
            bass_preset(&p, 0, 0, 1);
            p.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(mo); p.p[PX_B_AMP][1] = 30;
            p.p[PX_B_CAB][0] = (uint8_t)px_ir_knob(3);
            float lv[4];
            const int cfg[4][2] = {{0, 0}, {100, 0}, {50, 0}, {50, 100}};
            for (int c = 0; c < 4; c++) {
                p.p[PX_B_CAB][3] = (uint8_t)cfg[c][0]; p.p[PX_B_CAB][4] = (uint8_t)cfg[c][1];
                run_plain(&p, in, o, 44096);
                lv[c] = rms(o + 22050, 22000);
            }
            const float half = 0.5f * (lv[0] > lv[1] ? lv[0] : lv[1]), best = lv[2] > lv[3] ? lv[2] : lv[3];
            char nm[12], msg[128];
            px_nam_name(mo, nm);
            snprintf(msg, sizeof msg, "%-10s NORMAL %+5.1f dB, INVERT %+5.1f dB (vs half the louder): use %s", nm,
                     20 * log10f(lv[2] / half), 20 * log10f(lv[3] / half), lv[2] >= lv[3] ? "NORMAL" : "INVERT");
            CHECK(20 * log10f(best / half) > -3.0f, msg);
        }
    }

    printf("4. BASS CHORUS\n");
    {
        px_preset_t p;
        memset(&p, 0, sizeof p); px_order_default(p.order);
        p.on[PX_B_GATE] = 1; p.p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
        p.on[PX_B_MOD] = 1; p.type[PX_B_MOD] = PX_MOD_BASSCHO;
        p.p[PX_B_MOD][0] = 40; p.p[PX_B_MOD][1] = 60; p.p[PX_B_MOD][2] = 100; p.p[PX_B_MOD][3] = 50;   /* X-OVER 158 Hz */
        char t[16];
        px_param_text(PX_B_MOD, PX_MOD_BASSCHO, 3, 50, t);
        CHECK(!strcmp(t, "158"), "X-OVER at 50 reads 158 (Hz)");
        CHECK(!strcmp(px_type_name(PX_B_MOD, PX_MOD_BASSCHO), "BASS CHORUS") && px_nparams(PX_B_MOD, PX_MOD_BASSCHO) == 4,
              "BASS CHORUS: its name, 4 settings");
        static float in[88200], out[88200], off[88200];
        for (int i = 0; i < 88200; i++) in[i] = 0.25f * sinf(2.0f * 3.14159265f * 41.2f * i / 44100.0f);
        run_plain(&p, in, out, 88192);
        p.on[PX_B_MOD] = 0;
        run_plain(&p, in, off, 88192);
        p.on[PX_B_MOD] = 1;
        double d = 0, r = 0;
        for (int i = 44100; i < 88192; i++) { d += (out[i] - off[i]) * (out[i] - off[i]); r += (double)off[i] * off[i]; }
        char m[96];
#if PX_BASS
        (void)m; (void)r;
        CHECK(d == 0.0, "OpenPocket Bass: the MOD block is taken out, on or off the sound is the same");
#else
        snprintf(m, sizeof m, "41 Hz at MIX 100 against the chorus off: the difference %.1f dB below it", -10 * log10(d / r));
        CHECK(d / r < 0.01, m);
        for (int i = 0; i < 88200; i++) in[i] = 0.25f * sinf(2.0f * 3.14159265f * 1000.0f * i / 44100.0f);
        run_plain(&p, in, out, 88192);
        /* the chorus at 1 kHz: the envelope moves (beating between dry and the swept copy) */
        float lo = 1e9f, hi = 0;
        for (int w = 44100; w + 441 <= 88192; w += 441) { float v = rms(out + w, 441); if (v < lo) lo = v; if (v > hi) hi = v; }
        snprintf(m, sizeof m, "1 kHz is chorused: its level swings %.1f dB", 20 * log10f(hi / lo));
        CHECK(20 * log10f(hi / lo) > 3.0f, m);
#endif
    }

    printf("5. BASS PEQ\n");
    {
        char t[16];
        px_param_text(PX_B_EQ, PX_EQ_BASS, 1, 0, t);
        CHECK(!strcmp(t, "40"), "MID FREQ at 0 reads 40 (Hz)");
        px_param_text(PX_B_EQ, PX_EQ_BASS, 1, 100, t);
        CHECK(!strcmp(t, "4000"), "MID FREQ at 100 reads 4000 (Hz)");
        px_preset_t p;
        memset(&p, 0, sizeof p); px_order_default(p.order);
        p.on[PX_B_GATE] = 1; p.p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
        p.on[PX_B_EQ] = 1; p.type[PX_B_EQ] = PX_EQ_BASS;
        p.p[PX_B_EQ][0] = 50; p.p[PX_B_EQ][1] = 20; p.p[PX_B_EQ][2] = 100; p.p[PX_B_EQ][3] = 30; p.p[PX_B_EQ][4] = 50;
        static float in[44100], out[44100];
        const float f = 40.0f * powf(100.0f, 0.2f);    /* 100 Hz */
        for (int i = 0; i < 44100; i++) in[i] = 0.1f * sinf(2.0f * 3.14159265f * f * i / 44100.0f);
        run_plain(&p, in, out, 44096);
        float g = 20 * log10f(rms(out + 22050, 22000) / rms(in + 22050, 22000));
        char m[96];
        snprintf(m, sizeof m, "MID GAIN +12 dB at 100 Hz: %+.1f dB", g);
        CHECK(fabsf(g - 12.0f) < 0.6f, m);
    }

    printf("5b. BASS OCTAVE\n");
    {
        CHECK(!strcmp(px_type_name(PX_B_PITCH, PX_PIT_BASSOCT), "BASS OCTAVE") && px_nparams(PX_B_PITCH, PX_PIT_BASSOCT) == 4 &&
              !strcmp(px_param_name(PX_B_PITCH, PX_PIT_BASSOCT, 3), "SUB TONE"), "BASS OCTAVE: its name, 4 settings (DRY SUB UP SUB TONE)");
        /* the whole neck: the low B to the G string's 20th fret; each note plucked after a low E that still rings (the
         * tracking must climb from it), with the 2nd harmonic 12 dB over the fundamental on the low strings */
        static const float HZ[] = {30.87f, 41.20f, 55.00f, 73.42f, 98.00f, 130.81f, 174.61f, 233.08f, 311.13f};
        static const char *NM[] = {"B0", "E1", "A1", "D2", "G2", "C3 (G 5th fret)", "F3 (G 10th)", "A#3 (G 15th)", "D#4 (G 20th)"};
        static float in[132300], out[132300];
        for (unsigned k = 0; k < sizeof HZ / sizeof HZ[0]; k++) {
            double ph = 0, pe = 0;
            const float h2 = HZ[k] < 80.0f ? 1.0f : 0.5f, h1 = HZ[k] < 80.0f ? 0.25f : 1.0f;
            for (int i = 0; i < 132300; i++) {
                float v = 0;
                if (i < 44100) {                         /* first 1 s: a low E */
                    const float en = 0.4f * expf(-(float)i / 40000.0f);
                    v = en * (0.25f * sinf((float)pe) + 1.0f * sinf(2 * (float)pe + 0.7f) + 0.6f * sinf(3 * (float)pe + 1.9f));
                    pe += 2.0 * 3.14159265358979 * 41.2 / 44100.0;
                    if (pe > 6.283185307179586) pe -= 6.283185307179586;   /* (small arguments: px_math.c's sinf) */
                } else {                                 /* then the note, plucked */
                    const float en = 0.4f * expf(-(float)(i - 44100) / 40000.0f);
                    v = en * (h1 * sinf((float)ph) + h2 * sinf(2 * (float)ph + 0.7f) + 0.4f * sinf(3 * (float)ph + 1.9f));
                    ph += 2.0 * 3.14159265358979 * HZ[k] / 44100.0;
                    if (ph > 6.283185307179586) ph -= 6.283185307179586;
                }
                in[i] = v;
            }
            for (int up = 0; up < 2; up++) {
                px_preset_t p;
                memset(&p, 0, sizeof p); px_order_default(p.order);
                p.on[PX_B_GATE] = 1; p.p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
                p.on[PX_B_PITCH] = 1; p.type[PX_B_PITCH] = PX_PIT_BASSOCT;
                p.p[PX_B_PITCH][0] = 0; p.p[PX_B_PITCH][1] = up ? 0 : 100; p.p[PX_B_PITCH][2] = up ? 100 : 0;
                p.p[PX_B_PITCH][3] = 100; p.p[PX_B_PITCH][4] = 0;
                run_plain(&p, in, out, 132288);
                /* UP: the note's partials, shifted. SUB: the octave's own (f/2, 3f/2, 5f/2) as loud as the note, and none on the note */
                const float m0 = up ? 2.0f : 0.5f;
                const float d1 = 20 * log10f(tone(out, m0 * HZ[k]) / tone(in, HZ[k])), d3 = 20 * log10f(tone(out, 3 * m0 * HZ[k]) / tone(in, 3 * HZ[k]));
                const float d2 = 20 * log10f(tone(out, 2 * m0 * HZ[k]) / tone(in, 2 * HZ[k]));
                char m[160];
                snprintf(m, sizeof m, "%s %.1f Hz, %s: its partials at %.1f and %.1f Hz, %+.1f and %+.1f dB; at %.1f Hz %+.1f dB",
                         NM[k], HZ[k], up ? "UP +1" : "SUB -1", m0 * HZ[k], 3 * m0 * HZ[k], d1, d3, 2 * m0 * HZ[k], d2);
const float odd = 20 * log10f((tone(out, m0 * HZ[k]) + tone(out, 3 * m0 * HZ[k]) + tone(out, 5 * m0 * HZ[k])) / (tone(in, HZ[k]) + tone(in, 2 * HZ[k])));
                CHECK(up ? d1 > -5.0f && d1 < 9.0f && d3 > -4.0f && d3 < 9.0f && d2 > -4.0f : odd > -4.0f && odd < 12.0f && d2 < odd - 15.0f && d2 < d3 - 15.0f, m);
            }
        }
    }

#if PX_BASS
    printf("5c. OC-2\n");
    {
        CHECK(!strcmp(px_type_name(PX_B_PITCH, PX_PIT_OC2), "OC-2") && px_nparams(PX_B_PITCH, PX_PIT_OC2) == 3, "OC-2: its name, 3 settings (DIRECT, OCT 1, OCT 2)");
        static const float HZ[] = {41.20f, 73.42f, 130.81f, 311.13f};
        static float in[132300], out[132300];
        for (unsigned k = 0; k < 4; k++) for (int o = 1; o <= 2; o++) {   /* a note plucked over a low E that rings, its 2nd harmonic loud */
            double ph = 0, pe = 0;
            const float h2 = HZ[k] < 80.0f ? 1.0f : 0.5f, h1 = HZ[k] < 80.0f ? 0.25f : 1.0f;
            for (int i = 0; i < 132300; i++) {
                const float en = 0.4f * expf(-(float)(i % 44100 + (i >= 88200 ? 44100 : 0)) / 40000.0f);
                if (i < 44100) { in[i] = en * (0.25f * sinf((float)pe) + sinf(2 * (float)pe + 0.7f)); pe += 6.28318530718 * 41.2 / 44100.0; if (pe > 6.28318530718) pe -= 6.28318530718; }
                else { in[i] = en * (h1 * sinf((float)ph) + h2 * sinf(2 * (float)ph + 0.7f) + 0.4f * sinf(3 * (float)ph + 1.9f)); ph += 6.28318530718 * HZ[k] / 44100.0; if (ph > 6.28318530718) ph -= 6.28318530718; }
            }
            px_preset_t p;
            memset(&p, 0, sizeof p); px_order_default(p.order);
            p.on[PX_B_GATE] = 1; p.p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
            p.on[PX_B_PITCH] = 1; p.type[PX_B_PITCH] = PX_PIT_OC2; p.p[PX_B_PITCH][o] = 100;
            run_plain(&p, in, out, 132288);
            const float f = HZ[k] / (float)(1 << o), a1 = tone(out, f), a2 = tone(out, 2 * f), bad = tone(out, 1.5f * f) + tone(out, 0.5f * f);
            char m[140];
            const float a3 = tone(out, 3 * f);
            snprintf(m, sizeof m, "OC-2, %.1f Hz: OCT %d at %.1f Hz, %+.1f dB on the note's; its 2nd %+.1f, 3rd %+.1f dB beside it, between them %.0f dB", HZ[k], o, f,
                     20 * log10f(a1 / tone(in, HZ[k])), 20 * log10f(a2 / a1), 20 * log10f(a3 / a1), 20 * log10f(bad / (a1 + a3)));
            CHECK(a1 + a3 > tone(in, HZ[k]) && a2 < 0.3f * (a1 + a3) && bad < 0.1f * (a1 + a3), m);
        }
    }
#endif
    printf("5d. the octaves, on time\n");
    {   /* a line in sixteenths at 115, notes leaping over the neck, the last one still ringing: the time from each attack to
         * the octave's (half its level, over one period), and the gaps in it after that */
        static const float HZ[8] = {41.20f, 82.41f, 41.20f, 98.00f, 55.00f, 146.83f, 73.42f, 110.00f};
        enum { NN = 24, D = 5760 };
        static float in[NN * D], out[NN * D];
        double ph = 0;
        for (int i = 0; i < NN * D; i++) {
            const int k = i / D, j = i % D;
            const float en = 0.4f * (j < 40 ? (float)j / 40.0f : expf(-(float)j / 12000.0f)), a = (float)ph;
            in[i] = en * (0.5f * sinf(a) + 0.8f * sinf(2 * a + 0.7f) + 0.4f * sinf(3 * a + 1.9f));
            ph += 6.28318530718 * HZ[k % 8] / 44100.0; if (ph > 6.28318530718) ph -= 6.28318530718;
        }
        for (int t = 0; t < (PX_BASS ? 2 : 1); t++) {
            px_preset_t p;
            memset(&p, 0, sizeof p); px_order_default(p.order);
            p.on[PX_B_GATE] = 1; p.p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
            p.on[PX_B_PITCH] = 1; p.type[PX_B_PITCH] = (uint8_t)(t ? PX_PIT_OC2 : PX_PIT_BASSOCT); p.p[PX_B_PITCH][1] = 100; p.p[PX_B_PITCH][3] = 40;
            run_plain(&p, in, out, NN * D);
            float worst = 0; int gaps = 0, all = 0;
            for (int k = 1; k < NN; k++) {
                const int T = (int)(44100.0f / HZ[k % 8]), a = k * D;
                float ref = 0; int up = -1;
                for (int i = a + D / 2; i + 2 * T < a + D; i += 64) { const float r = rms(out + i, 2 * T); if (r > ref) ref = r; }
                for (int i = a; i + T < a + D; i += 32) {
                    const float r = rms(out + i, T);
                    if (up < 0 && r > 0.5f * ref) up = i - a;
                    if (up >= 0) { all++; gaps += r < 0.3f * ref; }
                }
                if (up < 0) up = D;
                if ((float)up / 44.1f > worst) worst = (float)up / 44.1f;
            }
            char m[140];
            snprintf(m, sizeof m, "%s: the octave within %.0f ms of every attack, gone %.1f %% of the time", t ? "OC-2" : "BASS OCTAVE", worst, 100.0f * (float)gaps / (float)all);
            CHECK(worst < 25.0f && gaps * 33 <= all, m);
        }
    }
    printf("6. tuner\n");
    {
        static const float HZ[] = {30.87f, 41.20f, 55.00f, 73.42f, 98.00f, 130.81f, 196.0f, 261.6f};
        static const char *NM[] = {"B0", "E1", "A1", "D2", "G2", "C3", "G3 (harmonic, 12th fret)", "C4 (harmonic, 12th fret)"};
        for (unsigned k = 0; k < sizeof HZ / sizeof HZ[0]; k++) {
            /* a plucked bass string: a strong 2nd harmonic, some 3rd and 4th, decaying, noise */
            static float blk[128];
            tn_w = 0; memset(tn_buf, 0, sizeof tn_buf);
            double ph = 0;
            unsigned sd = 3;
            for (int b = 0; b < 344; b++) {             /* 1 s */
                for (int i = 0; i < 128; i++) {
                    int n = b * 128 + i;
                    float env = 0.5f * expf(-(float)n / 30000.0f);
                    sd = sd * 1103515245u + 12345u;
                    blk[i] = env * (0.6f * sinf((float)ph) + 0.8f * sinf(2 * (float)ph + 0.3f) + 0.3f * sinf(3 * (float)ph)
                                    + 0.2f * sinf(4 * (float)ph)) + 0.002f * (((sd >> 8) & 65535) / 32768.0f - 1.0f);
                    ph += 2.0 * 3.14159265358979 * HZ[k] / (double)PX_SR;
                }
                tn_capture(blk, 128);
            }
            float hz = tuner_estimate();
            float cents = hz > 0 ? 1200.0f * log2f(hz / HZ[k]) : 9999.0f;
            char m[96];
            snprintf(m, sizeof m, "%s %.2f Hz: read %.2f Hz (%+.1f cents)", NM[k], HZ[k], hz, cents);
            CHECK(fabsf(cents) < (HZ[k] > 150.0f ? 3.0f : 2.0f), m);
        }
    }
#if PX_BASS
    printf("7. the bass factory presets (PX_BASS)\n");
    {
        int ok = 1, eqfirst = 1, piped = 1;
        for (int f = 0; f < px_preset_count(); f++) {
            px_preset_t p;
            px_preset_factory(&p, f);
            if (!px_order_valid(p.order)) ok = 0;
            int ie = -1, ia = -1, ic = -1, im = -1, ip = -1;
            for (int i = 0; i < PX_NBLK; i++) {
                if (p.order[i] == PX_B_PITCH) ip = i;
                if (p.order[i] == PX_B_EQ) ie = i;
                if (p.order[i] == PX_B_AMP) ia = i;
                if (p.order[i] == PX_B_CAB) ic = i;
                if (p.order[i] == PX_B_MOD) im = i;
            }
            if (!(ip < ie && ie < ia && ia < ic && ic < im)) eqfirst = 0;
            for (int b = 0; b < PX_NBLK; b++)
                if (p.on[b] && (!px_block_used(b) || b == PX_B_GATE)) ok = 0;   /* (only the bass chain's blocks) */
            if (f < 3) printf("        %02d %s\n", f + 1, p.name);
            /* the plain engine and the pipeline agree on every preset that uses the NAM amp */
            if (p.on[PX_B_AMP] && f < 12) {
                p.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(f % PX_NAM_NFACT);   /* (the user slots are empty here: a factory model) */
                run_plain(&p, sig, ref, FR * 60);
                px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
                static float nb[2][FR], cl[2][FR];
                int cur = 0;
                memset(got, 0, sizeof got);
                for (int b = 0; b < 60; b++) {
                    if (b) for (int o = 0; o < FR; o += 64) { px_cln_r = cl[cur ^ 1] + o; px_engine_part(&e, nb[cur ^ 1] + o, got + FR * (b - 1) + o, 64, PX_PART_POST); }
                    for (int o = 0; o < FR; o += 64) { px_cln_w = cl[cur] + o; px_engine_part(&e, sig + FR * b + o, nb[cur] + o, 64, PX_PART_PRE); }
                    for (int o = 0; o < FR; o += 64) px_engine_part(&e, nb[cur] + o, nb[cur] + o, 64, PX_PART_NAM);
                    cur ^= 1;
                }
                if (memcmp(ref, got, sizeof(float) * FR * 59)) piped = 0;
            }
        }
        CHECK(ok, "every preset: a valid order, only EQ, AMP, CAB, MOD (COMP on SLAP, PITCH on OITAVA) on");
        CHECK(eqfirst, "every preset: PITCH -> EQ -> AMP -> CAB -> MOD");
        CHECK(piped, "the NAM presets (a factory model in the slot): the pipeline = the plain engine, one block later");
    }
#endif
    printf(fails ? "bass test: %d FAILED\n" : "bass test passed\n", fails);
    return fails != 0;
}
