/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the pedal's screen on the PC: firmware/ui.h + ui_text.h + fonts.h drawn into a 240x240 RGB565
 * frame buffer, exactly as the pedal streams it (window + pixels). Writes PPM screenshots of a script of actions.
 *   cc -O1 -Iengine -Ifirmware -o build/uisim tests/uisim.c engine/px_dsp.c firmware/px_math.c -lm
 *   build/uisim OUTDIR        -> OUTDIR/NN_name.ppm ; also checks that every pixel is drawn on each full page
 * The frame buffer starts (and is re-poisoned before each full page) in magenta: any pixel left magenta after a
 * full redraw is a gap in the page's layout. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"
#include "../firmware/px_midi.h"

#include "simlcd.h"
#define POISON 0xF81F

static void fm1_wdt_feed(void) { }
static void fm1_delay_ms(int ms) { (void)ms; }

static px_preset_t PRESET;
static uint32_t cur_preset = 0;
static uint32_t master_vol = 80;
static px_preset_t saved[52];
static int saved_ok[52];
static void st_get(uint32_t k, px_preset_t *p) { if (saved_ok[k]) *p = saved[k]; else px_preset_factory(p, (int)k); }
static int st_save(uint32_t k, const px_preset_t *p) { saved[k] = *p; saved_ok[k] = 1; return 0; }
static int st_reset(uint32_t k) { saved_ok[k] = 0; return 0; }
static int st_saved(uint32_t k) { return saved_ok[k]; }
static void load_preset(uint32_t i) { st_get(i, &PRESET); }
static int sim_pk = -14;                /* the input's peaks (INPUT's meter) */
static int a_peak_db(void) { return sim_pk; }
static int a_level_db(int ch) { return ch ? -84 : -62; }
static uint8_t a_pf[PX_NBLK + 1] = {0, 0, 0, 0, 0, 0, 3, 0, 0, 5, 7, 0, 64};   /* v38: CPU per block (the tuner's footer) */
static uint32_t a_wcut = 2;                            /* v39: wet blocks cut short */
static volatile uint8_t a_tmute;
static int bat_mv = 3920, bat_usb_mv = 0;
static int32_t bat_raw[5] = {612, 1, 0, 3, 91};   /* bat_read's raw values (the tuner page shows them) */
static int bat_pct = -1;                /* (-1: the gauge from bat_mv) */

static void b_num(char *d, uint32_t v) { char t[12]; int n = 0; while (*d) d++; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n) *d++ = t[--n]; *d = 0; }
static void b_str(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static int midi_saved;
static void midi_persist(void) { midi_saved++; }
/* user slots for the list settings (F7): NAM slot 3 and IR slots 2 and 5 hold something, the others are empty */
int px_nam_user(int slot, char *name12, float *level_db, float *w) { (void)w; if (slot != 2) return 0; strcpy(name12, "MY AMP"); if (level_db) *level_db = 0; return 1; }
int px_ir_user(int slot, char *name12, float *h) { (void)h; if (slot != 1 && slot != 4) return 0; strcpy(name12, slot == 1 ? "V30 4X12" : "GREENBACK"); return 1; }
#include "ui_text.h"
#include "ui.h"

static void shot(const char *dir, const char *name)
{
    static int n;
    char p[512];
    snprintf(p, sizeof p, "%s/%02d_%s.ppm", dir, ++n, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6\n240 240\n255\n");
    for (int i = 0; i < 240 * 240; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 31) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    int holes = 0;
    for (int i = 0; i < 240 * 240; i++) holes += fb[i] == POISON;
    printf("%-28s %6lu px sent%s", name, px_sent, holes ? "" : "\n");
    if (holes) printf("   %d pixels never drawn (magenta)\n", holes);
    px_sent = 0;
}
static void poison(void) { for (int i = 0; i < 240 * 240; i++) fb[i] = POISON; }
static void status(void) { ui_status("DSP 42%", 0); }
static void full(void) { poison(); uc.screen = -1; ui_invalidate(); ui_render(); status(); }


/* ---- the design review's quick wins (F1, F2, F3, F4, F13): text that fits, and the state each screen shows ---- */
static int count_col(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t col)
{
    int n = 0;
    for (uint32_t j = y; j < y + h; j++) for (uint32_t i = x; i < x + w; i++) n += fb[j * 240u + i] == col;
    return n;
}
static void play_again(void) { poison(); uc.screen = -1; ui_invalidate(); ui_render(); }
static int quick_wins(const char *d)
{
    char c[16];
    /* F1: every load text the main loop can build fits the box it is drawn in (it used to cut "BYP 2C 150%" to "BYP 2C 15") */
    for (uint32_t l = 0; l <= 999u; l++)
        for (int m = 0; m < 8; m++) {
            int safe = m & 1, bypass = (m >> 1) & 1, late = (m >> 2) & 1;
            ui_load_text(c, l, safe, bypass, late);
            if (ft_width(&FT_SM, c) > ST_W) { printf("F1: \"%s\" is %u px, the box %u\n", c, ft_width(&FT_SM, c), ST_W); return 1; }
        }
    ui_load_text(c, 150, 0, 1, 0);
    if (strcmp(c, "PEAK 150%")) { printf("F1: a peak of 150%% reads \"%s\"\n", c); return 1; }
    ui_load_text(c, 88, 0, 0, 1);
    if (strcmp(c, "DSP 88%!")) { printf("F11: a late block reads \"%s\"\n", c); return 1; }
    if (ft_width(&FT_SM, "KNOB: SELECT  PUSH: EDIT") > ST_X - 2u) { printf("F1: the longest hint no longer fits beside the load figure\n"); return 1; }
    /* F1: overload is a red banner with an instruction, on PLAY (top bar) and on a block page (footer) */
    load_preset(9); cur_preset = 9; ui_blk = PX_B_AMP; ui_home(); play_again(); ui_status("DSP 42%", UI_ST_NORM);
    if (count_col(0, 0, 240, 3, C_ALERT)) { printf("F1: PLAY shows the banner without an overload\n"); return 1; }
    ui_status("PEAK 150%", UI_ST_BYPASS); ui_render(); shot(d, "play_overload_banner");
    if (count_col(0, 0, 240, S_H, C_ALERT) < 240 * 5 || count_col(0, F_Y + 3u, 240, 15, WHT) == 0) { printf("F1: PLAY overload: no red bar, or no instruction in the footer\n"); return 1; }
    ui_push(); ui_render(); shot(d, "edit_overload_banner");
    if (count_col(0, F_Y, 240, 18, C_ALERT) < 240 * 3 || count_col(0, F_Y + 3u, 240, 15, WHT) == 0) { printf("F1: block page overload: the footer is not red\n"); return 1; }
    ui_status("DSP 42%", UI_ST_NORM); ui_render();
    if (count_col(0, F_Y, 240, 18, C_ALERT)) { printf("F1: the footer stays red after the overload ends\n"); return 1; }
    ui_home(); play_again(); ui_status("DSP 42%", UI_ST_NORM);
    if (count_col(0, 0, 240, S_H, C_ALERT)) { printf("F1: the top bar stays red after the overload ends\n"); return 1; }
    /* F2: LOADING shows amber on the MODEL row being edited (the name greys), and amber in the corner on PLAY (the amp name greys) */
    {
        play_again(); ui_status("DSP 61%", UI_ST_NORM);
        int amp = count_col(94, P_NUM_Y + 4u, 142, 23, BLK_COL[PX_B_AMP]);
        ui_status("DSP 61%", UI_ST_LOADING); ui_render(); shot(d, "play_loading");
        if (!amp || count_col(94, P_NUM_Y + 4u, 142, 23, BLK_COL[PX_B_AMP]) || !count_col(ST_X, 3, ST_W, 15, UI_ACC)) { printf("F2: PLAY: the amp name must grey and the corner read LOADING in amber\n"); return 1; }
        ui_status("DSP 61%", UI_ST_NORM); ui_render();
        if (count_col(94, P_NUM_Y + 4u, 142, 23, BLK_COL[PX_B_AMP]) != amp) { printf("F2: PLAY: the amp name must come back when the model plays\n"); return 1; }
        ui_push(); poison(); ui_render(); ui_status("DSP 61%", UI_ST_NORM);
        int row = count_col(BAR_X, E_P0 + 5u, 130, 15, UI_ACC);
        ui_status("DSP 61%", UI_ST_LOADING); ui_render(); shot(d, "edit_model_loading");
        if (count_col(BAR_X, E_P0 + 5u, 130, 15, UI_ACC) <= row || count_col(140, E_P0 + 1u, 90, 23, UI_TXT)) { printf("F2: block page: the MODEL row must read LOADING in amber, the name in grey\n"); return 1; }
        if (count_col(ST_X, F_Y + 3u, ST_W, 15, UI_ACC)) { printf("F2: block page: the corner keeps the load figure\n"); return 1; }
        ui_status("DSP 61%", UI_ST_NORM); ui_render();
        if (count_col(BAR_X, E_P0 + 5u, 130, 15, UI_ACC) != row) { printf("F2: block page: the MODEL row must come back\n"); return 1; }
        ui_home(); play_again(); ui_status("DSP 42%", UI_ST_NORM);
    }
    /* F3: a footswitch on a block page goes back to PLAY (on the block it was on); the band carries the preset number */
    ui_blk = PX_B_AMP; ui_mode = M_EDIT; ui_item = 2;
    ui_preset_step(1);
    if (ui_mode != M_CHAIN || ui_item != 0 || ui_blk != PX_B_AMP || cur_preset != 10) { printf("F3: a footswitch on a block page must return to PLAY\n"); return 1; }
    ui_preset_step(-1);
    if (cur_preset != 9) { printf("F3: the footswitch must still change the preset\n"); return 1; }
    ui_enter_block(PX_B_AMP); poison(); uc.screen = -1; ui_invalidate(); ui_render();
    int band = count_col(8, 6, 24, 19, BLK);
    cur_preset = 11; load_preset(11); ui_render(); shot(d, "edit_band_after_midi_change");   /* (a Program Change keeps the page) */
    if (!band || count_col(8, 6, 24, 19, BLK) == band) { printf("F3: the band must show the new preset number after a MIDI change\n"); return 1; }
    ui_home(); cur_preset = 9; load_preset(9);
    /* F4: while EDITED shows, the footer names SAVE */
    play_again(); ui_status("DSP 42%", UI_ST_NORM);
    if (count_col(0, F_Y + 3u, 240, 15, UI_ACC)) { printf("F4: SAVE is named without an edit\n"); return 1; }
    PRESET.p[PX_B_AMP][1] ^= 7u; ui_render(); shot(d, "play_edited_save_hint");
    if (!count_col(0, F_Y + 3u, 240, 15, UI_ACC)) { printf("F4: EDITED shows, but the footer does not name SAVE\n"); return 1; }
    load_preset(9); ui_render();
    if (count_col(0, F_Y + 3u, 240, 15, UI_ACC)) { printf("F4: the SAVE hint stays after the edit is gone\n"); return 1; }
    /* F13: the label of an off tile reads (contrast of at least 2.5 against the tile; the old one was 1.5 to 3.2) */
    for (int b = 0; b < PX_NBLK; b++) {
        uint16_t fg = ft_mix(BLK_COL[b], C_OFF, 11);
        if (fg == C_OFF || fg == BLK_COL[b]) { printf("F13: block %d: an off label must differ from its tile and from an on tile\n", b); return 1; }
    }
    return 0;
}

/* ---- the full overhaul (v42): the design review's F4 to F17, through ui.h's own controls (ui_buttons, ui_turn, ui_action) ---- */
static uint32_t T = 100000u;                            /* the simulated clock (ms); ui_buttons runs every 5 ms as the main loop */
static void hold(uint32_t mask, uint32_t ms) { for (uint32_t t = 0; t < ms; t += 5u) { ui_buttons(T, mask); T += 5u; } }
static void tap(int b) { hold(1u << b, 40); hold(0, b == UB_FSUP || b == UB_FSDN ? 90 : 5); }   /* (a footswitch waits 120 ms for the other) */
#define CHECK(c, m) do { if (!(c)) { printf("%s\n", m); return 1; } } while (0)
/* the diagnostics as pictures (v42): each figure beside its graphic, colours by state, two pages turned by the knob */
static int px_at(uint32_t x, uint32_t y, uint16_t c) { return fb[y * 240u + x] == c; }
static int diagnostics(const char *d)
{
    char b[48];
    ui_dg.load = 61; ui_dg.peak = 70; ui_dg.cores = 2; ui_dg.split = 1; ui_dg.guard = 93; ui_dg.cl[0] = 52; ui_dg.cl[1] = 56;
    ui_dg.late = 0; ui_dg.bypass = 0;
    diag_draw(); shot(d, "diagnostics");
    CHECK(dg_page == 0 && count_col(10, 60, 220, 6, GRN) && !count_col(10, 60, 220, 6, UI_ACC), "diag: a load of 61 % is a green bar");
    CHECK(px_at(10 + dg_w(93, 100, 220) - 1, 58, WHT) && px_at(10 + dg_w(93, 100, 220) - 1, 67, WHT), "diag: the guard's tick at 93 %");
    CHECK(count_col(88, 93, 144, 6, GRN) && count_col(88, 109, 144, 6, GRN), "diag: a bar for each core");
    {
        uint8_t top[DG_BLK];
        int n = dg_top(top, DG_BLK);
        CHECK(n == 4 && top[0] == PX_NBLK && top[1] == PX_B_REVERB && top[2] == PX_B_DELAY && top[3] == PX_B_CAB, "diag: CPU per block, costliest first");
        CHECK(count_col(52, 165, 148, 5, UI_ACC) && !count_col(52, 180, 148, 5, UI_ACC), "diag: the heaviest block highlighted, the others not");
    }
    CHECK(count_col(2, 122, 76, 18, GRN) && !count_col(2, 122, 76, 18, RED), "diag: no late block: a green chip");
    ui_dg.load = 86; diag_draw();
    CHECK(count_col(10, 60, 220, 6, UI_ACC) && !count_col(10, 60, 220, 6, GRN), "diag: above 80 % the load turns amber");
    ui_dg.late = 1; bat_raw[2] = 3; diag_draw(); shot(d, "diagnostics_late");
    CHECK(count_col(10, 60, 220, 6, RED) && count_col(2, 122, 76, 18, RED), "diag: a late block: the load and its chip in red");
    ui_dg.late = 0; bat_raw[2] = 0; ui_dg.load = 61; ui_dg.split = 0; diag_draw();
    CHECK(!count_col(88, 93, 144, 6, GRN), "diag: no layer split: no core bars (CPU0 --)");
    ui_dg.split = 1;
    /* every figure fits its box at its widest */
    dg_pct(b, "DSP ", 999); CHECK(ft_width(&FT_MD, b) <= 120u, "diag: DSP 999% fits");
    dg_pct(b, "PEAK ", 999); CHECK(ft_width(&FT_SM, b) <= 104u, "diag: PEAK 999% fits");
    CHECK(ft_width(&FT_SM, "CPU1 100%") <= 78u && ft_width(&FT_SM, "LATE 9999") <= 70u && ft_width(&FT_SM, "CLIP 9999") <= 70u
          && ft_width(&FT_SM, "BYPASS OFF") <= 76u && ft_width(&FT_SM, "PK 999%") <= 64u && ft_width(&FT_SM, "CORES 2C") <= 80u
          && ft_width(&FT_SM, "GUARD 93%") <= 80u, "diag: the chips and core figures fit");
    CHECK(ft_width(&FT_SM, "SOFT CLIP: 99999 BLOCKS") <= 204u && ft_width(&FT_SM, "RAW  C9 4095  CH 1") <= DG_W
          && ft_width(&FT_SM, "R -199 DB") <= 74u && ft_width(&FT_SM, "CUT 9999") <= 84u, "diag: page 2's figures fit");
    /* the knob turns the page; both pages are drawn whole */
    poison(); ui_turn(1, 0); CHECK(dg_page == 1, "diag: the knob turns to page 2");
    diag_draw(); shot(d, "diagnostics_2");
    CHECK(count_col(82, 58, 150, 8, GRN) && count_col(82, 58, 150, 8, ui_dark(RED)), "diag: an input meter, green, with its clip zone");
    CHECK(!px_at(DG_X, 112, RED), "diag: no recent soft clip: the marker is dark");
    bat_raw[3]++; diag_draw(); CHECK(px_at(DG_X + 2, 114, RED), "diag: a new soft clip lights the marker");
    for (int i = 0; i < 25; i++) diag_draw();
    CHECK(!px_at(DG_X + 2, 114, RED), "diag: the marker goes dark again");
    CHECK(count_col(DG_X + 3, 159, 40, 16, GRN), "diag: the battery's cell is filled");
    poison(); ui_turn(-1, 0); diag_draw(); shot(d, "diagnostics_1_again");
    CHECK(dg_page == 0, "diag: and back to page 1");
    return 0;
}
static int overhaul(const char *d)
{
    char c[16];
    load_preset(9); cur_preset = 9; ui_blk = PX_B_AMP; ui_mode = M_CHAIN; ui_item = 0; full();
    /* F6: a click of PUSH on PLAY opens the block at its release, no wait; a 2nd one within 350 ms makes it MOVE */
    hold(1u << UB_PUSH, 60); CHECK(ui_mode == M_CHAIN, "F6: PUSH acts at its release");
    hold(0, 5); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_AMP, "F6: one click opens the block at once");
    hold(1u << UB_PUSH, 60); hold(0, 5); CHECK(ui_mode == M_MOVE && ui_blk == PX_B_AMP, "F6: a 2nd click within 350 ms: MOVE");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "MOVE: HOME puts the block back");
    tap(UB_PUSH); hold(0, 400); tap(UB_PUSH); CHECK(ui_mode == M_EDIT, "F6: a 2nd click after 350 ms edits the model, as on any block page");
    tap(UB_HOME);
    tap(UB_PUSH); ui_turn(1, 0); ui_turn(-1, 0); tap(UB_PUSH); CHECK(ui_mode == M_EDIT, "F6: the knob between the clicks: no MOVE");
    tap(UB_HOME);
    hold(1u << UB_PUSH, 850); CHECK(ui_mode == M_SAVE, "hold PUSH: SAVE");
    hold(0, 5); CHECK(ui_mode == M_SAVE, "the release of that hold stays on SAVE");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves SAVE");
    hold(1u << UB_FX, 850); hold(0, 5); CHECK(ui_mode == M_MIDI, "hold FX: MIDI");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves MIDI");
    /* F5: both footswitches, v54: the first waits 120 ms for the other, so the preset does not even change; a late one, the
     * first still down, takes the step back */
    const uint32_t fa = cur_preset;
    hold(1u << UB_FSUP, 60); CHECK(cur_preset == fa, "F5: the first footswitch waits for the other");
    hold(1u << UB_FSUP | 1u << UB_FSDN, 60); CHECK(ui_mode == M_TUNER && cur_preset == fa && a_tmute, "F5: both footswitches: the tuner"); hold(0, 200); tap(UB_FSUP); hold(0, 200);
    CHECK(ui_mode == M_CHAIN && cur_preset == fa, "F5: a footswitch leaves the tuner, the preset as it was");
    hold(1u << UB_FSDN, 40); hold(0, 20); hold(1u << UB_FSUP, 40); CHECK(ui_mode == M_TUNER && cur_preset == fa, "F5: the foot rolls from one to the other: the tuner"); hold(0, 200); tap(UB_HOME);
    hold(1u << UB_FSUP, 130); CHECK(cur_preset == fa + 1, "F5: alone, it changes the preset"); hold(0, 200); tap(UB_FSDN); hold(0, 200); CHECK(cur_preset == fa, "F5: and back");
    hold(1u << UB_FSUP, 20); hold(0, 20); hold(1u << UB_FSUP, 20); hold(0, 200); CHECK(cur_preset == fa + 2, "F5: twice, quickly: two steps"); tap(UB_FSDN); tap(UB_FSDN); hold(0, 200); CHECK(cur_preset == fa, "F5: and back");
    hold(1u << UB_FSUP, 800);
    poison();
    T += 300; hold(1u << UB_FSUP | 1u << UB_FSDN, 60);   /* (the preset's load kept the buttons from being read) */
    CHECK(ui_mode == M_TUNER && cur_preset == fa && a_tmute, "F5: the other one late: the step back, the tuner, muted");
    tuner_draw(108.0f); shot(d, "tuner_flat");
    CHECK(count_col(10, 76, 46, 23, UI_ACC) && !count_col(184, 76, 46, 23, UI_ACC), "F12: flat: an arrow on the left, toward in tune");
    CHECK(count_col(0, 30, 240, 30, UI_BG) == 240 * 30 && count_col(0, 206, 240, 16, UI_BG) == 240 * 16, "F12: no diagnostics on the tuner page");
    tuner_draw(112.5f); CHECK(!count_col(10, 76, 46, 23, UI_ACC) && count_col(184, 76, 46, 23, UI_ACC), "F12: sharp: the arrow on the right");
    tuner_draw(110.0f); CHECK(!count_col(10, 76, 46, 23, UI_ACC) && !count_col(184, 76, 46, 23, UI_ACC), "F12: in tune: no arrow");
    hold(0, 300);
    hold(1u << UB_FSDN, 40); hold(1u << UB_FSDN | 1u << UB_FSUP, 40); hold(0, 300);
    CHECK(ui_mode == M_CHAIN && cur_preset == 9 && !a_tmute, "F5: both footswitches leave the tuner, the preset as it was");
    tap(UB_FSUP); hold(0, 200); tap(UB_FSDN); hold(0, 200);
    CHECK(ui_mode == M_CHAIN && cur_preset == 9, "F5: footswitches 200 ms apart are two presses");
    /* F12: hold HOME: the tuner; held on: the diagnostics (the photo the release notes ask for), with the sound on */
    hold(1u << UB_HOME, 750); CHECK(ui_mode == M_TUNER, "hold HOME 0.7 s: the tuner");
    poison();
    hold(1u << UB_HOME, 700); CHECK(ui_mode == M_DIAG && !a_tmute, "F12: HOME held on: the diagnostics, the sound on");
    hold(0, 5); CHECK(ui_mode == M_DIAG, "the release leaves the diagnostics open");
    if (diagnostics(d)) return 1;
    tap(UB_FX); CHECK(ui_mode == M_CHAIN, "any control leaves the diagnostics");
    full();
    /* F11: the load figure in plain words, amber when high, red when a block ran late */
    CHECK(ui_load_kind(85, 0, 0, 0, 0) == UI_ST_HIGH && ui_load_kind(80, 0, 0, 0, 0) == UI_ST_NORM && ui_load_kind(85, 1, 0, 0, 0) == UI_ST_NORM
          && ui_load_kind(85, 0, 0, 1, 0) == UI_ST_LATE && ui_load_kind(85, 0, 1, 1, 0) == UI_ST_BYPASS && ui_load_kind(5, 0, 1, 1, 1) == UI_ST_LOADING,
          "F11: the load's kind");
    ui_load_text(c, 42, 0, 0, 0); CHECK(!strcmp(c, "DSP 42%"), "F11: the load reads DSP 42%");
    ui_status("DSP 85%", UI_ST_HIGH); ui_render(); shot(d, "play_dsp_high");
    CHECK(count_col(ST_X, 3, ST_W, 15, UI_ACC) && !count_col(ST_X, 3, ST_W, 15, RED), "F11: a high load in amber");
    ui_status("DSP 91%!", UI_ST_LATE); ui_render(); CHECK(count_col(ST_X, 3, ST_W, 15, RED), "F11: a late block in red");
    ui_status("DSP 42%", UI_ST_NORM); ui_render();
    /* F8: HOME on PLAY: the preset list; the knob browses without loading, PUSH loads, HOME goes back */
    poison(); tap(UB_HOME); CHECK(ui_mode == M_LIST, "F8: HOME on PLAY: the preset list"); ui_render(); shot(d, "preset_list");
    for (int i = 0; i < 3; i++) ui_turn(1, 0);
    ui_render(); shot(d, "preset_list_browsed");
    CHECK(cur_preset == 9 && ls_at == 12, "F8: the knob browses without loading");
    tap(UB_PUSH); CHECK(cur_preset == 12 && ui_mode == M_CHAIN, "F8: PUSH loads the preset shown and returns to PLAY");
    tap(UB_HOME); ui_turn(-1, 0); tap(UB_HOME); CHECK(ui_mode == M_CHAIN && cur_preset == 12, "F8: HOME leaves the list without loading");
    tap(UB_HOME); tap(UB_FSUP); CHECK(ui_mode == M_CHAIN && cur_preset == 13, "F8: a footswitch on the list steps and shows PLAY");
    tap(UB_HOME); tap(UB_AMP); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_AMP && PRESET.on[PX_B_AMP], "F8: a block button on the list opens it, without switching it");
    ui_home(); full();
    /* F4: one unsaved edit survives a preset change and comes back with its slot */
    load_preset(9); cur_preset = 9; full();
    PRESET.p[PX_B_AMP][1] ^= 7u;
    uint8_t ed = PRESET.p[PX_B_AMP][1];
    ui_preset_step(1); CHECK(cur_preset == 10 && !ui_dirty(), "F4: the next preset plays as saved");
    ui_preset_step(-1); ui_render(); shot(d, "play_edit_kept");
    CHECK(ui_dirty() && PRESET.p[PX_B_AMP][1] == ed, "F4: back on the edited preset: the edit is back, EDITED");
    ui_preset_step(1); ui_preset_step(1); ui_preset_step(-1); ui_preset_step(-1);
    CHECK(ui_dirty() && PRESET.p[PX_B_AMP][1] == ed, "F4: the edit waits while other presets play");
    ui_preset_step(1); PRESET.p[PX_B_AMP][2] ^= 3u; ui_preset_step(-1);
    CHECK(!ui_dirty(), "F4: an edit elsewhere takes the place of the first");
    ui_preset_step(1); CHECK(ui_dirty(), "F4: that edit is kept in turn");
    load_preset(10); PRESET.p[PX_B_AMP][1] ^= 5u; { px_preset_t q = PRESET; ui_preset_step(1); st_save(10, &q); st_gen++; } ui_preset_step(-1);
    CHECK(!ui_dirty() && st_saved(10), "F4: a slot saved over meanwhile: the kept edit is dropped");
    st_reset(10); st_gen++; load_preset(9); cur_preset = 9;
    /* F7: a list setting steps one filled item a detent, fast or not, skips empty slots, stops at the last; it shows its place */
    PRESET.type[PX_B_AMP] = PX_AMP_NAM; PRESET.on[PX_B_AMP] = 1; PRESET.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(0);
    ui_blk = PX_B_AMP; ui_mode = M_EDIT; ui_item = 2; full();
    for (int i = 1; i < PX_NAM_NFACT; i++) { ui_turn(1, i & 1); CHECK(px_nam_model(PRESET.p[PX_B_AMP][0]) == i, "F7: one model a detent, fast or not"); }
    ui_turn(1, 0); CHECK(px_nam_model(PRESET.p[PX_B_AMP][0]) == PX_NAM_NFACT + 2, "F7: the empty user slots are skipped");
    ui_turn(1, 0); CHECK(px_nam_model(PRESET.p[PX_B_AMP][0]) == PX_NAM_NFACT + 2, "F7: it stops at the last filled one");
    ui_render(); shot(d, "edit_nam_model_list");
    { int n, at = ui_list_place(PX_B_AMP, PX_NAM_N, PX_NAM_NFACT + 2, &n); CHECK(n == 13 && at == 13, "F7: its place: 13 of 13"); }
    for (int i = 0; i < 40; i++) ui_turn(-1, 1);
    CHECK(px_nam_model(PRESET.p[PX_B_AMP][0]) == 0, "F7: back to the first model, and no further");
    PRESET.type[PX_B_CAB] = PX_CAB_IR; PRESET.on[PX_B_CAB] = 1; PRESET.p[PX_B_CAB][0] = (uint8_t)px_ir_knob(1); PRESET.p[PX_B_CAB][1] = 30; PRESET.p[PX_B_CAB][2] = 0;
    ui_blk = PX_B_CAB; ui_mode = M_EDIT; ui_item = 2; full(); shot(d, "edit_user_ir_list");
    ui_turn(1, 0); CHECK(px_ir_slot(PRESET.p[PX_B_CAB][0]) == 4, "F7: USER IR: the next filled slot");
    ui_turn(1, 0); CHECK(px_ir_slot(PRESET.p[PX_B_CAB][0]) == 4, "F7: USER IR: stops at the last filled slot");
    {   /* F17: the cut frequencies with their unit */
        char b[16];
        strcpy(b, "89"); ui_hz_text(b, 0); CHECK(!strcmp(b, "89 HZ"), "F17: Hz");
        strcpy(b, "6325"); ui_hz_text(b, 0); CHECK(!strcmp(b, "6.3 KHZ"), "F17: kHz");
        strcpy(b, "20000"); ui_hz_text(b, 1); CHECK(!strcmp(b, "OFF"), "F17: HIGH CUT at 0 is off");
        for (int v = 0; v <= 100; v++)
            for (int k = 1; k <= 2; k++) {
                px_param_text(PX_B_CAB, PX_CAB_IR, k, v, b); ui_hz_text(b, k == 2 && v == 0);
                CHECK(ft_width(&FT_MD, b) <= 90u, "F17: a cut frequency does not fit its box");
            }
    }
    /* F14: on PLAY, the line under the tiles names a NAM amp's model and a user IR */
    ui_home(); ui_blk = PX_B_AMP; full();
    int m0 = count_col(62, P_INFO_Y, 132, 23, UI_TXT);
    PRESET.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(5); ui_render(); shot(d, "play_info_nam_model");
    CHECK(count_col(62, P_INFO_Y, 132, 23, UI_TXT) != m0, "F14: the line under the tiles follows the NAM model");
    /* F9: the block page's selection goes in the order drawn: ON at the top, MODEL, the settings */
    ui_blk = PX_B_AMP; ui_mode = M_BLOCK; ui_item = 0;
    ui_turn(-1, 0); CHECK(ui_item == 1u, "F9: back from MODEL: ON");
    ui_turn(1, 0); CHECK(ui_item == 0u, "F9: on from ON: MODEL");
    ui_turn(1, 0); CHECK(ui_item == 2u, "F9: on from MODEL: the first setting");
    ui_item = 1; ui_turn(-1, 0); CHECK((int)ui_item == ui_nitems() - 1, "F9: back from ON: the last setting");
    ui_turn(1, 0); CHECK(ui_item == 1u, "F9: on from the last setting: ON");
    /* F10: FX steps through its blocks in the preset's chain order, as the tiles read */
    load_preset(9); cur_preset = 9; ui_home();
    for (int i = 0, last = -1; i < 7; i++) {
        tap(UB_FX);
        int pos = ui_pos_of(ui_blk);
        CHECK(ui_mode == M_BLOCK && ui_is_fx(ui_blk) && pos > last, "F10: FX goes on along the chain");
        last = pos;
    }
    tap(UB_FX); CHECK(ui_blk == PRESET.order[0] || ui_pos_of(ui_blk) < 3, "F10: after the last, FX starts again from the first");
    /* F17: SYN's page is SYNTH; a block of one model shows no arrows */
    CHECK(!strcmp(ui_block_name(PX_B_SYN), "SYNTH"), "F17: SYN's page is SYNTH");
    ui_blk = PX_B_GATE; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_gate_no_arrows");
    CHECK(px_ntypes(PX_B_GATE) == 1 && !count_col(8, E_TYPE_Y, 20, 23, UI_ACC), "F17: NOISE GATE: no arrows");
    /* F15, F16: SAVE says a copy keeps its name; RESTORE FACTORY says RESTORE and does nothing on a factory sound */
    ui_home(); load_preset(9); cur_preset = 9; full();
    poison(); save_open(); save_knob(1); save_draw(); shot(d, "save_copy_keeps_name");
    CHECK(count_col(0, 186, 240, 15, UI_DIM), "F15: SAVE to another slot says the name stays");
    while (sv_dest != SV_FACTORY) save_knob(-1);
    save_draw(); shot(d, "save_restore_nothing");
    CHECK(sv_dest == SV_FACTORY && !st_saved(9), "F16: RESTORE FACTORY");
    tap(UB_PUSH); CHECK(ui_mode == M_SAVE && !st_saved(9), "F16: PUSH does nothing when there is nothing to restore");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves SAVE");
    full();
    return 0;
}

#if PX_BASS
/* OpenPocket Bass: PLAY as a pedalboard. The knob only moves the ring and changes the panel: the board keeps still
 * (21 Dec 2026: it stopped on the pedals that were off too, and each one redrew the whole board at another size) */
static int bass_play(const char *d)
{
    static uint16_t was[240 * 240];
    static const uint8_t USED[6] = {PX_B_GATE, PX_B_PITCH, PX_B_COMP, PX_B_EQ, PX_B_AMP, PX_B_CAB};
    for (uint32_t set = 0; set < 64u; set++) {           /* every set of pedals */
        cur_preset = 1 + (set & 1u); load_preset(cur_preset); bp_slot = ~0u;
        int on = 0;
        for (int i = 0; i < 6; i++) { PRESET.on[USED[i]] = set >> i & 1u; on += set >> i & 1u; }
        ui_blk = PX_B_AMP; ui_pvol = 0; ui_mode = M_CHAIN; ui_item = 0; full();
        for (int i = 0; i < 240 * 240; i++) CHECK(fb[i] != POISON, "bass PLAY: a pixel is never drawn");
        const int stops = 2 + on + (on < 6);             /* the VOL, each pedal that is on, the +, the IN meter (v53) */
        int seen = 0;
        while (ui_pvol != 1) { ui_turn(-1, 0); ui_render(); CHECK(++seen < 10, "bass PLAY: the knob never reaches the VOL"); }
        px_preset_t before = PRESET;
        for (int k = 0; k < stops; k++) {
            memcpy(was, fb, sizeof was);
            const uint32_t b0 = bp_set; bp_rect at[7]; memcpy(at, bp_at, sizeof at);
            ui_turn(1, 0); ui_render();
            CHECK(bp_set == b0 && !memcmp(at, bp_at, sizeof at), "bass PLAY: the knob moved the pedals");
            CHECK(ui_pvol || PRESET.on[ui_blk], "bass PLAY: the knob stopped on a pedal that is off");
            for (int y = 0; y < 240; y++) for (int x = 0; x < 240; x++)      /* outside the volume, the board, its line, the footer */
                if (fb[y * 240 + x] != was[y * 240 + x] && !(y >= 98 && y < 118) && y < 129) { printf("bass PLAY: the knob changed %d,%d\n", x, y); return 1; }
        }
        CHECK(ui_pvol == 1, "bass PLAY: the knob comes round to the VOL");
        CHECK(!memcmp(&before, &PRESET, sizeof before), "bass PLAY: browsing changes the sound");
        memcpy(was, fb, sizeof was); full();
        CHECK(!memcmp(was, fb, sizeof was), "bass PLAY: drawn in steps it differs from drawn whole");
    }
    {   /* v54: the names beside the number: short, two words, one long word, the widest letters, lower case */
        static const char *const NM[8] = {"DI LIMPO", "FUNK", "FOO FIGHTERS", "HYSTERIA", "WWWWWWWWWWWWW", "Slap & Pop", "PALHETA ROCK", "MOTOWN"};
        for (int k = 0; k < 8; k++) {
            cur_preset = 0; load_preset(0); bp_slot = ~0u;
            memset(PRESET.name, 0, 14); strncpy(PRESET.name, NM[k], 13);
            for (int i = 0; i < 6; i++) PRESET.on[USED[i]] = k & 1 ? i != 1 : USED[i] == PX_B_AMP || USED[i] == PX_B_EQ;
            if (k < 6) { ui_dirty(); ui_ref = PRESET; }
            ui_blk = PX_B_AMP; ui_pvol = 0; ui_mode = M_CHAIN; full(); shot(d, "bass_name");
            for (int i = 0; i < 240 * 240; i++) CHECK(fb[i] != POISON, "bass PLAY: a pixel is never drawn (name)");
            /* nothing edited: the footer comes for the move and the volume, and goes */
            if (k < 6) for (int m = 0; m < 2; m++) {
                memcpy(was, fb, sizeof was);
                if (m) { while (ui_pvol != 1) { ui_turn(-1, 0); ui_render(); } tap(UB_PUSH); ui_render(); CHECK(bp_hint(), "bass PLAY: no footer"); tap(UB_PUSH); ui_render(); while (ui_pvol || ui_blk != PX_B_AMP) { ui_turn(1, 0); ui_render(); } }
                else { ui_move_start(); ui_render(); CHECK(bp_hint(), "bass PLAY: no footer"); ui_move_drop(); ui_render(); }
                CHECK(!bp_hint() && !memcmp(was, fb, sizeof was), "bass PLAY: the footer leaves something behind");
            }
        }
    }
    CHECK(ft_width(&FT_SM, "MASTER 100") <= 84u, "bass PLAY: MASTER 100 is cut");
    /* the + adds one, HOME adds none */
    cur_preset = 3; load_preset(3); bp_slot = ~0u;
    for (int i = 0; i < 6; i++) PRESET.on[USED[i]] = USED[i] == PX_B_AMP || USED[i] == PX_B_CAB;
    ui_blk = PX_B_AMP; ui_pvol = 0; ui_mode = M_CHAIN; full(); shot(d, "bass_amp_cab");
    ui_turn(1, 0); ui_render(); shot(d, "bass_cab");
    ui_turn(1, 0); CHECK(ui_pvol == 2, "bass +: after the last pedal"); ui_render(); shot(d, "bass_plus");
    tap(UB_PUSH); CHECK(ui_mode == M_ADD, "bass +: PUSH offers the pedals"); ui_render(); shot(d, "bass_add");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN && ui_pvol == 2, "bass +: HOME adds none");
    tap(UB_PUSH); while (bp_add != PX_B_COMP) ui_turn(1, 0);
    tap(UB_PUSH); CHECK(PRESET.on[PX_B_COMP] && ui_blk == PX_B_COMP && !ui_pvol && ui_mode == M_CHAIN, "bass +: the pedal is on the board, on, selected");
    ui_render(); shot(d, "bass_added");
    /* switched off on its page: it stays on the board, dark, until another preset */
    ui_enter_block(PX_B_COMP); ui_enter_block(PX_B_COMP); CHECK(!PRESET.on[PX_B_COMP], "bass: off"); tap(UB_HOME); ui_render(); shot(d, "bass_off_kept");
    CHECK(ui_blk == PX_B_COMP && (bp_keep >> PX_B_COMP & 1u), "bass: a pedal switched off stays on the board");
    /* a block opened by its button and left off does not come on the board */
    ui_enter_block(PX_B_EQ); ui_home(); ui_render(); CHECK(ui_blk != PX_B_EQ && !(bp_keep >> PX_B_EQ & 1u), "bass: a look at a page puts nothing on the board");
    tap(UB_FSUP); ui_render(); CHECK(!bp_keep, "bass: another preset starts afresh");
    for (int i = 0; i < 6; i++) PRESET.on[USED[i]] = 1;
    ui_blk = PX_B_EQ; full(); shot(d, "bass_all_eq"); ui_blk = PX_B_GATE; ui_render(); shot(d, "bass_all_gate");
    ui_blk = PX_B_PITCH; ui_move_start(); ui_turn(1, 0); ui_render(); shot(d, "bass_move"); ui_move_drop();
    while (ui_pvol != 1) ui_turn(-1, 0);
    ui_render(); shot(d, "bass_vol"); tap(UB_PUSH); ui_turn(1, 1); ui_render(); shot(d, "bass_vol_edit"); tap(UB_PUSH);
    static const uint8_t LV[4] = {0, 67, 68, 100};
    for (int i = 0; i < 4; i++) { PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] = LV[i]; ui_render(); shot(d, "bass_vol_at"); }
    /* the pedals' own pages: every type, every setting through its range: the texts fit, nothing is left undrawn, and what is
     * drawn step by step is what is drawn whole */
    PRESET.p[PX_B_CAB][0] = (uint8_t)px_ir_knob(1); PRESET.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(PX_NAM_NFACT + 2);
    for (int i = 0; i < 6; i++) {
        const int b = USED[i];
        ui_mode = M_CHAIN; ui_enter_block((uint32_t)b); PRESET.on[b] = 1;
        for (int t = 0; t < (px_type_fixed(b) >= 0 ? 1 : px_ntypes(b)); t++) {
            char l[12], v[16];
            if (!px_type_shown(b, t)) continue;
            PRESET.type[b] = (uint8_t)(px_type_fixed(b) >= 0 ? px_type_fixed(b) : t); ui_mode = M_BLOCK; ui_item = 0; full();
            for (int q = 0; q < 240 * 240; q++) CHECK(fb[q] != POISON, "a pedal's page: a pixel is never drawn");
            const int n = ui_np();
            const uint32_t lw = b == PX_B_EQ ? 47 : n - (px_type_fixed(b) >= 0) <= 3 ? 80 : n - (px_type_fixed(b) >= 0) == 4 ? 100 : 78;
            for (int k = 0; k < n; k++) {
                if (ui_list_n(b, PRESET.type[b], k)) continue;
                if (!ui_g7() && ft_width(&FT_SM, pg_name(k, l)) > lw) { printf("a pedal's page: the label %s does not fit\n", pg_name(k, l)); return 1; }
                if (b == PX_B_EQ && !ui_g7() && ft_width(&FT_SM, pg_sub(k, l)) > lw) { printf("the EQ's page: %s does not fit\n", pg_sub(k, l)); return 1; }
                if (ui_g7()) px_g7_init(&PRESET);
                const uint8_t was0 = *ui_pv(k);
                for (int x = 0; x <= 100; x++) {
                    *ui_pv(k) = (uint8_t)x; pg_value(k, v);
                    if (ft_width(&FT_SM, v) > (b == PX_B_EQ ? 47u : lw == 80u ? 36u : 30u)) { printf("a pedal's page: %s of %s does not fit its knob\n", v, ui_pname(k)); return 1; }
                }
                *ui_pv(k) = was0;
            }
            for (int k = 0; k < ui_nitems() + 1; k++) { ui_turn(1, 0); ui_render(); }
            ui_push(); ui_render(); if (ui_mode == M_EDIT && ui_k_of(ui_item) > 0) for (int q = 0; q < 5; q++) { ui_turn(1, 1); ui_render(); }
            memcpy(was, fb, sizeof was); full();
            CHECK(!memcmp(was, fb, sizeof was), "a pedal's page: drawn in steps it differs from drawn whole");
        }
        PRESET.type[b] = (uint8_t)(b == PX_B_PITCH ? PX_PIT_BASSOCT : b == PX_B_EQ ? PX_EQ_BASS : b == PX_B_COMP ? PX_CMP_VCA : px_type_fixed(b) >= 0 ? px_type_fixed(b) : 0);
        ui_mode = M_BLOCK; ui_item = b == PX_B_CAB ? 0u : 2u; full(); shot(d, "bass_page");
        if (b == PX_B_AMP) {                               /* the knob goes over the AMP's page as the eye does; INPUT is the pedal's, whatever the preset */
            static const char *const N[6] = {"INPUT", "GAIN", "LEVEL", "LOW 100 HZ", "MID 600 HZ", "HIGH 3 KHZ"};
            ui_item = 0;
            for (int q = 0; q < 6; q++) { ui_turn(1, 0); CHECK(!strcmp(ui_pname(ui_k_of(ui_item)), N[q]), "the AMP's page: the order of its knobs"); ui_render(); shot(d, "bass_amp_sel"); }
            ui_turn(1, 0); CHECK(ui_item == 1u, "the AMP's page: ON after the last knob"); ui_render(); shot(d, "bass_amp_on");
            ui_turn(1, 0); ui_render(); shot(d, "bass_amp_model"); ui_turn(1, 0); ui_push(); for (int q = 0; q < 5; q++) ui_turn(1, 0);
            CHECK(px_in_trim > 50, "INPUT turns the pedal's trim"); ui_render(); shot(d, "bass_amp_input_edit"); ui_push();
            const uint8_t tr = px_in_trim; load_preset(7); CHECK(px_in_trim == tr, "INPUT stays from preset to preset");
            px_in_trim = 50; load_preset(cur_preset); PRESET.on[b] = 1; ui_item = 2; full();
        }
        if (b == PX_B_PITCH) { PRESET.type[b] = PX_PIT_OC2; full(); shot(d, "bass_oc2"); PRESET.type[b] = PX_PIT_BASSOCT; full(); }
        if (b == PX_B_COMP) {                              /* one compressor, its meter; the knob passes over the one type */
            static const uint8_t V[5] = {45, 79, 60, 51, 62};
            memcpy(PRESET.p[b], V, 5); ui_enter_block(PX_B_GATE); ui_enter_block(PX_B_COMP); ui_render(); CHECK(ui_item == 2u, "COMPRESSOR: opens on its first setting");
            ui_turn(-1, 0); CHECK(ui_item == 1u, "COMPRESSOR: ON before it"); ui_turn(-1, 0); CHECK(ui_item == 6u, "COMPRESSOR: the last one before ON"); ui_turn(1, 0); ui_turn(1, 0);
            px_comp_gr = 9.0f; full(); shot(d, "bass_comp"); memcpy(was, fb, sizeof was); px_comp_gr = 0.0f;
            for (int q = 0; q < 12; q++) { ui_now += 50; ui_render(); } CHECK(memcmp(was, fb, sizeof was), "COMPRESSOR: the meter falls");
            PRESET.type[b] = PX_CMP_STUDIO; PRESET.type[PX_B_EQ] = PX_EQ_5BAND; ui_render(); CHECK(PRESET.type[b] == PX_CMP_VCA && PRESET.type[PX_B_EQ] == PX_EQ_G7, "types no longer offered: the nearest one"); full();
        }
        if (b == PX_B_AMP) { ui_push(); ui_turn(1, 1); ui_render(); shot(d, "bass_page_edit"); ui_push(); ui_item = 1; PRESET.on[b] = 0; ui_render(); shot(d, "bass_page_off"); PRESET.on[b] = 1; }
        if (b == PX_B_EQ) {                                /* GEB-7: sliders */
            const px_preset_t p0 = PRESET;
            PRESET.type[b] = PX_EQ_G7; PRESET.p[PX_B_REVERB][1] = 0;
            for (int k = 0; k < PX_G7_N; k++) if (ft_width(&FT_SM, SL_LB[k]) > 240u / PX_G7_N) { printf("GEB-7: %s: %u px in %d\n", SL_LB[k], (unsigned)ft_width(&FT_SM, SL_LB[k]), 240 / PX_G7_N); return 1; }
            ui_item = 0; full(); for (int k = 0; k < PX_G7_N; k++) CHECK(*ui_pv(k) == 50, "GEB-7: flat until it is set");
            CHECK(PRESET.p[PX_B_REVERB][1] == 0, "GEB-7: looking at it writes nothing");
            shot(d, "bass_g7_flat");
            static const int V[PX_G7_N] = {62, 66, 38, 34, 56, 64, 40, 55};
            for (int k = 0; k < PX_G7_N; k++) {
                ui_mode = M_BLOCK; ui_item = (uint32_t)k + 2u; ui_push();
                while (*ui_pv(k) != V[k] && *ui_pv(k) != V[k] + 1) ui_turn(V[k] > 50 ? 1 : -1, 0);
                ui_push(); ui_render();
            }
            memcpy(was, fb, sizeof was); full(); CHECK(!memcmp(was, fb, sizeof was), "GEB-7: drawn in steps it is drawn whole");
            CHECK(!memcmp(p0.p[b], PRESET.p[b], PX_NPAR), "GEB-7 leaves the other EQs' settings");
            {
                px_bq f[10]; CHECK(px_tone_bq(b, &PRESET, f) == 7, "GEB-7: seven filters");
            }
            {   /* v56: GEB-7 MOD: 250 Hz and 1.5 kHz, the same settings */
                static px_preset_t q; q = PRESET;
                PRESET.type[b] = PX_EQ_G7M; ui_render(); memcpy(was, fb, sizeof was); shot(d, "bass_g7m"); full(); CHECK(!memcmp(was, fb, sizeof was), "GEB-7 MOD: the type changed, drawn whole");
                CHECK(!strcmp(ui_pname(2), "250 HZ") && !strcmp(ui_pname(4), "1.5 KHZ") && !strcmp(ui_pname(3), "500 HZ") && *ui_pv(2) == *px_g7_at(&PRESET, 2), "GEB-7 MOD: its names and settings");
                for (int k = 0; k < PX_G7_N; k++) CHECK(ft_width(&FT_SM, SL_LB[k]) <= 240u / PX_G7_N, "GEB-7 MOD: the names fit");
                for (int k = 0; k < PX_G7_N; k++) *px_g7_at(&PRESET, k) = 50;
                *px_g7_at(&PRESET, 2) = 90; *px_g7_at(&PRESET, 4) = 10;
                px_bq f[10]; const int n = px_tone_bq(b, &PRESET, f); float a = 0, c = 0; for (int i = 0; i < n; i++) { a += px_bq_db(&f[i], 250.0f); c += px_bq_db(&f[i], 1500.0f); }
                CHECK(n == 7 && a > 11.0f && a < 13.0f && c < -11.0f && c > -13.0f, "GEB-7 MOD: +12 dB at 250 Hz, -12 at 1.5 kHz");
                PRESET = q; full();
            }
            ui_item = 5; ui_render(); shot(d, "bass_g7_sel"); ui_push(); ui_render(); shot(d, "bass_g7_edit"); ui_push(); ui_item = 9; ui_render(); shot(d, "bass_g7_level");
            PRESET = p0; full();
        }
        if (b == PX_B_EQ) { ui_item = 4; ui_push(); PRESET.p[b][2] = 70; ui_render(); shot(d, "bass_page_eq_edit"); }
    }
    ui_home();
    /* HOME on a pedal of the board lifts it: the knob moves it, PUSH drops it, HOME puts it back; two quick PUSHes do not */
    cur_preset = 4; load_preset(4); for (int i = 0; i < 6; i++) PRESET.on[USED[i]] = 1;
    ui_blk = PX_B_COMP; ui_pvol = 0; full();
    {
        const px_preset_t p0 = PRESET;
        tap(UB_PUSH); hold(0, 60); tap(UB_PUSH); CHECK(ui_mode == M_EDIT, "bass: two quick PUSHes: the page, then its setting; no MOVE"); tap(UB_HOME);
        CHECK(ui_mode == M_CHAIN, "bass: HOME leaves the page"); ui_render(); shot(d, "bass_home");
        tap(UB_HOME); CHECK(ui_mode == M_MOVE, "bass: HOME on a pedal: MOVE"); ui_render(); shot(d, "bass_lifted"); ui_turn(1, 0); CHECK(memcmp(p0.order, PRESET.order, PX_NBLK), "bass: MOVE moves");
        hold(0, 300); ui_render(); shot(d, "bass_lifted_blink"); memcpy(was, fb, sizeof was); ui_status("DSP 42%", 0); tap(UB_HOME); CHECK(ui_mode == M_CHAIN && !memcmp(p0.order, PRESET.order, PX_NBLK), "bass: HOME again puts it back");
        tap(UB_HOME); ui_turn(1, 0); tap(UB_PUSH); CHECK(ui_mode == M_CHAIN && memcmp(p0.order, PRESET.order, PX_NBLK), "bass: PUSH drops it there"); PRESET = p0;
        /* past the end of the board: PUSH takes it off at once; HOME or a turn back keep it; + brings it back as it was */
        uint8_t v[PX_NBLK];
        const int nb = bp_vis(v);
        ui_blk = PX_B_COMP; tap(UB_HOME); for (int i = 0; i < 12 && !mv_rm; i++) ui_turn(1, 0);
        CHECK(mv_rm == 1, "bass: past the last pedal: REMOVE"); ui_turn(1, 0); CHECK(mv_rm == 1, "bass: and no further"); ui_render(); shot(d, "bass_remove");
        ui_turn(-1, 0); CHECK(!mv_rm && ui_mode == M_MOVE, "bass: a turn back: it stays"); ui_turn(1, 0); tap(UB_HOME);
        CHECK(ui_mode == M_CHAIN && !mv_rm && PRESET.on[PX_B_COMP] && !memcmp(p0.order, PRESET.order, PX_NBLK), "bass: HOME: nothing removed, the order as it was");
        tap(UB_HOME); for (int i = 0; i < 12 && !mv_rm; i++) ui_turn(-1, 0);
        CHECK(mv_rm == -1, "bass: past the first one too"); tap(UB_FSUP);
        CHECK(!mv_rm && ui_mode == M_CHAIN && cur_preset == 5, "bass: a footswitch: the next preset, nothing removed"); cur_preset = 4; PRESET = p0; ui_blk = PX_B_COMP; full();
        tap(UB_HOME); for (int i = 0; i < 12 && !mv_rm; i++) ui_turn(1, 0);
        tap(UB_PUSH); ui_render(); shot(d, "bass_removed");
        CHECK(ui_mode == M_CHAIN && !PRESET.on[PX_B_COMP] && bp_vis(v) == nb - 1 && ui_blk != PX_B_COMP && !memcmp(p0.order, PRESET.order, PX_NBLK) && !memcmp(p0.p, PRESET.p, sizeof p0.p), "bass: PUSH: off the board, the others and its settings as they were");
        memcpy(was, fb, sizeof was); full(); CHECK(!memcmp(was + 240 * 20, fb + 240 * 20, 240 * 190 * 2), "bass: the board drawn after a removal is the board drawn whole");
        for (int i = 0; i < 10 && ui_pvol != 2; i++) ui_turn(1, 0);
        tap(UB_PUSH); tap(UB_PUSH); CHECK(!memcmp(&p0, &PRESET, sizeof p0), "bass: + puts it back in its place");
        for (int k = 0; k < 6; k++) { ui_pvol = 0; bp_vis(v); ui_blk = v[0]; tap(UB_HOME); for (int i = 0; i < 12 && !mv_rm; i++) ui_turn(-1, 0);
        tap(UB_PUSH); ui_render(); }
        CHECK(!bp_vis(v) && ui_pvol == 2, "bass: every pedal removed: the knob is on +"); shot(d, "bass_empty"); PRESET = p0; ui_blk = PX_B_COMP; full();
        ui_pvol = 1; tap(UB_HOME); CHECK(ui_mode == M_LIST, "bass: HOME on VOL: the preset list"); tap(UB_HOME); ui_pvol = 0;
    }
    {   /* v52: on a pedal's page MOD, DLY and REV take its settings, in turn; FX is ON / OFF */
        static const int KEY[3] = {UB_MOD, UB_DLY, UB_REV};
        const px_preset_t p0 = PRESET;
        static const struct { int b, t; const char *n; const char *k[3][3]; } U[8] = {
            {PX_B_AMP, -1, "keys_amp", {{"LOW", "INPUT"}, {"MID", "GAIN"}, {"HIGH", "LEVEL"}}},
            {PX_B_COMP, PX_CMP_VCA, "keys_comp", {{"THRESH", "RELEASE"}, {"RATIO", "LEVEL"}, {"ATTACK"}}},
            {PX_B_EQ, PX_EQ_BASS, "keys_peq", {{"LOW"}, {"MID GAIN", "MID FREQ", "MID Q"}, {"HIGH"}}},
            {PX_B_EQ, PX_EQ_G7, "keys_g7", {{"50 HZ", "120 HZ"}, {"400 HZ", "500 HZ", "800 HZ"}, {"4.5 KHZ", "10 KHZ", "LEVEL"}}},
            {PX_B_PITCH, PX_PIT_OC2, "keys_oc2", {{"DIRECT"}, {"OCT 1"}, {"OCT 2"}}},
            {PX_B_CAB, -1, "keys_cab", {{"LOW CUT"}, {"HIGH CUT"}, {0}}},
            {PX_B_GATE, -1, "keys_gate", {{0}, {0}, {0}}},
            {PX_B_EQ, PX_EQ_PARAM, "keys_param", {{"LOW"}, {"MID GAIN", "MID FREQ", "MID Q"}, {"HIGH"}}}};
        for (int u = 0; u < 8; u++) {
            char nm[16];
            PRESET = p0; ui_blk = (uint32_t)U[u].b; if (U[u].t >= 0) PRESET.type[U[u].b] = (uint8_t)U[u].t;
            if (U[u].t == PX_EQ_G7) px_g7_init(&PRESET);
            PRESET.on[U[u].b] = 1; ui_pvol = 0; ui_mode = M_BLOCK; ui_item = 2; full();
            for (int c = 0; c < 3; c++) {
                int n = 0; while (n < 3 && U[u].k[c][n]) n++;
                for (int i = 0; i <= n; i++) {
                    if (!n) break;
                    tap(KEY[c]); uk_name(ui_k_of(ui_item), nm);
                    if (strcmp(nm, U[u].k[c][i % n]) || ui_mode != M_EDIT) { printf("bass keys: %s key %d press %d: %s, not %s\n", U[u].n, c, i, nm, U[u].k[c][i % n]); return 1; }
                    const uint8_t was = *ui_pv(ui_k_of(ui_item)); ui_turn(was > 50 ? -1 : 1, 0);
                    CHECK(*ui_pv(ui_k_of(ui_item)) != was, "bass keys: the knob turns it at once");
                    ui_render();
                }
            }
            for (int k = 0; k < ui_np(); k++) if (!ui_list_n(U[u].b, PRESET.type[U[u].b], k)) CHECK(uk_of(k) >= 0, "bass keys: every setting has a key");
            tap(KEY[0]); ui_render(); shot(d, U[u].n);
            { static uint16_t w[240 * 240]; memcpy(w, fb, sizeof w); full(); CHECK(!memcmp(w + 240 * 30, fb + 240 * 30, 240 * 210 * 2), "bass keys: the page after its keys is the page drawn whole"); }
            tap(UB_FX); CHECK(!PRESET.on[U[u].b] && UI_PAGE && (int)ui_blk == U[u].b, "bass keys: FX: off, on its page"); tap(UB_FX); CHECK(PRESET.on[U[u].b], "bass keys: FX: on");
            tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "bass keys: HOME: back to the board");
            tap(UB_MOD); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_EQ, "bass keys: on the board MOD opens the EQ");
        }
        PRESET = p0; ui_mode = M_CHAIN; ui_item = 0; full();
    }
    {   /* v53: the INPUT meter: on PLAY after the VOL, and inside the AMP's INPUT */
        const px_preset_t p0 = PRESET; const uint8_t t0 = px_in_trim;
        px_in_trim = 50; ui_blk = PX_B_AMP; PRESET.on[PX_B_AMP] = 1; ui_pvol = 1; ui_mode = M_CHAIN; full();
        ui_turn(-1, 0); CHECK(ui_pvol == 3, "bass input: the knob stops on IN after the VOL"); ui_render(); shot(d, "in_home_sel");
        tap(UB_PUSH); const uint8_t lv = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL];
        for (int i = 0; i < 13; i++) ui_turn(1, 0);
        CHECK(ui_mode == M_PVOL && px_in_trim == 63 && PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == lv, "bass input: the knob sets INPUT, not the VOL");
        CHECK(in_db() == sim_pk + 3, "bass input: the meter shows the level with INPUT");
        static const int PK[4] = {-35, -14, -8, -4};
        for (int i = 0; i < 4; i++) { sim_pk = PK[i]; ui_render(); char n[24]; snprintf(n, sizeof n, "in_home_%d", i); shot(d, n); }
        tap(UB_PUSH); ui_turn(1, 0); CHECK(ui_pvol == 1 && ui_mode == M_CHAIN, "bass input: PUSH: done; on to the VOL");
        ui_pvol = 0; ui_mode = M_BLOCK; ui_item = 7; full();
        for (int i = 0; i < 4; i++) { sim_pk = PK[i]; hold(0, 60); ui_render(); char n[24]; snprintf(n, sizeof n, "in_amp_%d", i); shot(d, n); }
        tap(UB_MOD); tap(UB_MOD); CHECK(ui_k_of(ui_item) == PX_NPAR + 1, "bass input: MOD twice: INPUT"); ui_render(); shot(d, "in_amp_edit");
        { static uint16_t w[240 * 240]; memcpy(w, fb, sizeof w); full(); CHECK(!memcmp(w + 240 * 30, fb + 240 * 30, 240 * 210 * 2), "bass input: drawn in steps as drawn whole"); }
        sim_pk = -14; px_in_trim = t0; PRESET = p0; ui_mode = M_CHAIN; ui_item = 0; full();
    }
    /* the EQ's analyser: the sound just after the EQ, through the engine itself */
    {
        static px_engine en;
        static float bi[64], bo[64];
        for (int b = 0; b < PX_NBLK; b++) PRESET.on[b] = 0;
        PRESET.type[PX_B_EQ] = PX_EQ_BASS; memset(PRESET.p[PX_B_EQ], 50, 5); px_engine_init(&en, 44100.0f); px_engine_set(&en, &PRESET);
        ui_mode = M_BLOCK; ui_blk = PX_B_EQ; ui_item = 2; full(); CHECK(px_an_on, "the analyser runs on the EQ's page");
        static const float TF[3] = {55.0f, 440.0f, 4000.0f};
        uint32_t now = 100000; double ph = 0;
        for (int on = 0; on < 2; on++) for (int t = 0; t < 3; t++) {
            PRESET.on[PX_B_EQ] = (uint8_t)on; px_engine_set(&en, &PRESET);
            for (int bl = 0; bl < 700; bl++) {
                for (int i = 0; i < 64; i++) { ph += 6.283185307 * TF[t] / 44100.0; bi[i] = 0.1f * (float)sin(ph); }
                px_engine_process(&en, bi, bo, 64);
                if (bl % 4 == 0) { now += 6; ui_buttons(now, 0); ui_render(); }
            }
            int top = 0; for (int i = 1; i < SP_N; i++) if (sp_h[i] > sp_h[top]) top = i;
            const float hz = gr_hz(GR_PX0 + top * SP_W + SP_W / 2), want = 40.0f + 4.328f * logf(hz * 0.01f);
            if (getenv("AN")) { printf("on %d tone %g top %g h %d want %g:", on, TF[t], hz, sp_h[top], want); for (int i = 0; i < SP_N; i++) printf(" %d", sp_h[i]); puts(""); }
            CHECK(hz > TF[t] / 1.2f && hz < TF[t] * 1.2f, "the analyser: a tone's bar is the highest");
            CHECK(sp_h[top] > want - 8.0f && sp_h[top] < want + 2.0f, "the analyser: its level");
        }
        for (int bl = 0; bl < 100; bl++) { now += 20; ui_buttons(now, 0); ui_render(); }
        for (int i = 0; i < SP_N; i++) CHECK(!sp_h[i], "the analyser: no sound, no bars");
        PRESET.on[PX_B_EQ] = 1; PRESET.p[PX_B_EQ][0] = 65; PRESET.p[PX_B_EQ][1] = 55; PRESET.p[PX_B_EQ][2] = 28; PRESET.p[PX_B_EQ][4] = 68; px_engine_set(&en, &PRESET); ui_render();
        static const float NT[3] = {41.2f, 82.4f, 146.8f};
        for (int nt = 0; nt < 3; nt++) {                  /* a plucked string: its harmonics, the high ones dying first */
            for (int bl = 0; bl < (getenv("LIVE") ? 700 : 130); bl++) {
                for (int i = 0; i < 64; i++) {
                    const double t = (bl * 64 + i) / 44100.0; double v = 0;
                    for (int h = 1; h < 40; h++) v += sin(6.283185307 * NT[nt] * h * t) * fabs(sin(h * 0.55)) / h * exp(-t * (1.5 + h * 0.7));
                    bi[i] = (float)(0.22 * v);
                }
                px_engine_process(&en, bi, bo, 64);
                if (bl % 4 == 0) { now += 6; ui_buttons(now, 0); ui_render(); if (getenv("LIVE") && bl % 40 == 0) shot(getenv("LIVE"), "live"); }
            }
            shot(d, "bass_eq_live");
        }
        memcpy(was, fb, sizeof was); ui_status("DSP 42%", 0); uint8_t kh[SP_N]; memcpy(kh, sp_h, sizeof kh); full(); memcpy(sp_h, kh, sizeof kh);
        CHECK(!memcmp(was + 240 * 64, fb + 240 * 64, 240 * 64 * 2), "the analyser: the bars drawn one by one are the graph drawn whole");
        {
            static const int V[PX_G7_N] = {62, 66, 38, 34, 56, 64, 40, 55};
            PRESET.type[PX_B_EQ] = PX_EQ_G7; px_g7_init(&PRESET); for (int k = 0; k < PX_G7_N; k++) *px_g7_at(&PRESET, k) = (uint8_t)V[k];
            px_engine_set(&en, &PRESET); ui_mode = M_EDIT; ui_item = 5; ui_render();
            for (int bl = 0; bl < 100; bl++) {
                for (int i = 0; i < 64; i++) {
                    const double t = (bl * 64 + i) / 44100.0; double v = 0;
                    for (int h = 1; h < 60; h++) v += sin(6.283185307 * 55.0 * h * t) * fabs(sin(h * 0.55)) / h * exp(-t * (1.5 + h * 0.5));
                    bi[i] = (float)(0.22 * v);
                }
                px_engine_process(&en, bi, bo, 64);
                if (bl % 4 == 0) { now += 6; ui_buttons(now, 0); ui_render(); }
            }
            shot(d, "bass_g7_live");
        }
        ui_home(); ui_render(); CHECK(!px_an_on, "the analyser rests on the other screens"); ui_blk = PX_B_COMP; hold(0, 1000);
    }
    /* the feet change the preset from any screen of the board, and leave nothing behind on the next one */
    for (int st = 0; st < 4; st++) {
        cur_preset = 4; load_preset(4); PRESET.on[PX_B_GATE] = 0; ui_mode = M_CHAIN; ui_blk = PX_B_AMP; PRESET.on[PX_B_AMP] = 1; ui_pvol = 0; full();
        if (st == 0) { ui_pvol = 1; ui_push(); } else if (st == 1) ui_move_start(); else if (st == 2) ui_pvol = 2; else { ui_pvol = 2; ui_push(); }
        tap(UB_FSUP); ui_render();
        CHECK(cur_preset == 5 && ui_mode == M_CHAIN && ui_pvol != 2, "bass: a footswitch while setting the volume, moving or adding: the next preset, on HOME");
        const uint8_t lv = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL]; ui_turn(1, 0); CHECK(PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == lv, "bass: the knob goes on setting the volume, of another preset");
        hold(0, 300);
    }
    printf("bass PLAY: ok\n");
    return 0;
}
/* every control on every screen: where it leads. Printed as a table (build/uisim_b DIR buttons) */
static const char *bs_name(void)
{
    static char b[64];
    static const char *const M[] = {"HOME", "PAGE", "EDIT", "TUNER", "SAVE", "MOVE", "MIDI", "LIST", "DIAG", "VOL-EDIT", "NAME", "ADD"};
    snprintf(b, sizeof b, "%s", M[ui_mode]);
    if (ui_mode == M_CHAIN) snprintf(b, sizeof b, "HOME:%s", ui_pvol == 1 ? "VOL" : ui_pvol == 2 ? "+" : bp_label((int)ui_blk));
    else if (ui_mode == M_BLOCK || ui_mode == M_EDIT) snprintf(b, sizeof b, "%s:%s/%s", M[ui_mode], bp_label((int)ui_blk), ui_item == 1u ? (PRESET.on[ui_blk] ? "ON" : "OFF") : ui_k_of(ui_item) < 0 ? "TYPE" : ui_pname(ui_k_of(ui_item)));
    else if (ui_mode == M_ADD) snprintf(b, sizeof b, "ADD:%s", bp_label(bp_add));
    size_t n = strlen(b); snprintf(b + n, sizeof b - n, " #%u", cur_preset + 1u);
    return b;
}
static void bs_go(int st)
{
    static const uint8_t ON[4] = {PX_B_COMP, PX_B_EQ, PX_B_AMP, PX_B_CAB};
    hold(0, 1000);
    if (ui_mode == M_TUNER) tuner_close();
    if (ui_mode == M_DIAG) diag_close();
    if (ui_mode == M_SAVE) save_close();
    if (ui_mode == M_NAME) { name_done(0); save_close(); }
    if (ui_mode == M_MIDI) midi_close();
    if (ui_mode == M_LIST) list_close();
    cur_preset = 4; load_preset(4); bp_slot = ~0u; ui_kept_slot = ~0u;
    for (int b = 0; b < PX_NBLK; b++) PRESET.on[b] = 0;
    for (int i = 0; i < 4; i++) PRESET.on[ON[i]] = 1;
    st_get(4, &ui_ref);
    ui_mode = M_CHAIN; ui_item = 0; ui_pvol = 0; ui_blk = PX_B_COMP; full();
    switch (st) {
    case 1: ui_pvol = 1; break;
    case 2: ui_pvol = 2; break;
    case 3: ui_pvol = 1; ui_mode = M_PVOL; break;
    case 4: ui_pvol = 2; ui_push(); break;
    case 5: ui_move_start(); break;
    case 6: ui_mode = M_BLOCK; ui_item = 0; break;
    case 7: ui_mode = M_BLOCK; ui_item = 1; break;
    case 8: ui_mode = M_BLOCK; ui_item = 2; break;
    case 9: ui_mode = M_EDIT; ui_item = 2; break;
    case 10: list_open(); break;
    case 11: save_open(); break;
    case 12: save_open(); name_open(); break;
    case 13: midi_open(); break;
    case 14: tuner_open(); break;
    case 15: diag_open(); break;
    }
    ui_render();
}
static int bass_buttons(void)
{
    static const char *const ST[16] = {"HOME, a pedal", "HOME, VOL", "HOME, +", "VOL being set", "ADD", "MOVE", "PAGE, type", "PAGE, ON", "PAGE, a knob", "EDIT", "LIST", "SAVE", "NAME", "MIDI", "TUNER", "DIAG"};
    static const char *const CT[17] = {"knob right", "knob left", "PUSH", "PUSH held", "PUSH twice", "HOME", "HOME held", "FX", "FX held", "MOD", "AMP", "CAB", "DLY", "REV", "foot R", "foot L", "both feet"};
    for (int s = 0; s < 16; s++) {
        printf("\n== %s\n", ST[s]);
        for (int c = 0; c < 17; c++) {
            bs_go(s);
            const px_preset_t p0 = PRESET;
            char from[64]; snprintf(from, sizeof from, "%s", bs_name());
            if (c < 2) ui_turn(c ? -1 : 1, 0);
            else if (c == 2) tap(UB_PUSH);
            else if (c == 3) hold(1u << UB_PUSH, 900);
            else if (c == 4) { tap(UB_PUSH); hold(0, 80); tap(UB_PUSH); }
            else if (c == 5) tap(UB_HOME);
            else if (c == 6) hold(1u << UB_HOME, 750);
            else if (c == 7) tap(UB_FX);
            else if (c == 8) hold(1u << UB_FX, 850);
            else if (c < 14) { static const uint8_t B[5] = {UB_MOD, UB_AMP, UB_CAB, UB_DLY, UB_REV}; tap(B[c - 9]); }
            else if (c == 14) tap(UB_FSUP);
            else if (c == 15) tap(UB_FSDN);
            else { hold(1u << UB_FSUP, 50); hold(1u << UB_FSUP | 1u << UB_FSDN, 50); }
            ui_render();
            printf("  %-11s -> %s%s\n", CT[c], bs_name(), cur_preset == 4 && memcmp(&p0, &PRESET, sizeof p0) ? "  (sound changed)" : "");
        }
    }
    return 0;
}
#endif
int main(int argc, char **argv)
{
#if PX_BASS
    if (bass_play(argc > 1 ? argv[1] : ".")) return 1;
    if (argc > 2 && !strcmp(argv[2], "buttons")) return bass_buttons();
    if (argc > 2) return 0;                             /* (the bass screens alone) */
#endif
    const char *d = argc > 1 ? argv[1] : ".";
    load_preset(9);
    cur_preset = 9;
    ui_blk = PX_B_AMP;
    full(); shot(d, "play");
    ui_knob(1, 0); ui_render(); shot(d, "play_knob_next_block");
    ui_knob(-1, 0); ui_push(); poison(); ui_render(); status(); shot(d, "edit_amp_model");
    ui_knob(1, 0); ui_knob(1, 0); ui_render(); shot(d, "edit_amp_gain_selected");
    ui_push(); for (int i = 0; i < 8; i++) ui_knob(1, 0); ui_render(); shot(d, "edit_amp_gain_editing");
    ui_push(); ui_home(); poison(); ui_render(); status(); shot(d, "play_edited");
    ui_enter_block(PX_B_DELAY); poison(); ui_render(); status(); shot(d, "edit_delay");
    ui_knob(1, 0); ui_render(); shot(d, "edit_delay_onoff_selected");
    ui_enter_block(PX_B_DELAY); ui_render(); shot(d, "edit_delay_off");
    ui_home(); ui_blk = PX_B_GATE; ui_mode = M_BLOCK; full(); shot(d, "edit_gate_preset_level");
    ui_home(); cur_preset = 13; load_preset(13); ui_blk = PX_B_REVERB; poison(); ui_render(); status(); shot(d, "play_smooth_lead");
    ui_move_start(); ui_knob(-1, 0); ui_render(); shot(d, "play_move");
    ui_move_cancel(); cur_preset = 23; load_preset(23); master_vol = 100; bat_mv = 3640; full(); ui_status("PEAK 97%", UI_ST_BYPASS); ui_render(); shot(d, "play_acoustic_bypass_vol100_bat12");
    bat_usb_mv = 5000; ui_render(); shot(d, "play_usb");
    bat_usb_mv = 0; bat_mv = 3920; master_vol = 80;
    save_open(); save_draw(); shot(d, "save");
    save_knob(1); save_draw(); shot(d, "save_other_slot");
    save_close(); ui_render(); status();
    tuner_open(); tuner_draw(110.5f); shot(d, "tuner_a_flat");
    {   /* v37: no battery reading: the icon shows an empty cell and "--" (it was hidden) */
        int m = bat_mv; bat_mv = 0; tuner_close(); poison(); ui_render(); status(); shot(d, "play_battery_unknown"); bat_mv = m;
        tuner_open(); tuner_draw(110.5f);
    }
    tuner_draw(110.0f); shot(d, "tuner_a_ok");
    tuner_close(); poison(); ui_render(); status(); shot(d, "play_after_tuner");
    px_midi_cfg_unpack(&mid_cfg, 0);
    midi_open(); midi_draw(); shot(d, "midi_defaults");
    midi_knob(1); midi_knob(1); midi_draw(); shot(d, "midi_channel_2");
    midi_push(); midi_knob(1); mid_usb_up = 1; mid_last[0] = PXM_CC; mid_last[1] = 25; mid_last[2] = 127; midi_draw(); shot(d, "midi_send_off_host_cc");
    midi_push(); midi_knob(1); mid_last[0] = PXM_PC; mid_last[1] = 11; midi_draw(); shot(d, "midi_clock_on_pc");
    mid_c1_off = 2; midi_draw(); shot(d, "midi_core2_off_late"); mid_c1_off = 0; midi_draw();   /* v41: the 2nd core retired */
    /* v42: the fourth row, USB AUDIO: the setting follows the row only when the page is left */
    midi_push(); midi_knob(1); midi_draw(); shot(d, "midi_usb_audio_on");
    if (px_ua_on) { printf("midi: USB AUDIO must not change while the page is open\n"); return 1; }
    midi_push(); poison(); uc.screen = -1; ui_invalidate(); ui_render(); status();
    if (midi_saved != 1 || ui_mode != M_CHAIN) { printf("midi: leaving the page after a change must save once and return to the chain\n"); return 1; }
    if (!px_ua_on) { printf("midi: leaving the page must set USB AUDIO as the row showed\n"); return 1; }
    midi_open(); midi_close();
    if (midi_saved != 1) { printf("midi: leaving without a change must not save\n"); return 1; }
    midi_open(); midi_push(); midi_push(); midi_push(); midi_knob(-1); midi_close();
    if (midi_saved != 2 || px_ua_on) { printf("midi: USB AUDIO off again must save once more\n"); return 1; }
    mid_cfg.chan = 16; midi_open(); midi_knob(1); midi_draw(); shot(d, "midi_channel_wraps_to_omni");
    if (mid_cfg.chan != 0) { printf("midi: channel 16 + 1 must wrap to omni\n"); return 1; }
    midi_knob(-1); if (mid_cfg.chan != 16) { printf("midi: omni - 1 must wrap to 16\n"); return 1; }
    return quick_wins(d) || overhaul(d);
}
