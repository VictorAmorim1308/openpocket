/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the user cabinet IRs in flash (v38).
 *
 * (OpenPocket Bass: 20 slots, ir_addr below; first) 8 slots of 4 KiB at 0xF4000..0xFC000 (above the preset store; the update loader leaves this range alone:
 * loader/ldr_core.c LDR_IR_LO/HI). A slot: a 64-byte header, then PX_IR_TAPS (2000; v1: 1024) 16-bit samples at 44.1 kHz:
 *   magic "OPIR", version 2, 2000, name (11 chars + 0), scale (float: the samples' full scale), CRC16 of the samples.
 * The web editor (docs/pxir.js) reads the user's WAV file, resamples it to 44.1 kHz, keeps its first 1024 samples (a
 * short fade at the end), and sends it in pieces (IR_WRITE) into the staging buffer, which is the NAM models' (one
 * upload at a time); IR_COMMIT checks it (header, CRC) and writes the slot with the audio held, as for a NAM model.
 * The names are read once at boot into RAM; the samples are read from the flash only when a preset picks the IR (a full
 * change: px_engine_set with the audio held, as the NAM weights). The engine sets the level (px_dsp.c ir_load_h).
 */
#pragma once

#define IR_BASE   0xF4000u
#define IR_SLOT   0x1000u
/* OpenPocket Bass: 20 slots. 0..7 as before at 0xF4000..0xFC000 (kept through the update); 8..18 at 0xE5000..0xF0000
 * (above the update loader's staging, below the preset store: unused by OpenPocket); 19 at 0xFC000. Each range is
 * user data for the update loader (loader/ldr_core.c LDR_IR2, LDR_IR3) and writable by the app (px_usb.h). Bytes
 * 0xF00..0xF07 of each sector stay erased (no update record): the samples skip them (IR_GAP below). */
#define IR2_BASE  0xE5000u
#define IR3_BASE  0xFC000u
static uint32_t ir_addr(uint32_t s)
{
    return s < 8u ? IR_BASE + s * IR_SLOT : s < 19u ? IR2_BASE + (s - 8u) * IR_SLOT : IR3_BASE + (s - 19u) * IR_SLOT;
}
#define IR_MAGIC  0x5249504Fu                    /* "OPIR" */
#define IR_HDR    64u
/* A slot's record: the header, then n samples. Versions 1 (1024) and 2 (2000) are at 44.1 kHz, one sector. v48: version 4 is
 * version 2 at 48 kHz; version 3 is a long one, 4056 samples at 48 kHz (84.5 ms), and takes its slot's sector and the next
 * slot's, which is then no slot of its own (ir_cache.cont). What is not at the engine's rate is brought to it as it is loaded.
 * In each sector the bytes 0xF00..0xF07 stay erased (the update loader's record): the samples go round them (ir_at). */
#define IR_GAP_AT 0xF00u
#define IR_GAP    8u
#define IR_P0     (IR_SLOT - IR_HDR - IR_GAP)     /* the samples' bytes in the first sector, 4024 */
#define IR_TAPS_LONG 4056u
#if OP_BLE_TEST                                  /* (the Bluetooth images: no room to stage a long one; one there is played) */
#define IR_BYTES  (IR_HDR + PX_IR_TAPS * 2u)
#else
#define IR_BYTES  (IR_HDR + IR_TAPS_LONG * 2u)   /* 8176: the staged record (samples contiguous) */
#endif
#define IR_CHUNK  112u                           /* bytes per IR_WRITE (7-bit packed: 128) */
typedef char ir_fit_check[IR_TAPS_LONG * 2u <= IR_P0 + IR_SLOT - IR_GAP && PX_IR_TAPS * 2u <= IR_P0 ? 1 : -1];

typedef struct {
    uint32_t magic;
    uint16_t ver, n;
    char name[12];
    float scale;                                 /* sample k = s[k] / 32767 * scale */
    uint16_t crc;                                /* CRC16 (ota_crc16) of the samples */
    uint8_t pad[IR_HDR - 26u];
} ir_hdr_t;
typedef char ir_hdr_check[sizeof(ir_hdr_t) == IR_HDR ? 1 : -1];
typedef char ir_stage_check[sizeof nm_stage >= IR_BYTES ? 1 : -1];
#define ir_stage nm_stage                        /* (the NAM models' staging buffer: one upload at a time) */

static struct { uint8_t ok, lng, cont; char name[12]; } ir_cache[PX_IR_N];
static uint32_t ir_gen;
static uint8_t ir_pv = 0xFFu;                    /* OpenPocket Bass: IR_PREVIEW, as nm_pv (px_models.h): the staged IR in slot ir_pv */

static int ir_hdr_ok(const ir_hdr_t *h)
{
    return h->magic == IR_MAGIC && ((h->ver == 1u && h->n == 1024u) || ((h->ver == 2u || h->ver == 4u) && h->n == PX_IR_TAPS) ||
                                    (h->ver == 3u && h->n == IR_TAPS_LONG))
        && h->scale > 0.0f && h->scale < 1000.0f;
}
/* where byte o of slot s's samples is in the flash, and how many follow it there */
static uint32_t ir_at(uint32_t s, uint32_t o, uint32_t *run)
{
    uint32_t base = ir_addr(s), at = IR_HDR + o;
    if (o >= IR_P0) { base = ir_addr(s + 1u); at = o - IR_P0; }
    if (at < IR_GAP_AT) *run = IR_GAP_AT - at;
    else { at += IR_GAP; *run = IR_SLOT - at; }
    return base + at;
}
static int ir_flash_rw(uint32_t s, uint8_t *buf, uint32_t n, int w)   /* the first n bytes of slot s's samples */
{
    for (uint32_t o = 0, m, a; o < n; o += m) {
        a = ir_at(s, o, &m);
        if (m > n - o) m = n - o;
        if (w ? fl_write(a, buf + o, m) : ota_fread(a, buf + o, m)) return 1;
    }
    return 0;
}
/* n samples at rate from -> h, m of them at PX_SR (windowed sinc, 16 zero crossings a side). s: past h's end */
static void ir_resample(float *h, int m, const int16_t *s, int n, float k, uint32_t from)
{
    const uint32_t to = (uint32_t)PX_SR, g = 300u;     /* 44100 / 300 = 147, 48000 / 300 = 160 */
    const uint32_t up = to / g, dn = from / g;
    const float fc = up < dn ? (float)up / (float)dn : 1.0f;
    const int Z = 17;
    const float cx = cosf(3.14159265f * fc), sx = sinf(3.14159265f * fc), cw = cosf(3.14159265f / (float)(Z + 1)), sw = sinf(3.14159265f / (float)(Z + 1));
    for (int i = 0; i < m; i++) {
        const uint32_t t = (uint32_t)i * dn;
        const int c = (int)(t / up);
        const float fr = (float)(t % up) / (float)up;
        /* the sine and the Hann window's cosine step by a fixed angle: by recurrence (a load is one preset change's) */
        const float d0 = (float)(1 - Z) - fr, ax = 3.14159265f * fc, aw = 3.14159265f / (float)(Z + 1);
        float sn = sinf(ax * d0), cs = cosf(ax * d0), wc = cosf(aw * d0), ws = sinf(aw * d0), acc = 0.0f;
        for (int j = c - Z + 1; j <= c + Z; j++) {
            const float x = ax * ((float)(j - c) - fr);
            if (j >= 0 && j < n) acc += (float)s[j] * (0.5f + 0.5f * wc) * (x > -1.0e-3f && x < 1.0e-3f ? 1.0f : sn / x);
            const float t1 = sn * cx + cs * sx, t2 = wc * cw - ws * sw;
            cs = cs * cx - sn * sx; sn = t1; ws = ws * cw + wc * sw; wc = t2;
        }
        h[i] = acc * k * fc * ((float)dn / (float)up);   /* (as much energy a second, whatever the rate; ir_load_h levels it anyway) */
    }
}
static void ir_expand(float *h, const int16_t *sm, const ir_hdr_t *hd)   /* the record's samples -> h, PX_IR_LEN at PX_SR */
{
    const float k = hd->scale / 32767.0f;
    const uint32_t from = hd->ver <= 2u ? 44100u : 48000u;
    int n = hd->n;
    if (from == (uint32_t)PX_SR) {
        if (n > PX_IR_LEN) n = PX_IR_LEN;
        for (int i = 0; i < n; i++) h[i] = (float)sm[i] * k;
    } else {
        int m = (int)((uint32_t)n * ((uint32_t)PX_SR / 300u) / (from / 300u));
        if (m > PX_IR_LEN) m = PX_IR_LEN;
        ir_resample(h, m, sm, n, k, from);
        n = m;
    }
    if (n == PX_IR_LEN) for (int i = 0; i < 32; i++) h[n - 1 - i] *= (float)(i + 1) / 33.0f;   /* (cut short: no click at its end) */
    for (int i = n; i < PX_IR_LEN; i++) h[i] = 0.0f;
}
static void ir_scan(void)
{
    ir_hdr_t h;
    for (uint32_t s = 0; s < PX_IR_N; s++) {
        ir_cache[s].ok = ir_cache[s].lng = ir_cache[s].cont = 0;
        if (s && ir_cache[s - 1u].lng) { ir_cache[s].cont = 1; continue; }   /* the end of the long one before it */
        if (ota_fread(ir_addr(s), &h, sizeof h) || !ir_hdr_ok(&h) || (h.ver == 3u && s + 1u >= PX_IR_N)) continue;
        ir_cache[s].ok = 1; ir_cache[s].lng = h.ver == 3u;
        nm_name_clean(ir_cache[s].name, h.name);
    }
    ir_gen++;
}
/* the engine's hook (engine/px_dsp.h): the name from the cache, the samples from the flash (checked) */
int px_ir_user(int slot, char *name12, float *h)
{
    if (slot >= 0 && slot == (int)ir_pv) {       /* the preview: the staged record */
        const ir_hdr_t *hd = (const ir_hdr_t *)ir_stage;
        const int16_t *sm = (const int16_t *)(ir_stage + IR_HDR);
        nm_name_clean(name12, hd->name);
        if (h) ir_expand(h, sm, hd);
        return 1;
    }
    if (slot < 0 || slot >= PX_IR_N || !ir_cache[slot].ok) return 0;
    memcpy(name12, ir_cache[slot].name, 12);
    if (h) {
        ir_hdr_t hd;
        const uint32_t off = ir_addr((uint32_t)slot);
        int16_t *sm = (int16_t *)(h + PX_IR_LEN);      /* the samples into the free half after h (engine/px_dsp.h) */
        if (ota_fread(off, &hd, sizeof hd) || !ir_hdr_ok(&hd)) return 0;
        const int n = hd.n;
        if (ir_flash_rw((uint32_t)slot, (uint8_t *)sm, (uint32_t)n * 2u, 0)) return 0;
        if ((uint16_t)ota_crc16((const uint8_t *)sm, (uint32_t)n * 2u, 0) != hd.crc) return 0;
        ir_expand(h, sm, &hd);
    }
    return 1;
}
/* IR_WRITE: piece idx of the staging buffer; 0 = ok */
static int ir_write_piece(uint32_t idx, const uint8_t *packed, uint32_t n)
{
    uint32_t off = idx * IR_CHUNK;
    if (off >= IR_BYTES) return 1;
    const uint32_t sh = IR_HDR + PX_IR_TAPS * 2u;      /* (a short record's last piece is not a whole one) */
    uint32_t want = IR_BYTES - off < IR_CHUNK ? IR_BYTES - off : IR_CHUNK, got = nm_unpack7(packed, n, ir_stage + off, want);
    return got == want || (off < sh && sh - off < IR_CHUNK && got == sh - off) ? 0 : 1;
}
static int ir_check(void)                        /* the staged IR: 0 good, 1 invalid */
{
    const ir_hdr_t *h = (const ir_hdr_t *)ir_stage;
    if (!ir_hdr_ok(h) || h->ver < 2u || IR_HDR + h->n * 2u > IR_BYTES) return 1;
    return (uint16_t)ota_crc16(ir_stage + IR_HDR, h->n * 2u, 0) != h->crc;
}
/* IR_COMMIT: the staged IR into slot s. 0 ok, 1 invalid, 2 flash, 4 a long one and the next slot is taken (or s is the end of one) */
static int ir_commit(uint32_t s)
{
    ir_hdr_t *h = (ir_hdr_t *)ir_stage;
    if (s >= PX_IR_N || ir_check()) return 1;
    const int lng = h->ver == 3u;
    if (ir_cache[s].cont || (lng && (s + 1u >= PX_IR_N || ir_cache[s + 1u].ok))) return 4;
    nm_name_clean(h->name, h->name);
    const uint32_t base = ir_addr(s), nb = h->n * 2u;
    uint32_t k;
    int rc = 0;
    st_audio_hold(1);
    if (fl_erase4k(base, &k)) rc = 2;
    if (!rc && (lng || ir_cache[s].lng) && fl_erase4k(ir_addr(s + 1u), &k)) rc = 2;   /* (a short one over a long one: its end too) */
    if (!rc && ir_flash_rw(s, ir_stage + IR_HDR, nb, 1)) rc = 2;
    if (!rc && fl_write(base, ir_stage, IR_HDR)) rc = 2;   /* header last: a cut write leaves no valid slot */
    if (!rc) {
        static uint8_t chk[256];
        if (ota_fread(base, chk, IR_HDR) || memcmp(chk, ir_stage, IR_HDR)) rc = 2;
        for (uint32_t o = 0, m, at; !rc && o < nb; o += m) {   /* the samples, in pieces */
            at = ir_at(s, o, &m);
            if (m > nb - o) m = nb - o;
            if (m > sizeof chk) m = sizeof chk;
            if (ota_fread(at, chk, m) || memcmp(chk, ir_stage + IR_HDR + o, m)) rc = 2;
        }
    }
    ir_scan();                                               /* (v50: before the sound comes back: st_audio_hold) */
    st_audio_hold(0);
    return rc;
}
/* OpenPocket Bass: IR_RENAME, as nm_rename (px_models.h): a slot (not a version 1) read back, renamed, written again */
static int ir_rename(uint32_t s, const char *name)
{
    ir_hdr_t *h = (ir_hdr_t *)ir_stage;
    if (s >= PX_IR_N || !ir_cache[s].ok) return 1;
    st_audio_hold(1);
    int rc = ota_fread(ir_addr(s), ir_stage, IR_HDR) ? 2 : 0;
    if (!rc && (!ir_hdr_ok(h) || h->ver < 2u || IR_HDR + h->n * 2u > IR_BYTES)) rc = 1;
    if (!rc && ir_flash_rw(s, ir_stage + IR_HDR, h->n * 2u, 0)) rc = 2;
    if (!rc) { nm_name_clean(h->name, name); rc = ir_commit(s); }
    st_audio_hold(0);
    return rc;
}
/* IR_ERASE: slot s emptied. 0 ok, 1 invalid, 2 flash */
static int ir_erase(uint32_t s)
{
    uint32_t k;
    int rc = 0;
    if (s >= PX_IR_N || ir_cache[s].cont) return 1;
    st_audio_hold(1);
    if (fl_erase4k(ir_addr(s), &k)) rc = 2;
    if (!rc && ir_cache[s].lng && fl_erase4k(ir_addr(s + 1u), &k)) rc = 2;
    ir_scan();                                               /* (v50: before the sound comes back: st_audio_hold) */
    st_audio_hold(0);
    return rc;
}
