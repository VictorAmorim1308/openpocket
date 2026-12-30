/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket X — UI v4 (v36): a PLAY screen and an EDIT screen, like the big multi-effects (Helix / HX Stomp,
 * Boss GT / GX): the preset readable from a distance, the chain in colour, big clear settings. No flicker: nothing
 * is cleared, every element is a fixed box redrawn in one pixel stream, and only when it changed.
 *
 *  PLAY                                   EDIT (a block)
 *  +------------------------------+       +------------------------------+
 *  | VOL 80     EDITED     C1 42% |       |#AMP ######################ON#|  band in the block's colour
 *  | 07   JCM900                  |       | <         JCM900          >  |  model
 *  |      4x12 GREEN              |       | GAIN                     55  |
 *  |        BRIT CRUNCH           |       | ==========-----------------  |  up to 5 settings, bar + value
 *  | [GT][CMP][PIT][SFX][SYN][DRV]|       | BASS                     50  |
 *  | [AMP][CAB][EQ][MOD][DLY][REV]|       | ...                          |
 *  | AMP   JCM900             ON  |       |                              |
 *  | PUSH EDIT   FOOT: PRESETS    |       | PUSH EDIT   HOME BACK DSP 42%|
 *  +------------------------------+       +------------------------------+
 *
 * Controls (ui_buttons, ui_turn and ui_action below: the main loop and the simulator both use them):
 * KNOB = select / adjust; PUSH = open / edit / confirm; HOME = back to PLAY, on PLAY the preset list (v42), hold 0.7 s =
 * tuner, held on = diagnostics; FOOTSWITCHES = next / previous preset, both together = tuner (v42);
 * AMP CAB DLY REV MOD = that block's page (press again = on/off); FX = the next of DRV, SFX, SYN, PIT, CMP, GT, EQ in the
 * preset's chain order (v42). Hold PUSH = SAVE (into one of the 52 slots, in flash). Hold FX = MIDI.
 * MOVE the selected block: KNOB moves it along the chain, PUSH drops it, HOME puts it back. Bass (v46): HOME on PLAY with a
 * pedal selected (with VOL or + selected HOME is the preset list), and past either end of the board PUSH takes it off (v49); the guitar: a double click of PUSH on PLAY.
 * The preset LEVEL (v36) is the GT page's 3rd setting ("PRESET LVL").
 */
#pragma once

#if PX_BASS
static int mv_rm;                       /* v49: the grabbed pedal is held off the board, past an end (-1 left, +1 right): PUSH removes it */
#define UI_MV_RM mv_rm
#define UI_MV_CLR (mv_rm = 0)
#else
#define UI_MV_RM 0
#define UI_MV_CLR ((void)0)
#endif
static uint32_t ui_now, mv_t0;          /* the time of the last pass (ui_buttons); when the pedal was grabbed */
enum { M_CHAIN, M_BLOCK, M_EDIT, M_TUNER, M_SAVE, M_MOVE, M_MIDI, M_LIST, M_DIAG, M_PVOL, M_NAME, M_ADD };   /* M_ADD: choosing a pedal to put on the board (Bass) */   /* M_NAME: renaming (Bass) */   /* M_PVOL: the preset's volume, on PLAY (Bass) */
static uint32_t st_gen;                 /* bumped on each save: the "EDITED" reference reloads */
static void st_get(uint32_t k, px_preset_t *p);
static int st_save(uint32_t k, const px_preset_t *p);
static int st_reset(uint32_t k);
static int st_saved(uint32_t k);
static void save_draw(void);
static void name_draw(void);
static void midi_draw(void);
static void list_draw(void);
static uint32_t ui_mode = M_CHAIN, ui_blk = PX_B_AMP, ui_item = 0;
static int ui_pvol;                     /* OpenPocket Bass: on PLAY the knob is not on a pedal: 1 the preset's VOL, 2 the + after the last pedal, 3 the INPUT meter */
#define IN_LO (-18)                      /* v53: where the bass's peaks should land, INPUT included (dB below full scale): the green zone */
#define IN_HI (-6)
static int ui_sub;                      /* OpenPocket Bass: editing an AMP band: 0 its frequency, 1 its gain */
#define UI_PAGE (ui_mode == M_BLOCK || ui_mode == M_EDIT)   /* the block page has the focus */
#ifdef PX_BASS
#define PX_BASS_UI PX_BASS
#else
#define PX_BASS_UI 0
#endif

#define C_OFF  0x2124                  /* a block switched off */
#define C_LINE 0x2945                  /* thin lines, connectors */
#define C_CARD 0x18E3                  /* a selected row */
#define C_BAR  0x3186                  /* the empty part of a bar */
#include "ui_colors.h"                 /* BLK_COL: the blocks' colours (also the web editor's, px_editor.h) */

/* geometry (font heights: FT_SM 15, FT_MD 23, FT_NM 32, FT_XL 45 px) */
#define S_H      20u                   /* status bar */
#define P_NUM_Y  26u                   /* PLAY: preset number */
#define P_NAME_Y 76u                   /* PLAY: preset name */
#define T_Y0     122u                  /* PLAY: 1st row of tiles */
#define T_DY     30u
#define T_COLS   6
#define T_PITCH  39u
#define T_W      35u
#define T_H      24u
#define P_INFO_Y 186u                  /* PLAY: the selected block */
#define F_Y      222u                  /* footer (both screens) */
#define E_BAND   30u                   /* EDIT: block band */
#define E_TYPE_Y 36u                   /* EDIT: model row */
#define E_P0     70u                   /* EDIT: 1st setting */
#define E_ROW    30u
#define BAR_X    10u
#define BAR_W    220u
#define ST_X     164u                  /* the load figure's box: top right of PLAY, bottom right of a block page */
#define ST_W     72u                   /* (wide enough for "SAFE 999%", 70 px, and "PEAK 999%", 71 px) */
#define C_ALERT  0xB000                /* the overload banner: white text on it reads (contrast 7.1) */

static void num3(char *b, uint32_t v)  /* number without leading zeros */
{
    int i = 0;
    if (v >= 100u) b[i++] = (char)('0' + v / 100u);
    if (v >= 10u) b[i++] = (char)('0' + (v / 10u) % 10u);
    b[i++] = (char)('0' + v % 10u); b[i] = 0;
}
static uint16_t ui_dark(uint16_t c)    /* a colour at ~1/3: the "off" version of a block colour */
{
    return (uint16_t)((((c >> 11) & 31u) / 3u) << 11 | (((c >> 5) & 63u) / 3u) << 5 | ((c & 31u) / 3u));
}

/* what the load figure stands for: the overload banner (BYPASS), LOADING a NAM model (amber on the MODEL row, the amp name
 * greyed on PLAY), a late block (the figure in red), little headroom left (v42: the figure in amber) */
enum { UI_ST_NORM, UI_ST_LATE, UI_ST_BYPASS, UI_ST_LOADING, UI_ST_HIGH };
#define UI_LOAD_HIGH 80u               /* above this load the figure turns amber */

/* ---- cache of what is on screen ---- */
static struct {
    int full, screen;                  /* screen: 0 PLAY, 1 EDIT, -1 another page was drawn over it */
    uint32_t preset, vol; char name[14];
    int dirty, amp_t, cab_t, amp_on, cab_on, amp_m, cab_m;
    uint8_t tile_on[PX_NBLK], tile_sel[PX_NBLK], tile_blk[PX_NBLK], tile_mv[PX_NBLK];
    int info_b, info_t, info_on, info_m;
    int blk, type, np, item, mode, on;
    uint8_t val[PX_NPAR + 1];
    int hint, amp_ld, row_ld; uint32_t bnum;
    char status[12]; int status_kind;
} uc;
static void ui_invalidate(void) { uc.full = 1; }
/* OpenPocket Bass: a block of one type (AMP, CAB: px_type_fixed) has no model row: its first setting (the capture, the
 * IR) takes that place and item 0, the others follow as items 2..; the AMP has a 6th setting, LEVEL (PX_AMP_LVL_B) */
#define UI_MAXROW (PX_NPAR + 1)
static int ui_many(int b) { int n = 0; for (int t = 0; t < px_ntypes(b); t++) n += px_type_shown(b, t); return n > 1 && px_type_fixed(b) < 0; }   /* a type to choose */
static int ui_fixed(void) { return px_type_fixed((int)ui_blk) >= 0; }
static int ui_g7(void) { return PX_BASS_UI && ui_blk == PX_B_EQ && PX_EQ_IS7(PRESET.type[PX_B_EQ]); }   /* the EQ of seven bands: 8 settings, kept apart (px_g7_*) */
static int ui_np(void) { return ui_g7() ? PX_G7_N : px_nparams((int)ui_blk, PRESET.type[ui_blk]) + (!PX_BASS_UI ? 0 : ui_blk == PX_B_AMP ? 2 : ui_blk == PX_B_GATE ? -1 : 0); }   /* (Bass: the AMP's LEVEL and INPUT; not the GATE's PRESET LVL, PLAY's dial) */
static int ui_nitems(void) { return (ui_fixed() ? 1 : 2) + ui_np(); }   /* 0 = type, 1 = on/off, 2.. = parameters */
static int ui_k_of(uint32_t it) { return ui_fixed() ? (it == 0u ? 0 : it >= 2u ? (int)it - 1 : -1) : it >= 2u ? (int)it - 2 : -1; }
static int ui_it_of(int k) { return ui_fixed() ? (k == 0 ? 0 : k + 1) : k + 2; }
static uint32_t ui_row_y(int k) { return (ui_fixed() ? E_TYPE_Y - 2u : E_P0) + (uint32_t)k * E_ROW; }
static uint8_t *ui_pv(int k)
{
    static uint8_t mid;
    if (ui_g7()) { if (px_g7_get(&PRESET, k) == *px_g7_at(&PRESET, k)) return px_g7_at(&PRESET, k); mid = 50; return &mid; }
    return k > PX_NPAR ? &px_in_trim : k == PX_NPAR ? &PRESET.p[PX_AMP_LVL_B][PX_AMP_LVL_K] : &PRESET.p[ui_blk][k];
}
static const char *ui_pname(int k)
{
    static const char *const G7[PX_G7_N] = {"50 HZ", "120 HZ", "400 HZ", "500 HZ", "800 HZ", "4.5 KHZ", "10 KHZ", "LEVEL"};
    if (ui_g7()) return PRESET.type[PX_B_EQ] == PX_EQ_G7M && (k == 2 || k == 4) ? (k == 2 ? "250 HZ" : "1.5 KHZ") : G7[k];
    return k > PX_NPAR ? "INPUT" : k == PX_NPAR ? "LEVEL" : px_param_name((int)ui_blk, PRESET.type[ui_blk], k);
}
#if PX_BASS
/* v52: on a pedal's page MOD, DLY and REV are the three keys of what it does most: a press takes the setting and the knob
 * turns it at once; the same key again, the next of its settings. FX is ON / OFF there. A colour for each key: its label at the
 * foot of the screen, a dot by its knobs (and a dot of the same colour stuck by the button on the pedal) */
#define UK_MAX 3
static const uint16_t UK_COL[3] = {0x3E5F, 0xFEE5, 0xFAD9};           /* MOD blue, DLY yellow, REV pink */
static const int8_t *uk_map(void)      /* settings by key: [key][up to UK_MAX], -1: none */
{
    static const int8_t AMP[9] = {2, 6, -1, 3, 1, -1, 4, 5, -1}, PEQ[9] = {0, -1, -1, 2, 1, 3, 4, -1, -1}, G7[9] = {0, 1, -1, 2, 3, 4, 5, 6, 7},
        CMP[9] = {0, 3, -1, 1, 4, -1, 2, -1, -1}, CAB[9] = {1, -1, -1, 2, -1, -1, 3, 4, -1}, ANY[9] = {0, 3, -1, 1, 4, -1, 2, 5, -1};
    static int8_t m[9];
    const int b = (int)ui_blk, t = PRESET.type[b];
    const int8_t *s = b == PX_B_AMP ? AMP : b == PX_B_EQ && ui_g7() ? G7 : b == PX_B_EQ && (t == PX_EQ_BASS || t == PX_EQ_PARAM) ? PEQ
                    : b == PX_B_COMP ? CMP : b == PX_B_CAB && t == PX_CAB_IR ? CAB : ANY;
    for (int i = 0; i < 9; i++) m[i] = s[i] < ui_np() ? s[i] : -1;
    return m;
}
static int uk_of(int k) { const int8_t *m = uk_map(); for (int i = 0; i < 9; i++) if (k >= 0 && m[i] == k) return i / 3; return -1; }   /* a setting's key */
static int uk_at(int c)                /* what key c holds: the setting the knob is on if it is one of its, else its first (-1: none) */
{
    const int k = ui_k_of(ui_item);
    return k >= 0 && uk_of(k) == c ? k : uk_map()[3 * c];
}
#endif
static int ui_amp_band(void) { return -1; }   /* (a test build moved the AMP's band frequencies here: they are fixed now) */
static const char *ui_block_name(int b) { return PX_BASS_UI && b == PX_B_PITCH ? "OCTAVE" : b == PX_B_SYN ? "SYNTH" : px_block_name(b); }   /* (the documents' name) */

/* v42: a setting that picks from a list (NAM MODEL, USER IR) steps one item a detent, skips the empty slots and shows its
 * place in the list. The stored value stays 0..100 (px_nam_knob, px_ir_knob): presets do not change. */
static int ui_list_n(int b, int t, int k)              /* the list's length, 0: not a list */
{
    if (k != 0) return 0;
    return b == PX_B_AMP && t == PX_AMP_NAM ? PX_NAM_N : b == PX_B_CAB && t == PX_CAB_IR ? PX_IR_N : 0;
}
static int ui_list_of(int b, int v) { return b == PX_B_AMP ? px_nam_model(v) : px_ir_slot(v); }
static int ui_list_val(int b, int i) { return b == PX_B_AMP ? px_nam_knob(i) : px_ir_knob(i); }
static int ui_list_name(int b, int i, char *nm12) { return b == PX_B_AMP ? px_nam_name(i, nm12) : px_ir_name(i, nm12); }
static int ui_list_place(int b, int n, int cur, int *count)   /* cur's place among the filled items (1..), 0: an empty one */
{
    char nm[12];
    int at = 0;
    *count = 0;
    for (int i = 0; i < n; i++) if (ui_list_name(b, i, nm)) { ++*count; if (i == cur) at = *count; }
    return at;
}
static void ui_order_fix(void) { if (!px_order_valid(PRESET.order)) px_order_default(PRESET.order); }
static int ui_pos_of(uint32_t b) { for (int i = 0; i < PX_NBLK; i++) if (PRESET.order[i] == b) return i; return 0; }
/* OpenPocket Bass: the blocks shown (px_block_used), in the preset's order: how many, into v */
static int ui_vis(uint8_t *v) { int n = 0; for (int i = 0; i < PX_NBLK; i++) if (px_block_used(PRESET.order[i])) v[n++] = PRESET.order[i]; return n; }
static int ui_vpos_of(const uint8_t *v, int n, uint32_t b) { for (int i = 0; i < n; i++) if (v[i] == b) return i; return 0; }

static int bat_percent(int mv)         /* a Li-ion cell at rest: 4.15 V full, 3.30 V empty */
{
    static const int16_t V[12] = {3300, 3500, 3630, 3690, 3720, 3750, 3790, 3840, 3900, 3970, 4050, 4150};
    static const int8_t P[12] = {0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
    if (mv <= V[0]) return 0;
    for (int i = 1; i < 12; i++) if (mv < V[i]) return P[i - 1] + (P[i] - P[i - 1]) * (mv - V[i - 1]) / (V[i] - V[i - 1]);
    return 100;
}
/* battery, top centre of PLAY: a cell icon + "78%" (green / amber / red), "USB" when the 5 V supply is there, an empty cell and
 * "--" while there is no reading (v37: shown, not hidden: the raw readings are on the tuner page, bat_raw) */
static void draw_battery(int force)
{
    static int last = -100;
    int usb = bat_usb_mv > 4300, pct = bat_pct >= 0 ? bat_pct : bat_mv ? bat_percent(bat_mv) : -1, key = usb ? 1000 + (pct < 0 ? 0 : pct) : pct;
    if (!force && key == last) return;
    last = key;
    const uint32_t x = 84u, y = 4u;                    /* icon 22 x 12 + tip, then the text */
    uint16_t c = usb ? GRN : pct <= 15 ? RED : pct <= 30 ? YEL : GRN;
    lcd_rect(x, 0, 74, y, UI_PANEL); lcd_rect(x, y + 12u, 74, S_H - y - 12u, UI_PANEL);
    lcd_rect(x, y, 22, 1, UI_TXT); lcd_rect(x, y + 11u, 22, 1, UI_TXT);
    lcd_rect(x, y + 1u, 1, 10, UI_TXT); lcd_rect(x + 21u, y + 1u, 1, 10, UI_TXT);
    lcd_rect(x + 22u, y + 3u, 2, 6, UI_TXT); lcd_rect(x + 22u, y, 2, 3, UI_PANEL); lcd_rect(x + 22u, y + 9u, 2, 3, UI_PANEL);
    uint32_t f = pct < 0 ? (usb ? 18u : 0u) : (uint32_t)pct * 18u / 100u;
    if (f) lcd_rect(x + 2u, y + 2u, f, 8, c);
    if (f < 18u) lcd_rect(x + 2u + f, y + 2u, 18u - f, 8, UI_PANEL);
    lcd_rect(x + 1u, y + 1u, 1, 10, UI_PANEL); lcd_rect(x + 20u, y + 1u, 1, 10, UI_PANEL);
    lcd_rect(x + 2u, y + 1u, 18, 1, UI_PANEL); lcd_rect(x + 2u, y + 10u, 18, 1, UI_PANEL);
    char b[8] = "USB";
    if (!usb && pct < 0) { b[0] = '-'; b[1] = '-'; b[2] = 0; }
    else if (!usb) { num3(b, (uint32_t)pct); int i = 0; while (b[i]) i++; b[i] = '%'; b[i + 1] = 0; }
    lcd_rect(x + 24u, y, 4, 12, UI_PANEL);
    ft_box(x + 28u, 3, 46, b, &FT_SM, usb ? GRN : pct < 0 ? UI_DIM : (pct <= 15 ? RED : UI_TXT), UI_PANEL, 0);
}

/* ---- status bar / footer, shared ---- */
static px_preset_t ui_ref;             /* what the current slot holds */
static int ui_dirty(void)              /* the preset differs from what its slot holds (hold PUSH to save) */
{
    static uint32_t ref_slot = ~0u, ref_gen = ~0u;
    if (ref_slot != cur_preset || ref_gen != st_gen) { st_get(cur_preset, &ui_ref); ref_slot = cur_preset; ref_gen = st_gen; }
    return memcmp(&ui_ref, &PRESET, sizeof ui_ref) != 0;
}
static void draw_status(int force)
{
    if (uc.screen != 0) return;        /* (EDIT: its band takes the top) */
    if (uc.status_kind == UI_ST_BYPASS) {                /* overload: the whole bar is the banner */
        if (force) { lcd_rect(0, 0, 240, 3, C_ALERT); ft_box(0, 3, 240, "OVERLOAD: SOUND BYPASSED", &FT_SM, WHT, C_ALERT, 1); lcd_rect(0, 18, 240, S_H - 18u, C_ALERT); }
        return;
    }
    if (force || uc.vol != master_vol) {
#if PX_BASS
        char b[12] = "MASTER "; num3(b + 7, master_vol);  /* (the panel's name for that knob: VOL is the preset's) */
        ft_box(0, 3, 84, b, &FT_SM, UI_DIM, UI_PANEL, 1);     /* (v36: 66 px; v35's 48 px cut "VOL 100" to "VOL 10") */
#else
        char b[10] = "VOL "; num3(b + 4, master_vol);
        ft_box(0, 3, 66, b, &FT_SM, UI_DIM, UI_PANEL, 1);     /* (v36: 66 px; v35's 48 px cut "VOL 100" to "VOL 10") */
#endif
        uc.vol = master_vol;
    }
    if (!PX_BASS_UI) lcd_rect(66, 0, 18, S_H, UI_PANEL);
    lcd_rect(158, 0, ST_X - 158u, S_H, UI_PANEL);
    draw_battery(force);
}
/* the DSP load, from the main loop: "DSP 42%", "DSP 88%!" (a block ran late), "SAFE 42%", "PEAK 150%" (bypassed). v42: which
 * cores ran is on the diagnostics page (ui_dg). Every text fits ST_W (tests/uisim.c checks the worst ones). */
static struct {                        /* the main loop's last DSP figures, for the diagnostics page */
    uint32_t load, peak, cl[2];        /* the load (the peak while bypassed), the peak since the preset, each core's (layer split) */
    uint8_t cores, split, guard, late, bypass;   /* cores: 0 C0, 1 C1, 2 both ("2C"); guard: the safety bypass's limit, % */
    uint32_t hz;                       /* v48: the audio rate found at the start */
    uint32_t c1why, c1pc, c1rets, c1emu, c1stk;   /* v51: why the second core stopped (FM1_CPU1_*, 0: it runs), where, its stack's use */
    uint32_t crash, cpc, crets, cvec;  /* v50: the last crash since the pedal was last without power (0: none): page 2 */
} ui_dg = {.guard = 85};
static void ui_load_text(char *c, uint32_t l, int safe, int bypass, int late)
{
    if (l > 999u) l = 999u;
    c[0] = 0;
    b_str(c, safe ? "SAFE " : bypass ? "PEAK " : "DSP ");
    b_num(c, l); b_str(c, "%");
    if (!safe && !bypass && late) b_str(c, "!");
}
static int ui_load_kind(uint32_t l, int safe, int bypass, int late, int loading)
{
    return loading ? UI_ST_LOADING : bypass ? UI_ST_BYPASS : late ? UI_ST_LATE : !safe && l > UI_LOAD_HIGH ? UI_ST_HIGH : UI_ST_NORM;
}
static void ui_status(const char *s, int kind)
{
    if (ui_mode == M_TUNER || ui_mode == M_SAVE || ui_mode == M_MIDI || ui_mode == M_LIST || ui_mode == M_DIAG || ui_mode == M_NAME) return;
    int same = uc.status_kind == kind;
    for (int i = 0; i < 12; i++) { if (uc.status[i] != s[i]) same = 0; if (!s[i]) break; }
    if (same && !uc.full) return;
    int was = uc.status_kind;
    for (int i = 0; i < 12; i++) { uc.status[i] = s[i]; if (!s[i]) break; }
    uc.status[11] = 0;
    uc.status_kind = kind;
    if ((was == UI_ST_BYPASS) != (kind == UI_ST_BYPASS)) { uc.full = 1; return; }   /* the banner comes or goes: redraw the page */
    if (kind == UI_ST_BYPASS) { uc.hint = -1; return; }                              /* (on PLAY the footer shows the peak; a block page's red footer has the instruction alone) */
    if (PX_BASS_UI && uc.screen) return;                  /* (a pedal's page: the pedal alone) */
    int ld = kind == UI_ST_LOADING && uc.screen == 0;     /* on a block page the MODEL row says it instead */
    ft_box(ST_X, uc.screen ? F_Y + 3u : 3u, ST_W, ld ? "LOADING" : s, &FT_SM, kind == UI_ST_LATE ? RED : ld || kind == UI_ST_HIGH ? UI_ACC : UI_DIM, UI_PANEL, 2);
}
#if PX_BASS
static void uk_name(int k, char *o)    /* a key's setting, short: "LOW", "MID FREQ", "THRESH" */
{
    static const char *const PEQ[5] = {"LOW", "MID FREQ", "MID GAIN", "MID Q", "HIGH"}, *const CMP[5] = {"THRESH", "RATIO", "ATTACK", "RELEASE", "LEVEL"};
    const int b = (int)ui_blk, t = PRESET.type[b];
    const char *n = b == PX_B_AMP && k >= 2 && k <= 4 ? (k == 2 ? "LOW" : k == 3 ? "MID" : "HIGH")
                  : b == PX_B_EQ && (t == PX_EQ_BASS || t == PX_EQ_PARAM) && k < 5 ? PEQ[k] : b == PX_B_COMP && k < 5 ? CMP[k] : ui_pname(k);
    int i = 0;
    for (; n[i] && i < 10; i++) o[i] = n[i];
    o[i] = 0;
}
#endif
#if PX_BASS
/* v54: the bass's PLAY has a footer only when there is something to do that the screen does not show already */
static int bp_hint(void) { return uc.status_kind == UI_ST_BYPASS || ui_mode == M_PVOL || ui_mode == M_ADD || ui_mode == M_MOVE || (ui_mode == M_CHAIN && uc.dirty > 0); }
#endif
static void draw_hint(int force)
{
    int h = (int)ui_mode, alert = uc.status_kind == UI_ST_BYPASS;
    int save = !alert && h == M_CHAIN && uc.dirty;       /* EDITED shows on PLAY: the footer names SAVE */
    int key = h | alert << 4 | save << 5 | (ui_amp_band() >= 0) << 6 | ui_sub << 7 | ui_pvol << 8 | (ui_item == 1u) << 10 | (UI_MV_RM != 0) << 11;
#if PX_BASS
    if (UI_PAGE && !alert) {
        key = 1 << 12;
        for (int c = 0; c < 3; c++) key = key * 31 + uk_at(c) + 2;
        key = key * 5 + uk_of(ui_k_of(ui_item)) + ((int)ui_blk + 16 * (int)PRESET.type[ui_blk]) * 3000000;
    }
#endif
    if (!force && uc.hint == key) return;
    uc.hint = key;
    if (alert) {                                         /* overload: what to do (a block page's whole footer turns red) */
        char t[40]; t[0] = 0;
        b_str(t, uc.screen ? "OVERLOAD: TURN A BLOCK OFF" : "TURN A BLOCK OFF  ");
        if (!uc.screen) b_str(t, uc.status);
        if (uc.screen) lcd_rect(0, F_Y, 240, 3, C_ALERT);
        ft_box(0, F_Y + 3u, 240, t, &FT_SM, WHT, uc.screen ? C_ALERT : UI_PANEL, 1);
        return;
    }
#if PX_BASS
    if (UI_PAGE) {                                       /* v52: the three keys' settings, each on its colour; the one in hand full */
        const int cur = uk_of(ui_k_of(ui_item));
        lcd_rect(0, F_Y, 240, 1, UI_PANEL);
        for (int c = 0; c < 3; c++) {
            const int k = uk_at(c), in = c == cur;
            const uint16_t bg = k < 0 ? UI_PANEL : in ? UK_COL[c] : ft_mix(UK_COL[c], BLK, 5), fg = in ? BLK : UK_COL[c];
            char t[16]; t[0] = 0;
            if (k >= 0) uk_name(k, t);
            const uint32_t x = (uint32_t)c * 80u;
            lcd_rect(x, F_Y + 1u, 1, 17, UI_PANEL); lcd_rect(x + 79u, F_Y + 1u, 1, 17, UI_PANEL);
            lcd_rect(x + 1u, F_Y + 1u, 78, 1, bg); lcd_rect(x + 1u, F_Y + 17u, 78, 1, bg);
            ft_box(x + 1u, F_Y + 2u, 78, t, &FT_SM, fg, bg, 1);
        }
        return;
    }
#endif
#if PX_BASS
    if (save) { ft_box(0, F_Y + 3u, 240, "EDITED   HOLD PARAM: SAVE", &FT_SM, UI_ACC, UI_BG, 1); return; }
#endif
    if (save) {
        ft_box(0, F_Y + 3u, 116, ui_pvol == 2 ? "PUSH: ADD" : ui_pvol ? "PUSH: ADJUST" : "PUSH: EDIT", &FT_SM, UI_DIM, UI_PANEL, 2);
        ft_box(116, F_Y + 3u, 124, "  HOLD: SAVE", &FT_SM, UI_ACC, UI_PANEL, 0);
        return;
    }
#if PX_BASS
    if (h == M_CHAIN) return;                            /* (nothing to say: bp_line has the room) */
#endif
    const char *t = h == M_EDIT && ui_amp_band() >= 0 ? (ui_sub ? "KNOB: GAIN  PUSH: OK" : "KNOB: FREQ  PUSH: GAIN")
                  : h == M_PVOL ? (ui_pvol == 3 ? "PLAY HARD: PEAKS IN THE GREEN" : "KNOB: PRESET VOL   PUSH: OK")
                  : h == M_ADD ? "PUSH: ADD    HOME: BACK"
                  : h == M_MOVE && UI_MV_RM ? "PUSH: REMOVE    HOME: UNDO"
                  : h == M_MOVE ? "KNOB: MOVE    PUSH: DROP"
                  : h == M_EDIT ? "KNOB: VALUE   PUSH: OK"
                  : h == M_BLOCK && PX_BASS_UI ? (ui_item == 1u ? "PUSH: ON / OFF    HOME: BACK" : "PUSH: EDIT    HOME: BACK")
                  : h == M_BLOCK ? "KNOB: SELECT  PUSH: EDIT"
                  : ui_pvol == 2 ? "PUSH: ADD    HOME: PRESETS"
                  : ui_pvol ? "PUSH: ADJUST    HOME: PRESETS"
                  : PX_BASS_UI ? "PUSH: EDIT    HOME: MOVE" : "KNOB: BLOCK  PUSH: EDIT  HOME: LIST";
    const int left = uc.screen && !PX_BASS_UI;
    ft_box(0, F_Y + 3u, left ? ST_X - 2u : 240u, t, &FT_SM, UI_DIM, PX_BASS_UI && !uc.screen ? UI_BG : UI_PANEL, left ? 0 : 1);
}

/* ===================================================== PLAY ======== */
static void draw_play_top(int force)
{
    if (force || uc.preset != cur_preset) {
        char b[4]; uint32_t n = cur_preset + 1u;
        b[0] = (char)('0' + n / 10u); b[1] = (char)('0' + n % 10u); b[2] = 0;
        ft_box(6, P_NUM_Y, 84, b, &FT_XL, UI_ACC, UI_BG, 0);
        uc.preset = cur_preset;
    }
    int at = PRESET.type[PX_B_AMP], ct = PRESET.type[PX_B_CAB], ao = PRESET.on[PX_B_AMP], co = PRESET.on[PX_B_CAB];
    int am = at == PX_AMP_NAM ? px_nam_model(PRESET.p[PX_B_AMP][0]) : -1;   /* v37: a NAM amp shows its model */
    int ald = uc.status_kind == UI_ST_LOADING && at == PX_AMP_NAM;   /* a NAM model loads: the name greys until it plays */
    if (force || at != uc.amp_t || ao != uc.amp_on || am != uc.amp_m || ald != uc.amp_ld) {
        char nm[12];
        const char *an = px_type_name(PX_B_AMP, at);
        if (am >= 0) { px_nam_name(am, nm); an = nm; }
        ft_box(94, P_NUM_Y + 4u, 142, ao ? an : "NO AMP", &FT_MD, ao && !ald ? BLK_COL[PX_B_AMP] : UI_DIM, UI_BG, 0);
        uc.amp_t = at; uc.amp_on = ao; uc.amp_m = am; uc.amp_ld = ald;
    }
    int cm = ct == PX_CAB_IR ? px_ir_slot(PRESET.p[PX_B_CAB][0]) : -1;   /* v38: a user IR shows its name */
    if (force || ct != uc.cab_t || co != uc.cab_on || cm != uc.cab_m) {
        char nm[12];
        const char *cn = px_type_name(PX_B_CAB, ct);
        if (cm >= 0) { px_ir_name(cm, nm); cn = nm; }
        ft_box(94, P_NUM_Y + 29u, 88, co ? cn : "NO CAB", &FT_SM, UI_DIM, UI_BG, 0);
        uc.cab_t = ct; uc.cab_on = co; uc.cab_m = cm;
    }
    int d = ui_dirty();                                /* EDITED: the sound differs from its saved slot */
    if (force || d != uc.dirty) { ft_box(182, P_NUM_Y + 29u, 54, d ? "EDITED" : "", &FT_SM, UI_ACC, UI_BG, 2); uc.dirty = d; }
    int nchg = force;
    for (int i = 0; i < 14; i++) if (uc.name[i] != PRESET.name[i]) nchg = 1;
    if (nchg) {
        ft_box(0, P_NAME_Y, 240, PRESET.name, &FT_NM, UI_TXT, UI_BG, 1);
        for (int i = 0; i < 14; i++) uc.name[i] = PRESET.name[i];
    }
}
/* ---- chain tiles: position i shows block PRESET.order[i] ---- */
static uint32_t tile_x(int i) { return 4u + (uint32_t)(i % T_COLS) * T_PITCH; }
static uint32_t tile_y(int i) { return T_Y0 + (uint32_t)(i / T_COLS) * T_DY; }
static void draw_tile(int i, int b)
{
    uint32_t x = tile_x(i), y = tile_y(i);
    int on = PRESET.on[b] != 0, sel = (b == (int)ui_blk), mv = sel && ui_mode == M_MOVE;
    uint16_t bg = mv ? UI_ACC : (on ? BLK_COL[b] : C_OFF), fg = (on || mv) ? BLK : ft_mix(BLK_COL[b], C_OFF, 11);   /* (an off label: the block's colour at 11/15, contrast 2.6 to 7.2) */
    ui_rbox(x - 2u, y - 2u, T_W + 4u, T_H + 4u, 5, sel ? WHT : UI_BG, UI_BG);   /* selection ring (or nothing) */
    ui_rbox(x, y, T_W, T_H, 4, bg, sel ? WHT : UI_BG);
    ft_box(x + 2u, y + 5u, T_W - 4u, px_block_label(b), &FT_SM, fg, bg, 1);
    uc.tile_on[i] = (uint8_t)on; uc.tile_sel[i] = (uint8_t)sel; uc.tile_blk[i] = (uint8_t)b; uc.tile_mv[i] = (uint8_t)mv;
}
static void draw_tiles(int force)
{
    uint8_t v[PX_NBLK];
    ui_order_fix();
    const int n = ui_vis(v);
    for (int i = 0; i < PX_NBLK; i++) {
        if (i >= n) {                                  /* (OpenPocket Bass: fewer blocks, the rest of the grid empty) */
            if (force || uc.tile_blk[i] != 0xFFu) { ui_rbox(tile_x(i) - 2u, tile_y(i) - 2u, T_W + 4u, T_H + 4u, 5, UI_BG, UI_BG); uc.tile_blk[i] = 0xFFu; }
            continue;
        }
        int b = v[i], on = PRESET.on[b] != 0, sel = (b == (int)ui_blk), mv = sel && ui_mode == M_MOVE;
        if (force || uc.tile_blk[i] != b || uc.tile_on[i] != on || uc.tile_sel[i] != sel || uc.tile_mv[i] != mv) draw_tile(i, b);
    }
}
static void draw_info(int force)       /* the selected block: label, model (v42: a NAM amp's model, a user IR's name), on/off */
{
    int b = (int)ui_blk, t = PRESET.type[b], on = PRESET.on[b] != 0;
    int m = ui_list_n(b, t, 0) ? ui_list_of(b, PRESET.p[b][0]) : -1;
    if (!force && uc.info_b == b && uc.info_t == t && uc.info_on == on && uc.info_m == m) return;
    char nm[12];
    const char *tn = px_type_name(b, t);
    if (m >= 0) { ui_list_name(b, m, nm); tn = nm; }
    ft_box(0, P_INFO_Y, 8, "", &FT_MD, UI_TXT, UI_BG, 0);
    ft_box(8, P_INFO_Y, 54, px_block_label(b), &FT_MD, BLK_COL[b], UI_BG, 0);
    ft_box(62, P_INFO_Y, 132, tn, &FT_MD, on ? UI_TXT : UI_DIM, UI_BG, 0);
    lcd_rect(194, P_INFO_Y, 40, 4, UI_BG); lcd_rect(194, P_INFO_Y + 19u, 40, 4, UI_BG);
    ft_box(194, P_INFO_Y + 4u, 40, on ? "ON" : "OFF", &FT_SM, on ? BLK_COL[b] : UI_DIM, UI_BG, 2);
    lcd_rect(234, P_INFO_Y, 6, 23, UI_BG);
    uc.info_b = b; uc.info_t = t; uc.info_on = on; uc.info_m = m;
}

#if PX_BASS
/* ---- OpenPocket Bass: a knob, as on a real pedal: the cap with its pointer, around it an arc open at the bottom, filled
 * clockwise from its start, or from 12 o'clock for a setting that is 0 in the middle (mid). One stream of n x n pixels,
 * smoothed at the edges: no flicker. The one the PARA knob is on tells it inside: its pointer and figure amber; while it is
 * being set its whole cap is amber. (The side of the pointer a pixel is on tells its angle: no arctangent.) ---- */
static uint32_t ui_dial_h;            /* rows of the next dial to draw (0: all): its foot is empty, where the arc is open */
static void ui_dial(uint32_t x0, uint32_t y0, uint32_t n, int v, int mid, uint16_t fill, uint16_t rest, uint16_t cap, uint16_t bg, uint16_t ptr)
{
    const float a = (225.0f - 2.7f * (float)v) * 0.0174532925f, ux = cosf(a), uy = -sinf(a);   /* the pointer (screen: y down) */
    const float R = (float)n * 0.5f, body = R * 0.66f, ra = R - 4.5f, hw = n >= 50u ? 3.0f : 2.5f, p0 = n >= 50u ? body - 5.5f : body - 9.0f;
    /* v52: the square root only at the edges: a page's six knobs took it at 20,000 pixels, a wait to be seen with a capture on
     * (the audio leaves the screen a third of the CPU). Squares of: the cap's flat part and its edge, the arc's two edges */
    const float c0 = (body - 0.5f) * (body - 0.5f), c1 = (body + 0.5f) * (body + 0.5f), a0 = (ra - hw) * (ra - hw), a1 = (ra + hw) * (ra + hw);
    const uint32_t nh = ui_dial_h ? ui_dial_h : n;
    ui_dial_h = 0;
    lcd_win(x0, y0, n, nh);
    for (uint32_t j = 0; j < nh; j++) for (uint32_t i = 0; i < n; i++) {
        const float x = (float)i + 0.5f - R, y = (float)j + 0.5f - R, rr = x * x + y * y;
        if (rr >= a1 || (rr >= c1 && rr <= a0)) { lcd_px(bg); continue; }
        if (rr < c0) {                                     /* the cap's flat part: its colour, but at the pointer */
            const float al = x * ux + y * uy;
            float ac = x * uy - y * ux;
            if (ac < 0.0f) ac = -ac;
            lcd_px(!(al > p0 && ac < 2.0f) ? cap : ac < 1.0f ? ptr : ft_mix(ptr, cap, (uint32_t)((2.0f - ac) * 16.0f)));
            continue;
        }
        const float r = sqrtf(rr), in = r - body, d = r - ra, ad = d < 0.0f ? -d : d;
        const int before = x * uy - y * ux > 0.0f;       /* on the side before the pointer */
        uint16_t c = bg;
        if (in < 0.5f) {                                  /* the cap, its pointer */
            const float al = x * ux + y * uy; float ac = x * uy - y * ux;
            c = in < -0.5f ? cap : ft_mix(cap, bg, (uint32_t)((0.5f - in) * 16.0f));
            if (ac < 0.0f) ac = -ac;
            if (al > p0 && al < body - 0.5f && ac < 2.0f) c = ac < 1.0f ? ptr : ft_mix(ptr, c, (uint32_t)((2.0f - ac) * 16.0f));
        } else if (ad < hw && !(y > 0.0f && y > (x < 0.0f ? -x : x))) {   /* the arc: not in the quarter at the bottom */
            const int first = y + x < 0.0f;               /* less than half a turn after the start (bottom left) */
            const int on = mid ? (v > 50 ? x > 0.0f && before : v < 50 && x < 0.0f && !before)
                               : v > 0 && (v > 66 ? first || before : first && before);
            const uint16_t arc = on ? fill : rest;
            c = ad < hw - 1.0f ? arc : ft_mix(arc, bg, (uint32_t)((hw - ad) * 16.0f));
        }
        lcd_px(c);
    }
    lcd_end();
}
/* ---- OpenPocket Bass PLAY: a pedalboard. The preset at the top; the board: the pedals in use, in the preset's order on
 * one cable, each drawn as its gear (stompbox, EQ, amp head, cabinet) at a size that never changes, then a + while there
 * is a pedal left to add; under it one line: the name of what the knob is on, its model. The settings are on the pedal's
 * own page (PUSH). Turning the knob moves the ring and changes that line, nothing else: the board keeps still. A pedal
 * switched off stays on the board, dark, until another preset loads (bp_keep). The preset's volume is a dial, 0..100 as
 * on the stock firmware (50: 0 dB). Each part is redrawn only when what it shows changed.
 *  +------------------------------+
 *  | MASTER 80   [=] 72%   DSP 42%|
 *  | 07  EDITED             ( 50 )|
 *  | SVT CLASSIC              VOL |
 *  |                              |
 *  |--[o]--[C]--[ooooo]--[OO]--(+)|
 *  | COMP                   STUDIO|
 *  | IN ==========-------------   |
 *  +------------------------------+ */
#define BP_SY   131u                   /* the board: the pedals' top, their height (their rings 2 px outside) */
#define BP_SH   64u
#define BP_GAP  4u
#define BP_LY   (bp_hint() ? 199u : 208u)   /* the line under it: higher while the footer has something to say */
#define BP_TX   94u                    /* the name, beside the number: one or two lines in 144 x 60 */
#define BP_TY   32u
#define BP_TW   144u
#define BP_TH   60u
#define BP_RY   98u                    /* the row of the input meter and the preset's volume, 20 px high */
#define BP_MX   26u
#define BP_MW   90u
#define BP_VX   152u
#define BP_VW   56u
#define BP_PLUS 0xFFu
typedef struct { uint8_t x, y, w, h; } bp_rect;
static bp_rect bp_at[7];               /* where each shown pedal, and the +, stands */
static uint32_t bp_key[7];             /* what each shows (0: not drawn) */
static uint32_t bp_pkey;               /* what the line shows (0: not drawn) */
static uint32_t bp_keep, bp_was, bp_slot = ~0u;   /* bits: off but on the board; on at the last look; the preset they are of */
static uint8_t bp_add;                 /* M_ADD: the pedal offered */
static uint32_t bp_set;                /* which pedals are shown (0: none drawn yet) */
static int bp_meter = -1;
static void ui_hz_text(char *b, int off);
static const char *bp_label(int b)
{
    return b == PX_B_GATE ? "GATE" : b == PX_B_PITCH ? "OCTAVE" : b == PX_B_COMP ? "COMP" : b == PX_B_EQ ? "EQ"
         : b == PX_B_AMP ? "AMP" : b == PX_B_CAB ? "CAB" : px_block_label(b);
}
static void bp_model(int b, char *nm12)
{
    int t = PRESET.type[b], m = ui_list_n(b, t, 0) ? ui_list_of(b, PRESET.p[b][0]) : -1;
    const char *tn = px_type_name(b, t);
    if (m >= 0 && ui_list_name(b, m, nm12)) return;
    if (m >= 0) tn = b == PX_B_AMP ? "EMPTY" : "NO IR";
    if (b == PX_B_GATE) tn = "NOISE";                  /* ("NOISE GATE" is cut at the pedal's width) */
    int i = 0;
    for (; i < 11 && tn[i]; i++) nm12[i] = tn[i];
    nm12[i] = 0;
}
static int bp_vis(uint8_t *v)          /* the board: the pedals in use, in the preset's order: how many, into v */
{
    uint32_t on = 0;
    int n = 0;
    for (int b = 0; b < PX_NBLK; b++) if (px_block_used(b) && PRESET.on[b]) on |= 1u << b;
    if (bp_slot != cur_preset) { bp_slot = cur_preset; bp_keep = 0; }
    else bp_keep |= bp_was & ~on;
    bp_was = on;
    for (int i = 0; i < PX_NBLK; i++) if ((on | bp_keep) >> PRESET.order[i] & 1u) v[n++] = PRESET.order[i];
    return n;
}
static int bp_free(uint8_t *f)         /* the pedals not on the board: how many, into f */
{
    int n = 0;
    for (int i = 0; i < PX_NBLK; i++) {
        const int b = PRESET.order[i];
        if (px_block_used(b) && !((bp_was | bp_keep) >> b & 1u)) f[n++] = (uint8_t)b;
    }
    return n;
}
static void bp_focus(const uint8_t *v, int n)   /* the knob is on something the board shows */
{
    if (ui_mode != M_CHAIN) return;
    if (!ui_pvol) {
        const int at = ui_pos_of(ui_blk);
        for (int i = 0; i < n; i++) if (v[i] == ui_blk) return;
        for (int i = 0; i < n; i++) if (ui_pos_of(v[i]) > at) { ui_blk = v[i]; return; }
        if (n) ui_blk = v[n - 1]; else ui_pvol = 2;
    } else if (ui_pvol == 2) {
        uint8_t f[PX_NBLK];
        if (!bp_free(f)) { ui_pvol = 0; if (n) ui_blk = v[n - 1]; }
    }
}
static uint32_t bp_w(uint32_t b) { return b == PX_B_AMP ? 50u : b == PX_B_CAB ? 40u : b == PX_B_EQ ? 34u : 30u; }
static void bp_layout(const uint8_t *v, int n)   /* a few pedals are drawn as wide as they are tall, all six (234 px) narrower */
{
    uint32_t w0 = 0, w = 0, x, room = 236u - BP_GAP * (uint32_t)(n ? n - 1 : 0);
    for (int i = 0; i < n; i++) if (v[i] == BP_PLUS) room -= 24u; else w0 += bp_w(v[i]);
    uint32_t k = w0 ? room * 16u / w0 : 16u;             /* 16ths */
    if (k > 21u) k = 21u;
    for (int i = 0; i < n; i++) { bp_at[i].w = (uint8_t)(v[i] == BP_PLUS ? 24u : bp_w(v[i]) * k / 16u & ~1u); w += bp_at[i].w + (i ? BP_GAP : 0u); }
    x = w < 240u ? (240u - w) / 2u : 0u;
    lcd_rect(0, BP_SY + BP_SH / 2u - 1u, 240, 3, C_BAR);   /* one cable, from the input to the output */
    for (int i = 0; i < n; i++) { bp_at[i].x = (uint8_t)x; bp_at[i].y = BP_SY; bp_at[i].h = BP_SH; x += bp_at[i].w + BP_GAP; }
}
static void bp_disc(uint32_t x, uint32_t y, uint32_t d, uint16_t c, uint16_t bg)   /* a round thing, its edge smoothed (4 x 4 points a pixel) */
{
    uint16_t pal[16];
    for (uint32_t a = 0; a < 16u; a++) pal[a] = ft_mix(c, bg, a);
    lcd_win(x, y, d, d);
    for (uint32_t j = 0; j < d; j++) for (uint32_t i = 0; i < d; i++) {
        uint32_t in = 0;
        for (uint32_t q = 0; q < 16u; q++) {
            const int dx = (int)(8u * i + 2u * (q & 3u) + 1u) - (int)(4u * d), dy = (int)(8u * j + 2u * (q >> 2) + 1u) - (int)(4u * d);
            in += dx * dx + dy * dy <= (int)(16u * d * d);
        }
        lcd_px(pal[in > 15u ? 15u : in]);
    }
    lcd_end();
}
static void bp_pedal(int i, uint32_t b)
{
    const uint32_t x = bp_at[i].x, y = bp_at[i].y, w = bp_at[i].w, h = bp_at[i].h;
    const int plus = b == BP_PLUS, on = !plus && PRESET.on[b];
    const int sel = plus ? ui_pvol == 2 : b == ui_blk && !ui_pvol, mv = sel && ui_mode == M_MOVE, lit = mv && !((ui_now - mv_t0) / 300u & 1u);   /* (grabbed: its ring blinks) */
    const uint32_t key = 1u | b << 1 | (uint32_t)(on | sel << 1 | mv << 2 | (ui_mode == M_ADD) << 3 | lit << 4 | (mv && mv_rm) << 5) << 9;
    if (bp_key[i] == key) return;
    bp_key[i] = key;
    const uint16_t col = plus ? UI_ACC : BLK_COL[b], ring = mv ? (lit ? (mv_rm ? RED : UI_ACC) : ft_mix(mv_rm ? RED : UI_ACC, UI_BG, 4)) : sel && !plus ? WHT : UI_BG;
    const uint16_t body = plus ? C_CARD : mv && mv_rm ? ft_mix(RED, UI_BG, 5) : on ? ft_mix(col, UI_BG, 9) : C_OFF, ink = on ? WHT : ft_mix(UI_DIM, C_OFF, 9);
    const uint16_t dark = on ? ft_mix(col, UI_BG, 3) : UI_BG;
    ui_rbox(x - 2u, y - 2u, w + 4u, h + 4u, 5, ring, UI_BG);
    if (!sel || plus) {                                  /* (the ring's place over the cable) */
        lcd_rect(x - 2u, y + h / 2u - 1u, 2, 3, C_BAR); lcd_rect(x + w, y + h / 2u - 1u, 2, 3, C_BAR);
    }
    if (plus) {
        ui_rbox(x, y + h / 2u - 12u, w, 24, 6, sel ? UI_ACC : body, UI_BG);
        lcd_rect(x + 6u, y + h / 2u - 1u, 12, 2, sel ? BLK : UI_ACC); lcd_rect(x + 11u, y + h / 2u - 6u, 2, 12, sel ? BLK : UI_ACC);
        return;
    }
    if (b == PX_B_AMP) {                                 /* a head: the faceplate with its knobs, the grille, the jewel */
        const uint32_t d = w >= 60u ? 11u : 9u;
        ui_rbox(x, y, w, h, 4, on ? ft_mix(WHT, UI_BG, 3) : C_OFF, ring);
        ui_rbox(x + 3u, y + 4u, w - 6u, 19, 3, body, on ? ft_mix(WHT, UI_BG, 3) : C_OFF);
        for (uint32_t k = 0; k < 4u; k++) bp_disc(x + 5u + k * (w - 10u - d) / 3u, y + 4u + (19u - d) / 2u, d, ink, body);
        for (uint32_t k = 0; k < 8u; k++) lcd_rect(x + 5u, y + 29u + k * 4u, w - 10u, 1, on ? ft_mix(WHT, UI_BG, 6) : C_BAR);
        bp_disc(x + w - 16u, y + h - 15u, 10, on ? RED : C_BAR, on ? ft_mix(WHT, UI_BG, 3) : C_OFF);
        return;
    }
    if (b == PX_B_CAB) {                                 /* a cabinet: four speakers behind its grille */
        const uint32_t d = (w - 12u) / 2u, g = (h - 6u - 2u * d) / 3u;
        ui_rbox(x, y, w, h, 4, body, ring);
        ui_rbox(x + 3u, y + 3u, w - 6u, h - 6u, 3, dark, body);
        for (uint32_t k = 0; k < 4u; k++) {
            const uint32_t cx = x + 5u + (k & 1u) * (d + 2u), cy = y + 3u + g + (k >> 1) * (d + g), e = d / 2u - 1u + (d & 1u);
            bp_disc(cx, cy, d, on ? ft_mix(WHT, dark, 6) : C_BAR, dark);
            bp_disc(cx + (d - e) / 2u, cy + (d - e) / 2u, e, dark, on ? ft_mix(WHT, dark, 6) : C_BAR);
        }
        return;
    }
    ui_rbox(x, y, w, h, 4, body, ring);
    if (b == PX_B_EQ) {                                  /* sliders, at their settings */
        for (uint32_t k = 0; k < 5u; k++) {
            const uint32_t sx = x + 5u + k * (w - 11u) / 4u;
            lcd_rect(sx, y + 7u, 1, 30, dark);
            lcd_rect(sx - 2u, y + 10u + (k == 1u || k == 3u ? 12u : k == 2u ? 19u : 5u), 5, 5, ink);
        }
    } else {                                             /* a stompbox: its knobs, its initial */
        const uint32_t d = w >= 36u ? 12u : 10u;
        char c[2] = {b == PX_B_GATE ? 'G' : b == PX_B_PITCH ? 'O' : 'C', 0};
        bp_disc(x + 4u, y + 6u, d, ink, body); bp_disc(x + w - 4u - d, y + 6u, d, ink, body);
        if (w >= 36u) ft_box(x + 6u, y + 19u, w - 12u, c, &FT_MD, ink, body, 1); else ft_box(x + 6u, y + 22u, w - 12u, c, &FT_SM, ink, body, 1);
    }
    bp_disc(x + w / 2u - 7u, y + h - 20u, 14, on ? ft_mix(WHT, body, 11) : C_BAR, body);   /* the footswitch, the LED beside it */
    lcd_rect(x + 4u, y + h - 15u, 3, 3, on ? RED : dark);
}
static void bp_line(int force)                           /* what the knob is on: its name, its model */
{
    const int add = ui_mode == M_ADD, plus = !add && ui_pvol == 2, inp = !add && ui_pvol == 3, vol = !add && !inp && (ui_pvol == 1 || ui_mode == M_PVOL), mv = ui_mode == M_MOVE, rm = mv && mv_rm;
    const int b = add ? bp_add : (int)ui_blk, on = PRESET.on[b] != 0;
    char nm[12];
    uint32_t key = 2166136261u;
    bp_model(b, nm);
    key = (key ^ (uint32_t)(add << 6 | plus << 7 | vol << 8 | mv << 9 | rm << 10 | inp << 11 | (inp ? (int)px_in_trim << 12 | (ui_mode == M_PVOL) << 20 : 0))) * 16777619u;
    if (!vol && !plus && !inp) {
        key = (key ^ (uint32_t)(b | on << 5)) * 16777619u;
        for (int j = 0; nm[j]; j++) key = (key ^ (uint8_t)nm[j]) * 16777619u;
    }
    key |= 1u;
    static uint32_t ly0;
    const uint32_t ly = BP_LY;
    if (!force && key == bp_pkey && ly == ly0) return;
    if (force || ly != ly0) { lcd_rect(0, 199, 240, F_Y - 199u, UI_BG); if (!bp_hint()) lcd_rect(0, F_Y, 240, 18, UI_BG); else uc.hint = -1; }   /* (the footer comes or goes: the line moves) */
    ly0 = ly;
    bp_pkey = key;
    ft_box(8, ly, 30, add ? "<" : "", &FT_MD, UI_ACC, UI_BG, 0);
    ft_box(202, ly, 30, add ? ">" : "", &FT_MD, UI_ACC, UI_BG, 2);
    if (add || plus || vol) { ft_box(38, ly, 164, add ? bp_label(b) : plus ? "ADD A PEDAL" : "PRESET VOL", &FT_MD, add ? BLK_COL[b] : WHT, UI_BG, 1); return; }
    if (inp) {                                           /* "INPUT  +3.1 DB" */
        const int v = ((int)px_in_trim - 50) * 24, a = v < 0 ? -v : v;
        char t[24] = "INPUT  "; b_str(t, v < 0 ? "-" : v ? "+" : ""); b_num(t, (uint32_t)(a / 100)); b_str(t, "."); b_num(t, (uint32_t)(a % 100 / 10)); b_str(t, " DB");
        ft_box(38, ly, 164, t, &FT_MD, ui_mode == M_PVOL ? UI_ACC : WHT, UI_BG, 1);
        return;
    }
    if (rm) {                                            /* "REMOVE COMP?" */
        char t[24] = "REMOVE "; b_str(t, bp_label(b)); b_str(t, "?");
        ft_box(38, ly, 164, t, &FT_MD, RED, UI_BG, 1);
        return;
    }
    const uint32_t lw = ft_width(&FT_MD, bp_label(b)) + 10u, mw = 224u - lw;
    const char *r = mv ? "END: REMOVE" : on ? nm : "OFF";
    const uint16_t rc = !mv && on ? BLK_COL[b] : UI_DIM;
    ft_box(8, ly, lw, bp_label(b), &FT_MD, on ? WHT : UI_DIM, UI_BG, 0);
    if (!mv && ft_width(&FT_MD, r) <= mw) { ft_box(8u + lw, ly, mw, r, &FT_MD, rc, UI_BG, 2); return; }
    lcd_rect(8u + lw, ly, mw, 5, UI_BG);                 /* (a long one: the small letters) */
    ft_box(8u + lw, ly + 5u, mw, r, &FT_SM, rc, UI_BG, 2);
    lcd_rect(8u + lw, ly + 20u, mw, 3, UI_BG);
}
static const op_font *bp_fit(char l[2][16])   /* the largest letters both lines fit in */
{
    static const op_font *const F[3] = {&FT_BN, &FT_BC, &FT_MD};
    for (int i = 0; i < 3; i++) {
        int ok = 1;
        for (int j = 0; j < 2; j++) {
            if (ft_width(F[i], l[j]) > BP_TW) ok = 0;
            for (const char *c = l[j]; *c; c++) if (*c != ' ' && !ft_glyph(F[i], *c)) ok = 0;   /* (the large ones have the pedal's own set of characters) */
        }
        if (ok) return F[i];
    }
    return 0;
}
static void bp_cut(const char *s, int at, int skip, char l[2][16])
{
    int i = 0, j = 0;
    for (; i < at; i++) l[0][i] = s[i];
    l[0][i] = 0;
    for (i = at + skip; s[i]; i++) l[1][j++] = s[i];
    l[1][j] = 0;
}
static void bp_name(void)              /* v54: beside the number, in one line or two (cut at the space that makes them most alike) */
{
    char s[16], l[2][16];
    int n = 0, at = -1, best = 99;
    for (int i = 0; i < 14 && PRESET.name[i]; i++) if (n || PRESET.name[i] != ' ') { const char c = PRESET.name[i]; s[n++] = c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
    while (n && s[n - 1] == ' ') n--;
    s[n] = 0;
    if (n > 6) for (int i = 1; i < n - 1; i++) if (s[i] == ' ') { const int m = i > n - i - 1 ? i : n - i - 1; if (m < best) { best = m; at = i; } }
    bp_cut(s, at < 0 ? n : at, at < 0 ? 0 : 1, l);
    const op_font *f = bp_fit(l);
    if (!f) { bp_cut(s, (n + 1) / 2, 0, l); f = bp_fit(l); }   /* (one long word) */
    if (!f) f = &FT_MD;
    const uint32_t two = l[1][0] != 0, gap = f == &FT_MD ? 0u : f == &FT_BC ? 8u : 5u, hh = two ? 2u * f->h + gap : f->h, y = BP_TY + (hh < BP_TH ? (BP_TH - hh) / 2u : 0u);
    lcd_rect(BP_TX, BP_TY - 2u, BP_TW, BP_TH + 6u, UI_BG);
    ft_box(BP_TX, y, BP_TW, l[0], f, UI_TXT, UI_BG, 0);
    if (two) ft_box(BP_TX, y + f->h + gap, BP_TW, l[1], f, UI_TXT, UI_BG, 0);
}
static void bp_frame(uint32_t x, uint32_t w, uint16_t c)   /* what the knob is on, in the row of the meter and the volume: the ring a pedal gets */
{
    lcd_rect(x + 1u, BP_RY, w - 2u, 2, c); lcd_rect(x + 1u, BP_RY + 18u, w - 2u, 2, c);
    lcd_rect(x, BP_RY + 1u, 2, 18, c); lcd_rect(x + w - 2u, BP_RY + 1u, 2, 18, c);
}
static void bp_play_top(int force)
{
    if (force || uc.preset != cur_preset) {
        char b[4]; uint32_t n = cur_preset + 1u;
        b[0] = (char)('0' + n / 10u); b[1] = (char)('0' + n % 10u); b[2] = 0;
        ft_box(6, 39, 82, b, &FT_XL, UI_ACC, UI_BG, 0);
        uc.preset = cur_preset;
    }
    int nchg = force;
    for (int i = 0; i < 14; i++) if (uc.name[i] != PRESET.name[i]) nchg = 1;
    if (nchg) { bp_name(); for (int i = 0; i < 14; i++) uc.name[i] = PRESET.name[i]; }
    uc.dirty = ui_dirty();                               /* (the footer says it, with what saves it) */
    /* the preset's volume (the GT page's PRESET LVL): the knob stops on it before the pedals, PUSH adjusts it */
    static int pv_key = -1;
    const int lv = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL], ed = ui_mode == M_PVOL && ui_pvol != 3, sel = ui_pvol == 1 || ed;
    const int key = lv | sel << 8 | ed << 9;
    if (force || key != pv_key) {
        const uint32_t v = lv > 100 ? 100u : (uint32_t)lv, w = v * BP_VW / 100u;
        char b[4]; num3(b, v);
        ft_box(124, BP_RY + 2u, 26, "VOL", &FT_SM, sel ? WHT : UI_DIM, UI_BG, 0);
        if (w) lcd_rect(BP_VX, BP_RY + 6u, w, 8, UI_ACC);
        if (w < BP_VW) lcd_rect(BP_VX + w, BP_RY + 6u, BP_VW - w, 8, C_BAR);
        ft_box(209, BP_RY + 2u, 26, b, &FT_SM, ed ? UI_ACC : WHT, UI_BG, 2);
        bp_frame(120, 119, ed ? UI_ACC : sel ? WHT : UI_BG);
        pv_key = key;
    }
}
static void bp_pedals(int force)
{
    uint8_t v[PX_NBLK + 1], f[PX_NBLK];
    ui_order_fix();
    int n = bp_vis(v);
    bp_focus(v, n);
    if (bp_free(f)) v[n++] = BP_PLUS;
    uint32_t set = 2166136261u;
    for (int i = 0; i < n; i++) set = (set ^ v[i]) * 16777619u;
    set |= 1u;
    if (force || set != bp_set) {                      /* another set of pedals or order: the board drawn again */
        lcd_rect(0, BP_SY - 2u, 240, BP_SH + 4u, UI_BG);
        for (int i = 0; i < 7; i++) bp_key[i] = 0;
        bp_set = set;
        bp_layout(v, n);
    }
    for (int i = 0; i < n; i++) bp_pedal(i, v[i]);
    bp_line(force);
}
/* v53: the bass's peaks with the INPUT trim, what reaches the capture (before the preset's GAIN) */
static int in_db(void) { return a_peak_db() + (((int)px_in_trim - 50) * 24 + (px_in_trim < 50 ? -50 : 50)) / 100; }
static uint16_t in_col(int db) { return db >= IN_HI + 3 ? RED : db >= IN_HI ? YEL : db >= IN_LO ? GRN : 0x4C7F; }   /* blue: low; green: right; yellow, red: too much */
static void bp_input(int force)        /* -60..0 dB; the zone to aim at is marked; the knob stops here too: PUSH sets INPUT */
{
    static int was_sel = -1;
    const int sel = ui_pvol == 3, ed = sel && ui_mode == M_PVOL;
    if (sel + 2 * ed != was_sel) force = 1;
    was_sel = sel + 2 * ed;
    int db = in_db();
    if (db < -60) db = -60;
    if (db > 0) db = 0;
    int w = (db + 60) * (int)BP_MW / 60;
    w -= w % 3;                                        /* (30 lamps of 2 dB) */
    if (!force && w == bp_meter) return;
    if (force) {
        ft_box(6, BP_RY + 2u, 18, "IN", &FT_SM, sel ? WHT : UI_DIM, UI_BG, 0);
        bp_frame(1, 118, ed ? UI_ACC : sel ? WHT : UI_BG);
    }
    for (int s = 0; s < (int)BP_MW; s += 3) {
        if (!force && bp_meter >= 0 && (s < (w < bp_meter ? w : bp_meter) || s >= (w > bp_meter ? w : bp_meter))) continue;
        const uint16_t c = in_col(s * 60 / (int)BP_MW - 60);
        lcd_rect(BP_MX + (uint32_t)s, BP_RY + 6u, 2, 8, s < w ? c : ft_mix(c, UI_BG, 4));
    }
    bp_meter = w;
}
#endif

/* ===================================================== EDIT ======== */
static void draw_band(int force)       /* the block's name on its colour, ON / OFF pill (item 1) */
{
    int on = PRESET.on[ui_blk] != 0, sel = (UI_PAGE && ui_item == 1u);
    if (!(force || uc.blk != (int)ui_blk || uc.bnum != cur_preset || uc.on != on || (uc.item == 1) != sel)) return;
    uint16_t c = BLK_COL[ui_blk];
    if (force || uc.blk != (int)ui_blk || uc.bnum != cur_preset) {   /* (the preset number: a change over MIDI does not leave the page) */
#if PX_BASS_UI                                           /* (the pedal's own page: nothing of the preset) */
        lcd_rect(0, 0, 240, 4, c); lcd_rect(0, 27, 240, E_BAND - 27u, c); lcd_rect(0, 4, 10, 23, c);
        ft_box(10, 4, 162, ui_block_name((int)ui_blk), &FT_MD, BLK, c, 0);
#else
        char n[4]; num3(n, cur_preset + 1u);
        lcd_rect(0, 0, 240, 4, c); lcd_rect(0, 27, 240, E_BAND - 27u, c); lcd_rect(0, 4, 8, 23, c);
        lcd_rect(8, 4, 24, 23, c); ui_rbox(8, 6, 24, 19, 5, BLK, c);
        ft_box(10, 8, 20, n, &FT_SM, c, BLK, 1);
        lcd_rect(32, 4, 4, 23, c);
        ft_box(36, 4, 136, ui_block_name((int)ui_blk), &FT_MD, BLK, c, 0);
#endif
        lcd_rect(172, 4, 4, 23, c); lcd_rect(232, 4, 8, 23, c);
        uc.bnum = cur_preset;
    }
#if PX_BASS_UI
    if (sel) {
        ui_rbox(176, 4, 56, 23, 6, c, c); ui_rbox(178, 6, 52, 19, 5, BLK, c);
        ft_box(182, 8, 44, on ? "ON" : "OFF", &FT_SM, UI_ACC, BLK, 1);
        lcd_rect(184, 22, 40, 2, UI_ACC);
        return;
    }
#endif
    ui_rbox(176, 4, 56, 23, 6, sel ? WHT : c, c);
    ui_rbox(178, 6, 52, 19, 5, on ? BLK : ui_dark(c), sel ? WHT : c);
    ft_box(182, 8, 44, on ? "ON" : "OFF", &FT_SM, on ? c : UI_TXT, on ? BLK : ui_dark(c), 1);
}
static void draw_type(void)
{
    int sel = (UI_PAGE && ui_item == 0u), ed = sel && ui_mode == M_EDIT, many = ui_many((int)ui_blk);
    uint16_t bg = sel ? C_CARD : UI_BG, fg = ed ? UI_ACC : UI_TXT;
    ui_rbox(4, E_TYPE_Y - 2u, 232, 28, 5, bg, UI_BG);
    ft_box(8, E_TYPE_Y, 20, sel && many ? "<" : "", &FT_MD, UI_ACC, bg, 1);   /* (v42: no arrows on a block of one model) */
    ft_box(28, E_TYPE_Y, 184, px_type_name((int)ui_blk, PRESET.type[ui_blk]), &FT_MD, fg, bg, 1);
    ft_box(212, E_TYPE_Y, 20, sel && many ? ">" : "", &FT_MD, UI_ACC, bg, 1);
}
static int ui_loading_row(int k)       /* the NAM amp's MODEL row while its model loads */
{
    return uc.status_kind == UI_ST_LOADING && ui_blk == PX_B_AMP && PRESET.type[PX_B_AMP] == PX_AMP_NAM && k == 0;
}
static void ui_hz_text(char *b, int off)   /* v42: USER IR's cut frequencies with their unit: "89 HZ", "6.3 KHZ", "OFF" */
{
    uint32_t hz = 0;
    for (int i = 0; b[i]; i++) hz = hz * 10u + (uint32_t)(b[i] - '0');
    b[0] = 0;
    if (off) { b_str(b, "OFF"); return; }
    if (hz < 1000u) { b_num(b, hz); b_str(b, " HZ"); return; }
    hz = (hz + 50u) / 100u;
    b_num(b, hz / 10u); b_str(b, "."); b_num(b, hz % 10u); b_str(b, " KHZ");
}
#define E_LIST_X 96u                   /* a list setting: its place at the left, the item's name from here */
static void draw_bar(int k)            /* value + bar: the only thing that moves while adjusting */
{
    uint32_t y = ui_row_y(k);
    int sel = (UI_PAGE && (int)ui_item == ui_it_of(k)), ed = sel && ui_mode == M_EDIT, t = PRESET.type[ui_blk];
    int ln = ui_list_n((int)ui_blk, t, k), ld = ui_loading_row(k);
    uint16_t bg = sel ? C_CARD : UI_BG, vc = ld ? UI_DIM : ed ? UI_ACC : UI_TXT;   /* (the new name stays grey until it plays) */
    uint16_t fc = ed ? UI_ACC : BLK_COL[ui_blk];
    uint32_t v = *ui_pv(k); if (v > 100u) v = 100u;
    char b[16];
    uc.val[k] = (uint8_t)v;
    if (ln) {                          /* "MODEL 6/14", the name, one segment per filled item */
        int cur = ui_list_of((int)ui_blk, (int)v), n, at = ui_list_place((int)ui_blk, ln, cur, &n);
        char nm[12];
        b[0] = 0; b_str(b, ui_pname(k)); b_str(b, " ");
        if (at) b_num(b, (uint32_t)at); else b_str(b, "-");
        b_str(b, "/"); b_num(b, (uint32_t)n);
        ft_box(BAR_X, y + 5u, E_LIST_X - BAR_X, ld ? "LOADING" : b, &FT_SM, ld ? UI_ACC : sel ? WHT : UI_DIM, bg, 0);
        ui_list_name((int)ui_blk, cur, nm);
        ft_box(E_LIST_X, y + 1u, 230u - E_LIST_X, nm, &FT_MD, vc, bg, 2);
        uint32_t sw = n ? BAR_W / (uint32_t)n : BAR_W;
        for (int i = 0; i < n; i++) {
            lcd_rect(BAR_X + (uint32_t)i * sw, y + 24u, sw - 1u, 4, i + 1 == at ? fc : C_BAR);
            lcd_rect(BAR_X + (uint32_t)i * sw + sw - 1u, y + 24u, 1, 4, bg);
        }
        if (sw * (uint32_t)n < BAR_W) lcd_rect(BAR_X + sw * (uint32_t)n, y + 24u, BAR_W - sw * (uint32_t)n, 4, n ? bg : C_BAR);
        return;
    }
    if (k >= PX_NPAR || !px_param_text((int)ui_blk, t, k, (int)v, b)) num3(b, v);   /* "+5TH", "440 MS"... */
    else if (ui_blk == PX_B_CAB && t == PX_CAB_IR && (k == 1 || k == 2)) ui_hz_text(b, k == 2 && v == 0u);
    else if ((ui_blk == PX_B_EQ && t == PX_EQ_BASS && k == 1) || (ui_blk == PX_B_MOD && t == PX_MOD_BASSCHO && k == 3) ||
             (ui_blk == PX_B_PITCH && t == PX_PIT_BASSOCT && k >= 3)) ui_hz_text(b, 0);   /* (OpenPocket Bass: in Hz) */
    ft_box(140, y + 1u, 90, b, &FT_MD, vc, bg, 2);
    uint32_t w = v * BAR_W / 100u;
    if (w) lcd_rect(BAR_X, y + 24u, w, 4, fc);
    if (w < BAR_W) lcd_rect(BAR_X + w, y + 24u, BAR_W - w, 4, C_BAR);
}
static void draw_row(int k)            /* one full setting row */
{
    uint32_t y = ui_row_y(k);
    if (k >= ui_np()) { if (y < F_Y) lcd_rect(0, y, 240, (y + E_ROW <= F_Y ? E_ROW : F_Y - y), UI_BG); return; }
    int sel = (UI_PAGE && (int)ui_item == ui_it_of(k));
    uint16_t bg = sel ? C_CARD : UI_BG;
    ui_rbox(4, y, 232, E_ROW - 1u, 5, bg, UI_BG);
    lcd_rect(0, y + E_ROW - 1u, 240, 1, UI_BG);
    if (sel) lcd_rect(4, y + 6u, 3, 14, UI_ACC);                 /* accent marker */
    int ld = ui_loading_row(k);
    if (!ui_list_n((int)ui_blk, PRESET.type[ui_blk], k))         /* (a list setting draws its label with its place) */
        ft_box(BAR_X, y + 5u, 130, ld ? "LOADING" : ui_pname(k), &FT_SM, ld ? UI_ACC : sel ? WHT : UI_DIM, bg, 0);
    if (k == 0) uc.row_ld = ld;
    draw_bar(k);
}
static void draw_item(int it)
{
    if (it == 1) draw_band(1);
    else if (ui_k_of((uint32_t)it) >= 0) draw_row(ui_k_of((uint32_t)it));
    else draw_type();
}
#if PX_BASS_UI
static void pg_draw(int force);
#endif
static void draw_edit(int force)
{
#if PX_BASS_UI
    pg_draw(force); return;
#endif
    int type = PRESET.type[ui_blk], np = ui_np(), on = PRESET.on[ui_blk] != 0;
    if (force || uc.blk != (int)ui_blk || uc.type != type) {
        draw_band(1);
        if (!ui_fixed()) { draw_type(); lcd_rect(0, E_TYPE_Y + 26u, 240, E_P0 - E_TYPE_Y - 26u, UI_BG); }   /* (else no model row) */
        for (int k = 0; k < UI_MAXROW; k++) draw_row(k);
        { const uint32_t end = ui_row_y(UI_MAXROW); if (end < F_Y) lcd_rect(0, end, 240, F_Y - end, UI_BG); }
        uc.blk = (int)ui_blk; uc.type = type; uc.np = np; uc.item = (int)ui_item; uc.mode = (int)ui_mode; uc.on = on;
        return;
    }
    if (uc.item != (int)ui_item || uc.mode != (int)ui_mode) {   /* highlight moved: 2 items only */
        int old = uc.item;
        uc.item = (int)ui_item; uc.mode = (int)ui_mode;
        if (old != (int)ui_item) draw_item(old);
        draw_item((int)ui_item);
    }
    if (uc.on != on || uc.bnum != cur_preset) { draw_band(1); uc.on = on; }
    if (np > 0 && ui_loading_row(0) != uc.row_ld) draw_row(0);
    for (int k = 0; k < np; k++) if (uc.val[k] != *ui_pv(k)) draw_bar(k);
}

#if PX_BASS_UI
/* ---- OpenPocket Bass: the EQ's graph, 30 Hz..8 kHz (log) by +-12 dB: the curve worked out from the filters the engine
 * itself makes (px_tone_bq, px_bq_db), drawn in one pixel stream (no flicker), its points on top. ---- */
#define GR_X  4u
#define GR_Y  64u
#define GR_W  232u
#define GR_H  64u
#define GR_PX0 10                      /* the plot's first and last columns (screen x) */
#define GR_PX1 229
#define GR_DB 2.4f                     /* px a dB (+-12 dB: +-29 px) */
#define GR_BG 0x0861
#define GR_LOW_Y 131u                  /* the knobs under the graph */
static float gr_top = 8000.0f, gr_dbk = GR_DB;   /* the graph's highest frequency, its px a dB (GEB-7: 13 kHz, +-15 dB) */
static float gr_hz(int x) { return 30.0f * powf(gr_top / 30.0f, (float)(x - GR_PX0) / (float)(GR_PX1 - GR_PX0)); }
static int gr_x(float hz)
{
    int x = GR_PX0 + (int)((float)(GR_PX1 - GR_PX0) * logf(hz / 30.0f) / logf(gr_top / 30.0f) + 0.5f);
    return x < GR_PX0 ? GR_PX0 : x > GR_PX1 ? GR_PX1 : x;
}
static int gr_yc(void) { return (int)(GR_Y + GR_H / 2u); }
static int gr_ydb(float db) { int y = gr_yc() - (int)(db * gr_dbk + (db >= 0 ? 0.5f : -0.5f)); return y < (int)GR_Y + 1 ? (int)GR_Y + 1 : y > (int)(GR_Y + GR_H) - 2 ? (int)(GR_Y + GR_H) - 2 : y; }
static float gr_db(const px_bq *f, int n, float hz) { float d = 0.0f; for (int i = 0; i < n; i++) d += px_bq_db(&f[i], hz); return d; }
/* what the graph shows, ready for gr_px: the curve, the points, the band, and behind them the sound just after the EQ, in 22
 * bars a little under half an octave wide (sp_*, below). Any part of it can be drawn alone: the bars move without the rest
 * being sent again. */
#define SP_N 22
#define SP_W 10                        /* a bar and its gap */
static uint8_t sp_h[SP_N];             /* the bars' heights on the screen, px */
static struct {
    int16_t y[240];
    uint8_t f[240];                    /* bit 0: a grid line; bit 1: a point near */
    int16_t px[10], py[10];
    int n, sel, ed, s0, s1, yc, g[4];
    uint16_t col, shade, bar, cap;
} gr;
static uint16_t gr_px(int x, int y)
{
    if (x < GR_PX0 || x > GR_PX1) return GR_BG;
    const int y0 = gr.y[x], y1 = x > GR_PX0 ? gr.y[x - 1] : y0, lo = (y0 < y1 ? y0 : y1) - 1, hi = y0 > y1 ? y0 : y1;
    const int i = (x - GR_PX0) / SP_W, up = (int)(GR_Y + GR_H) - 1 - y;   /* up: px from the bottom */
    uint16_t c = GR_BG;
    if (y >= lo && y <= hi) c = gr.col;
    else if (x >= gr.s0 && x <= gr.s1 && ((y > y0 && y < gr.yc) || (y < y0 && y > gr.yc))) c = gr.shade;
    else if ((x - GR_PX0) % SP_W < SP_W - 1 && up < sp_h[i]) c = up >= sp_h[i] - 2 ? gr.cap : gr.bar;
    else {
        const int v = gr.f[x] & 1, h = y == gr.g[0] || y == gr.g[1] || y == gr.g[2] || y == gr.g[3];
        c = y == gr.yc ? 0x39E7 : v && h ? 0x2945 : v || h ? 0x2104 : GR_BG;
    }
    if (gr.f[x] & 2) for (int k = 0; k < gr.n; k++) {     /* the points: a disc; the one the knob is on, larger, ringed */
        const int dx = x - gr.px[k], dy = y - gr.py[k], d = dx * dx + dy * dy;
        if (k == gr.sel) { if (d <= 30) c = d <= 10 ? (gr.ed ? BLK : gr.col) : gr.ed ? UI_ACC : WHT; }
        else if (d <= 10) c = gr.col;
    }
    return c;
}
static void gr_part(int x, int y, int w, int h)
{
    lcd_win((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h);
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) lcd_px(gr_px(i, j));
    lcd_end();
}
/* the graph of block b's tone: points at hz[0..n), sel the one the knob is on (-1 none), ed: it is being changed; the
 * shaded band [alo, ahi] (the EQ's middle: its width), 0 = none */
static void graph_draw(int b, const float *hz, int n, int sel, int ed, float alo, float ahi)
{
    px_bq f[10];
    const int nf = px_tone_bq(b, &PRESET, f);
    static const float TK[6] = {40.0f, 100.0f, 250.0f, 1000.0f, 2500.0f, 6000.0f};
    gr.col = BLK_COL[b]; gr.shade = ft_mix(gr.col, GR_BG, 4); gr.bar = ft_mix(WHT, GR_BG, 4); gr.cap = ft_mix(WHT, GR_BG, 9);
    gr.n = n; gr.sel = sel; gr.ed = ed; gr.yc = gr_yc();
    for (int i = 0; i < 4; i++) gr.g[i] = gr_ydb(i < 2 ? 6.0f - 12.0f * (float)i : i == 2 ? 12.0f : -12.0f);
    gr.s0 = alo > 0.0f ? gr_x(alo) : 999; gr.s1 = ahi > 0.0f ? gr_x(ahi) : -1;
    for (int x = 0; x < 240; x++) gr.f[x] = 0;
    for (int x = GR_PX0; x <= GR_PX1; x++) gr.y[x] = (int16_t)gr_ydb(gr_db(f, nf, gr_hz(x)));
    for (int i = 0; i < 6; i++) gr.f[gr_x(TK[i])] |= 1;
    for (int i = 0; i < n; i++) {
        gr.px[i] = (int16_t)gr_x(hz[i]); gr.py[i] = (int16_t)gr_ydb(gr_db(f, nf, hz[i]));
        for (int x = gr.px[i] - 5; x <= gr.px[i] + 5; x++) if (x >= 0 && x < 240) gr.f[x] |= 2;
    }
    gr_part((int)GR_X, (int)GR_Y, (int)GR_W, (int)GR_H);
}
/* the analyser: each bar is the level at its middle frequency (a Hann window, 8 periods long and at most 93 ms, over the
 * last 93 ms: Goertzel), 1 px a dB, tilted 3 dB an octave as the analysers of a mixing desk, so that a bass's highs show. It
 * is worked out in the main loop, a few bars a pass, about 16 times a second: the audio side only copies samples. */
#define SP_MS 60u
static float sp_level(float hz)        /* dB, 0: a sine at full scale */
{
    const float w = 6.2831853f * hz / (PX_SR * 0.5f), k = 2.0f * cosf(w);
    int m = (int)(8.0f * (PX_SR * 0.5f) / hz), seg;
    if (m > (int)PX_AN_N) m = (int)PX_AN_N;
    seg = (int)PX_AN_N / m; if (seg > 4) seg = 4;
    const float hw = 6.2831853f / (float)m, hk = 2.0f * cosf(hw);
    uint32_t at = px_an_w - (uint32_t)(seg * m);
    float p = 0.0f;
    for (int s = 0; s < seg; s++) {
        float s1 = 0.0f, s2 = 0.0f, h1 = cosf(hw), h0 = 1.0f;   /* the window's cosine, by recurrence */
        for (int i = 0; i < m; i++) {
            const float s0 = (float)px_an[at++ & (PX_AN_N - 1u)] * (1.0f - h0) + k * s1 - s2, h = hk * h0 - h1;
            s2 = s1; s1 = s0; h1 = h0; h0 = h;
        }
        p += s1 * s1 + s2 * s2 - k * s1 * s2;
    }
    p = p * 4.0f / ((float)seg * (float)m * (float)m * 8192.0f * 8192.0f);
    return p > 1.0e-9f ? 4.3429448f * logf(p) : -90.0f;
}
static void sp_poll(void)              /* each pass on the EQ's page */
{
    static uint8_t to[SP_N];
    static uint32_t t0, w0;
    static int at = SP_N, quiet;
    if (at >= SP_N) {
        if (ui_now - t0 < SP_MS) return;
        t0 = ui_now; at = 0; quiet = px_an_w == w0; w0 = px_an_w;   /* (no new samples: the bars fall) */
    }
    for (int k = 0; k < 6 && at < SP_N; k++, at++) {
        const float hz = gr_hz(GR_PX0 + at * SP_W + SP_W / 2);
        const float h = quiet || hz > 10500.0f ? 0.0f : sp_level(hz) + 60.0f + 4.328f * logf(hz * 0.01f);
        to[at] = (uint8_t)(h < 0.0f ? 0.0f : h > (float)GR_H - 2.0f ? (float)GR_H - 2.0f : h);
    }
    if (at < SP_N) return;
    for (int i = 0; i < SP_N; i++) {                   /* up at once, down 4 px a step; only what changes is sent */
        const int was = sp_h[i], v = to[i] >= was ? to[i] : was - to[i] > 4 ? was - 4 : to[i];
        if (v == was) continue;
        sp_h[i] = (uint8_t)v;
        const int hi = v > was ? v : was, lo0 = (v < was ? v : was) - 2, lo = lo0 < 0 ? 0 : lo0;
        gr_part(GR_PX0 + i * SP_W, (int)(GR_Y + GR_H) - hi, SP_W - 1, hi - lo);
    }
}
static uint32_t pg_key;                /* what the graph shows now (redrawn when it changes) */
/* the EQ: its points (BASS PEQ / PARAMETRIC: the low shelf, the middle, the high shelf; the others: their 5 bands) */
static int eq_marks(float *hz, float *alo, float *ahi)
{
    const int t = PRESET.type[PX_B_EQ] % PX_EQ_COUNT;
    const uint8_t *q = PRESET.p[PX_B_EQ];
    static const float B5[5] = {100.0f, 400.0f, 1000.0f, 2500.0f, 6000.0f}, BG[5] = {80.0f, 240.0f, 750.0f, 2200.0f, 6600.0f};
    *alo = *ahi = 0.0f;
    if (PX_EQ_IS7(t)) { for (int i = 0; i < PX_G7_N - 1; i++) hz[i] = px_g7_hz(t)[i]; return PX_G7_N - 1; }
    if (t == PX_EQ_5BAND || t == PX_EQ_GEQ) { for (int i = 0; i < 5; i++) hz[i] = t == PX_EQ_5BAND ? B5[i] : BG[i]; return 5; }
    const int bass = t == PX_EQ_BASS;
    const float x = (float)q[1] * 0.01f, fm = bass ? 40.0f * powf(100.0f, x) : 150.0f * powf(33.0f, x);
    const float qq = 0.4f + (float)q[3] * 0.01f * 5.6f, bw = 0.5f / qq;   /* the middle's -3 dB edges, about f * 2^(+-1/(2Q)) */
    hz[0] = bass ? 80.0f : 100.0f; hz[1] = fm; hz[2] = bass ? 3500.0f : 5000.0f;
    *alo = fm * powf(2.0f, -bw); *ahi = fm * powf(2.0f, bw);
    return 3;
}
/* ---- OpenPocket Bass: a pedal's own page: its name and its switch on its colour, a window with its model (its type, the
 * AMP's capture, the CAB's IR), its settings as knobs: up to three large ones in a row, four in two rows of two, five in
 * three and two; the EQ keeps its graph, with five small ones under it. Nothing of the preset. Turning a knob redraws
 * that knob alone. ---- */
#define PK_N 8                         /* the most settings of a page (GEB-7) */
_Static_assert(PK_N >= PX_G7_N && PK_N >= PX_NPAR + 2, "a page's settings");
static uint32_t pk_key[PK_N], pk_mkey;
static const uint8_t PG_AMP[8] = {1, 0, 7, 2, 6, 3, 4, 5};   /* the AMP's items as its page shows them: ON, the capture, INPUT GAIN LEVEL, LOW MID HIGH */
static int pg_mid(int b, int k)        /* a setting that is 0 in the middle: its arc starts at 12 o'clock */
{
    const int t = PRESET.type[b];
    return (b == PX_B_AMP && k >= 2) || (b == PX_B_EQ && !((t == PX_EQ_BASS || t == PX_EQ_PARAM) && (k == 1 || k == 3))) ||
           (b == PX_B_PITCH && t == PX_PIT_WHAMMY && k == 0) || (b == PX_B_COMP && k == 4);
}
static void pg_value(int k, char *o)   /* a setting's value, short enough for its knob: "55", "+4", "634", "5.0K" */
{
    const int b = (int)ui_blk, t = PRESET.type[b], v = *ui_pv(k) > 100u ? 100 : *ui_pv(k);
    o[0] = 0;
    if (ui_g7()) {                                      /* +4.5: 0.3 dB a step */
        const int d = (v - 50) * 3, m = d < 0 ? -d : d;
        b_str(o, !m ? "" : d < 0 ? "-" : "+"); b_num(o, (uint32_t)m / 10u);
        if (m) { b_str(o, "."); b_num(o, (uint32_t)m % 10u); }
        return;
    }
    if (k >= PX_NPAR) {                                  /* LEVEL, INPUT: dB */
        const int d = (v - 50) * 24, m = ((d < 0 ? -d : d) + 50) / 100;
        b_str(o, !m ? "" : d < 0 ? "-" : "+"); b_num(o, (uint32_t)m);
        return;
    }
    if (!px_param_text(b, t, k, v, o)) { num3(o, (uint32_t)v); return; }
    if (b == PX_B_COMP && k == 4) { const int d = (v - 50) * 3, m = ((d < 0 ? -d : d) + 5) / 10; o[0] = 0; b_str(o, !m ? "" : d < 0 ? "-" : "+"); b_num(o, (uint32_t)m); return; }   /* (whole dB: the cap is small) */
    if (b == PX_B_CAB && k == 2 && v == 0) { o[0] = 'O'; o[1] = 'F'; o[2] = 'F'; o[3] = 0; return; }
    uint32_t hz = 0;
    int i = 0;
    for (; o[i] >= '0' && o[i] <= '9'; i++) hz = hz * 10u + (uint32_t)(o[i] - '0');
    if (!o[i] && hz >= 1000u) {
        hz = (hz + 50u) / 100u; o[0] = 0; b_num(o, hz >= 100u ? (hz + 5u) / 10u : hz / 10u);
        if (hz < 100u) { b_str(o, "."); b_num(o, hz % 10u); }
        b_str(o, "K");
    }
}
static const char *pg_name(int k, char *o)   /* its label. The AMP's bands with their frequency (px_amp_band_hz); the EQ's in two lines, with pg_sub */
{
    static const char *const AMP[3] = {"LOW 100HZ", "MID 600HZ", "HIGH 3KHZ"};
    const char *n = ui_pname(k);
    int i = 0;
    if (ui_blk == PX_B_AMP && k >= 2 && k <= 4) return AMP[k - 2];
    if (ui_blk == PX_B_COMP) { static const char *const C[5] = {"THRESH DB", "RATIO", "ATTACK MS", "RELEASE MS", "LEVEL DB"}; return C[k < 5 ? k : 0]; }
    if (ui_blk != PX_B_EQ) return n;
    for (; i < 11 && n[i] && n[i] != ' '; i++) o[i] = n[i];
    o[i] = 0;
    return o;
}
static const char *pg_sub(int k, char *o)    /* the EQ's second line: "LOW 80 HZ" -> 80 HZ, "HIGH 3.5 KHZ" -> 3.5KHZ, "MID FREQ" -> FREQ */
{
    const char *n = ui_pname(k);
    int i = 0;
    while (*n && *n != ' ') n++;
    if (*n) n++;
    for (; i < 11 && n[i]; i++) { o[i] = n[i]; if (n[i] == ' ' && n[i + 1] == 'K') { o[i++] = 'K'; o[i++] = 'H'; o[i++] = 'Z'; break; } }
    o[i] = 0;
    return o;
}
/* v53: INPUT's meter: 16 lamps round the inside of its knob, 3 dB each up to full scale, the zone to aim at always seen */
#define PG_INN 16
static int pg_ink = -1;                /* the lamps lit (-1: not drawn) */
static uint32_t pg_inx, pg_iny;        /* the knob's centre */
static void pg_in(void)
{
    static uint32_t t0;
    int n = (in_db() + 3 * PG_INN + 2) / 3;
    n = n < 0 ? 0 : n > PG_INN ? PG_INN : n;
    if (pg_ink >= 0 && (n == pg_ink || ui_now - t0 < 30u)) return;
    for (int i = 0; i < PG_INN; i++) {
        if (pg_ink >= 0 && (i < n) == (i < pg_ink)) continue;
        const float a = (225.0f - 270.0f * (float)i / (float)(PG_INN - 1)) * 0.0174532925f;
        const uint16_t c = in_col(3 * (i - PG_INN) + 1);
        lcd_rect((uint32_t)((float)pg_inx + 17.0f * cosf(a) - 1.0f), (uint32_t)((float)pg_iny - 17.0f * sinf(a) - 1.0f), 3, 3, i < n ? c : ft_mix(c, 0x1082, c == GRN ? 6 : 3));
    }
    pg_ink = n; t0 = ui_now;
}
static void pg_knob(int k, uint32_t x, uint32_t y, uint32_t w, uint32_t d, uint16_t bg)   /* in a cell w wide: the knob d across, its label */
{
    const int sel = (int)ui_item == ui_it_of(k), ed = sel && ui_mode == M_EDIT, on = PRESET.on[ui_blk] != 0;
    const int v = *ui_pv(k) > 100u ? 100 : *ui_pv(k);
    const uint32_t key = 1u | (uint32_t)v << 1 | (uint32_t)(sel | ed << 1 | on << 2) << 9;
    if (pk_key[k] == key) return;
    pk_key[k] = key;
    const uint16_t col = BLK_COL[ui_blk], cap = ed ? UI_ACC : 0x1082, fill = on ? col : UI_DIM;
    const uint16_t ink = ed ? BLK : sel ? UI_ACC : on ? WHT : UI_DIM, tc = sel ? UI_ACC : on ? WHT : UI_DIM;   /* on the cap; under it */
    const uint32_t dx = x + (w - d) / 2u, ly = y;         /* v53: the name over the knob (the EQ: what it is of too), as on a pedal */
    const uint32_t vh = d * 87u / 100u;                   /* its height to the eye: the arc is open at the foot */
    y += d < 50u ? 32u : d >= 72u ? 21u : 19u;             /* (with room between the name and its knob) */
    char t[16], l[12];
    pg_value(k, t);
    if (k > PX_NPAR) {                                    /* INPUT: its meter round the inside of the knob (pg_in): no pointer, the cap dark */
        const uint16_t ic = ed ? UI_ACC : 0x1082;
        ui_dial_h = vh;
        ui_dial(dx, y, d, v, 1, fill, ft_mix(BLK, bg, 8), 0x1082, bg, 0x1082);
        ft_box(dx + d / 2u - 12u, y + d / 2u - 8u, 24, t, &FT_SM, ink, ic, 1);
        ui_rbox(dx, y, 7, 7, 3, UK_COL[uk_of(k)], bg);
        ft_box(x, ly, w, pg_name(k, l), &FT_SM, sel ? WHT : ft_mix(WHT, bg, 10), bg, 1);
        pg_ink = -1; pg_inx = dx + d / 2u; pg_iny = y + d / 2u;
        return;
    }
    ui_dial_h = vh;
    ui_dial(dx, y, d, v, pg_mid((int)ui_blk, k), fill, ft_mix(BLK, bg, 8), cap, bg, ink);
    if (uk_of(k) >= 0) ui_rbox(dx, y, 7, 7, 3, UK_COL[uk_of(k)], bg);   /* (v52: the key that takes it) */
    if (d >= 72u) ft_box(dx + d / 2u - 18u, y + d / 2u - 11u, 36, t, ft_width(&FT_MD, t) <= 36u ? &FT_MD : &FT_SM, ink, cap, 1);
    else if (d >= 50u) ft_box(dx + d / 2u - 14u, y + d / 2u - 8u, 28, t, &FT_SM, ink, cap, 1);
    ft_box(x, ly, w, pg_name(k, l), &FT_SM, sel ? WHT : ft_mix(WHT, bg, 10), bg, 1);
    if (d < 50u) {                                        /* the EQ: what the knob is of (80 HZ, FREQ...), then its value: the cap is too small */
        ft_box(x, ly + 14u, w, pg_sub(k, l), &FT_SM, ft_mix(sel ? WHT : col, bg, 11), bg, 1);
        ft_box(x, y + vh, w, t, &FT_SM, tc, bg, 1);
    }
}
/* GEB-7: a slider of the seven bands (k 7: LEVEL), as on a graphic equalizer pedal: drawn in one stream; the one the
 * PARA knob is on has its cap amber, larger and ringed dark while it is being set. Its value: the line under them all */
#define SL_Y 132
#define SL_H 60
static const char *const SL_LBS[2][PX_G7_N] = {{"50", "120", "400", "500", "800", "4.5K", "10K", "VOL"}, {"50", "120", "250", "500", "1.5K", "4.5K", "10K", "VOL"}};
#define SL_LB SL_LBS[PRESET.type[PX_B_EQ] == PX_EQ_G7M]
static void pg_slider(int k, uint16_t bg)
{
    const int sel = (int)ui_item == ui_it_of(k), ed = sel && ui_mode == M_EDIT, on = PRESET.on[ui_blk] != 0, v = px_g7_get(&PRESET, k);
    const uint32_t key = 1u | (uint32_t)v << 1 | (uint32_t)(sel | ed << 1 | on << 2) << 9;
    if (pk_key[k] == key) return;
    pk_key[k] = key;
    const int w = 240 / PX_G7_N, x0 = k * w, cx = x0 + w / 2, mid = SL_Y + SL_H / 2, y0 = mid - (v - 50) * 24 / 50;
    const int hw = ed ? 11 : 9, hh = ed ? 5 : 3;
    const uint16_t col = !on ? UI_DIM : k == PX_G7_N - 1 ? WHT : BLK_COL[ui_blk], cap = sel ? UI_ACC : on ? WHT : UI_DIM, trk = ft_mix(BLK, bg, 11), tick = ft_mix(WHT, bg, 5);
    const int uk = uk_of(k);
    lcd_win((uint32_t)x0, SL_Y, (uint32_t)w, SL_H);
    for (int y = SL_Y; y < SL_Y + SL_H; y++) for (int x = x0; x < x0 + w; x++) {
        const int dx = x > cx ? x - cx : cx - x, dy = y > y0 ? y - y0 : y0 - y, in = y >= mid - 27 && y <= mid + 27;
        uint16_t c = bg;
        if (dx <= hw && dy <= hh && !(dx == hw && dy == hh)) c = dy == 0 && dx < hw - 1 ? BLK : cap;
        else if (dx <= 1 && in) c = (y > y0 && y <= mid) || (y < y0 && y >= mid) ? col : trk;
        else if (y == mid && dx >= 3 && dx <= 11) c = tick;
        else if (y >= SL_Y + SL_H - 2 && dx <= 7 && uk >= 0) c = UK_COL[uk];   /* (v52: its key's colour) */
        lcd_px(c);
    }
    lcd_end();
    ft_box((uint32_t)x0, SL_Y + SL_H, (uint32_t)w, SL_LB[k], &FT_SM, sel ? UI_ACC : on ? ft_mix(WHT, bg, 12) : UI_DIM, bg, 1);
}
static void pg_g7(uint16_t bg)
{
    static uint32_t lkey;
    int any = 0;
    for (int k = 0; k < PX_G7_N; k++) any |= pk_key[k];
    for (int k = 0; k < PX_G7_N; k++) pg_slider(k, bg);
    const int k = ui_k_of(ui_item);
    const uint32_t key = k < 0 ? 0u : (uint32_t)(k + 1) << 8 | (uint32_t)px_g7_get(&PRESET, k);
    if (any && key == lkey) return;
    lkey = key;
    char t[24] = "";
    if (k >= 0) { char o[12]; pg_value(k, o); b_str(t, ui_pname(k)); b_str(t, "   "); b_str(t, o); b_str(t, " DB"); }
    ft_box(0, SL_Y + SL_H + 15u, 240, t, &FT_SM, UI_ACC, bg, 1);
}
/* COMPRESSOR: what it takes off now, as the meter of a desk's: ten lamps, 2 dB each, from the top down */
static void pg_gr(uint32_t x, uint32_t y, uint16_t bg)
{
    static uint32_t t0;
    static int last = -1;
    const float g = PRESET.on[PX_B_COMP] ? px_comp_gr : 0.0f;
    int n = (int)(g * 0.5f + 0.5f);
    n = n < 0 ? 0 : n > 10 ? 10 : n;
    const int was = pk_key[5] ? last : -1;
    if (was >= 0 && (n == was || ui_now - t0 < 40u)) return;
    if (was < 0) ft_box(x, y, 78, "GR", &FT_SM, ft_mix(WHT, bg, 10), bg, 1);
    if (was > n) n = was - 1;                              /* (it falls a lamp at a time) */
    for (int i = 0; i < 10; i++) {
        const int on = i < n, old = i < was;
        if (was >= 0 && on == old) continue;
        ui_rbox(x + 25u, y + 20u + (uint32_t)i * 5u, 28, 4, 1, on ? (i < 3 ? GRN : i < 6 ? YEL : UI_ACC) : ft_mix(BLK, bg, 8), bg);
    }
    pk_key[5] = 1; last = n; t0 = ui_now;
}
static void pg_model(uint16_t bg)      /* the window: the type, or the capture / the IR with its place in the list */
{
    const int b = (int)ui_blk, sel = ui_item == 0u, ed = sel && ui_mode == M_EDIT, t = PRESET.type[b], ln = ui_list_n(b, t, 0), ld = ui_loading_row(0);
    const int many = ln > 0 || ui_many(b);
    char nm[12], pl[12] = "";
    const char *n = px_type_name(b, t);
    if (ln) {
        const int cur = ui_list_of(b, PRESET.p[b][0]);
        int cnt, at = ui_list_place(b, ln, cur, &cnt);
        if (!ui_list_name(b, cur, nm)) n = b == PX_B_AMP ? "NO CAPTURE" : "NO IR"; else n = nm;
        if (at) { b_num(pl, (uint32_t)at); b_str(pl, "/"); b_num(pl, (uint32_t)cnt); }
    }
    uint32_t key = (2166136261u ^ (uint32_t)(sel | ed << 1 | ld << 2)) * 16777619u;
    for (int i = 0; n[i]; i++) key = (key ^ (uint8_t)n[i]) * 16777619u;
    for (int i = 0; pl[i]; i++) key = (key ^ (uint8_t)pl[i]) * 16777619u;
    key |= 1u;
    if (key == pk_mkey) return;
    pk_mkey = key;
    const uint16_t wb = ed ? UI_ACC : BLK, ink = ld ? UI_DIM : ed ? BLK : sel ? UI_ACC : WHT;   /* (told inside, as the knobs) */
    ui_rbox(6, 34, 228, 28, 6, wb, bg);
    ft_box(12, 37, 14, sel && many ? "<" : "", &FT_MD, ink, wb, 0);
    ft_box(214, 37, 14, sel && many ? ">" : "", &FT_MD, ink, wb, 2);
    if (pl[0]) { ft_box(26, 41, 40, pl, &FT_SM, ed ? BLK : UI_DIM, wb, 0); ft_box(66, 37, 148, n, &FT_MD, ink, wb, 2); }
    else ft_box(26, 37, 188, n, &FT_MD, ink, wb, 1);
}
static void pg_draw(int force)
{
    const int b = (int)ui_blk, t = PRESET.type[b], on = PRESET.on[b] != 0, eq = b == PX_B_EQ;
    const uint16_t bg = ft_mix(BLK_COL[b], UI_BG, on ? 4 : 1);
    if (force || uc.blk != b || uc.type != t || uc.on != on) {
        uc.blk = b; uc.type = t; uc.on = on; uc.item = (int)ui_item;
        draw_band(1);
        lcd_rect(0, E_BAND, 240, F_Y - E_BAND, bg);
        for (int i = 0; i < PK_N; i++) pk_key[i] = 0;
        pk_mkey = 0; pg_key = 0;
    } else if ((uc.item == 1) != (ui_item == 1u)) draw_band(0);
    uc.item = (int)ui_item; uc.mode = (int)ui_mode;
    pg_model(bg);
    int ks[PK_N], n = 0;
    if (b == PX_B_AMP) for (; n < 6; n++) ks[n] = ui_k_of(PG_AMP[n + 2]);
    else for (int k = 0; k < ui_np(); k++) if (!ui_list_n(b, t, k)) ks[n++] = k;
    if (eq) {
        const uint8_t *q = PRESET.p[b];
        const int k = ui_k_of(ui_item), g7 = PX_EQ_IS7(t), five = t == PX_EQ_5BAND || t == PX_EQ_GEQ || g7, ed = ui_mode == M_EDIT;
        const int sel = k < 0 || (g7 && k == PX_G7_N - 1) ? -1 : five ? k : k == 0 ? 0 : k == 4 ? 2 : 1;
        uint32_t key = 2166136261u;
        for (int i = 0; i < PX_NPAR; i++) key = (key ^ q[i]) * 16777619u;
        if (g7) for (int i = 0; i < PX_G7_N; i++) key = (key ^ (uint32_t)px_g7_get(&PRESET, i)) * 16777619u;
        key = (key ^ (uint32_t)(t + 8 * (sel + 1) + 128 * ed)) * 16777619u; key |= 1u;
        if (key != pg_key) {
            float hz[10], alo, ahi;
            gr_top = g7 ? 13000.0f : 8000.0f; gr_dbk = g7 ? 1.9f : GR_DB;
            const int m = eq_marks(hz, &alo, &ahi);
            graph_draw(b, hz, m, sel, ed && sel >= 0, five ? 0.0f : alo, five ? 0.0f : ahi);
            pg_key = key;
        }
        sp_poll();
        if (g7) { pg_g7(bg); return; }
        for (int i = 0; i < n; i++) pg_knob(ks[i], 2u + (uint32_t)i * 47u, GR_LOW_Y, 47, 46, bg);
        return;
    }
    if (n <= 3) { for (int i = 0; i < n; i++) pg_knob(ks[i], (240u - (uint32_t)n * 80u) / 2u + (uint32_t)i * 80u, 90, 80, 78, bg); return; }
    if (b == PX_B_COMP) {                                  /* threshold, ratio, attack; release, level and the meter */
        for (int i = 0; i < 5; i++) pg_knob(i, 3u + (uint32_t)(i % 3) * 78u, i > 2 ? 148u : 65u, 78, 62, bg);
        pg_gr(159, 148, bg);
        return;
    }
    const int c0 = n == 4 ? 2 : 3;                         /* 4: 2 + 2, 5: 3 + 2, 6: 3 + 3 */
    for (int i = 0; i < n; i++) {
        const int r = i >= c0, c = r ? i - c0 : i, m = r ? n - c0 : c0;
        const uint32_t w = m == 2 ? 100u : 78u;
        pg_knob(ks[i], (240u - (uint32_t)m * w) / 2u + (uint32_t)c * w, r ? 148u : 65u, w, 62, bg);
    }
    if (b == PX_B_AMP) pg_in();
}
#endif

/* ---- render: sends only what changed to the screen ---- */
static void ui_fix_types(void)          /* OpenPocket Bass: AMP is NAM, CAB is USER IR, in every preset shown */
{
    px_preset_fix(&PRESET);                            /* (and the types no longer offered: the nearest one) */
    if (PX_BASS_UI && UI_PAGE && ui_item == 0u && !ui_fixed() && !ui_many((int)ui_blk)) { ui_item = 2; ui_mode = M_BLOCK; }   /* (one type: nothing to choose there) */
}
static void midi_persist(void);
static void ui_trim_keep(void)          /* the INPUT trim is the pedal's, not a preset's: kept once it is set */
{
    static int kept = -1;
    if (kept < 0) kept = px_in_trim;
    if (px_in_trim == kept || ((ui_mode == M_EDIT || ui_mode == M_BLOCK) && ui_blk == PX_B_AMP) || ui_mode == M_PVOL) return;   /* (on leaving it) */
    kept = px_in_trim;
    midi_persist();
}
static void ui_render(void)
{
    ui_fix_types();
    if (PX_BASS_UI) { ui_trim_keep(); px_an_on = UI_PAGE && ui_blk == PX_B_EQ; }
    if (ui_mode == M_TUNER || ui_mode == M_DIAG) return;   /* (the main loop draws them every 100 ms: tuner_draw, diag_draw) */
    if (ui_mode == M_SAVE) { save_draw(); return; }
    if (ui_mode == M_NAME) { name_draw(); return; }
    if (ui_mode == M_MIDI) { midi_draw(); return; }
    if (ui_mode == M_LIST) { list_draw(); return; }
    int scr = UI_PAGE ? 1 : 0;
    if (scr != uc.screen) { uc.screen = scr; uc.full = 1; }
    int f = uc.full;
    if (f) {                                                     /* page change: background drawn once */
#if PX_BASS
        if (scr == 0) {
            lcd_rect(0, 0, 240, S_H, UI_PANEL);
            lcd_rect(0, S_H, 240, F_Y - S_H, UI_BG);
        } else
#endif
        if (scr == 0) {
            lcd_rect(0, 0, 240, S_H, UI_PANEL);
            lcd_rect(0, S_H, 240, P_NUM_Y - S_H, UI_BG);
            lcd_rect(0, P_NUM_Y, 6, 45, UI_BG); lcd_rect(90, P_NUM_Y, 4, 45, UI_BG);
            lcd_rect(94, P_NUM_Y, 142, 4, UI_BG); lcd_rect(94, P_NUM_Y + 27u, 142, 2, UI_BG); lcd_rect(94, P_NUM_Y + 44u, 142, 1, UI_BG);
            lcd_rect(236, P_NUM_Y, 4, 45, UI_BG);
            lcd_rect(0, P_NUM_Y + 45u, 240, P_NAME_Y - P_NUM_Y - 45u, UI_BG);
            lcd_rect(0, P_NAME_Y + 32u, 240, T_Y0 - 2u - P_NAME_Y - 32u, UI_BG);
            lcd_rect(16, P_NAME_Y + 36u, 208, 1, C_LINE);
            lcd_rect(0, T_Y0 - 2u, 2, 2u * T_DY + 2u, UI_BG); lcd_rect(236, T_Y0 - 2u, 4, 2u * T_DY + 2u, UI_BG);
            lcd_rect(0, T_Y0 + T_H + 2u, 240, T_DY - T_H - 4u, UI_BG);     /* between the two rows of tiles */
            lcd_rect(0, T_Y0 + T_DY + T_H + 2u, 240, P_INFO_Y - (T_Y0 + T_DY + T_H + 2u), UI_BG);
            lcd_rect(0, P_INFO_Y + 23u, 240, F_Y - P_INFO_Y - 23u, UI_BG);
        } else {
            lcd_rect(0, E_BAND, 240, 4, UI_BG);
            lcd_rect(0, E_BAND + 4u, 4, F_Y - E_BAND - 4u, UI_BG); lcd_rect(236, E_BAND + 4u, 4, F_Y - E_BAND - 4u, UI_BG);
        }
        const uint16_t fb = PX_BASS_UI && !scr ? UI_BG : UI_PANEL;
        lcd_rect(0, F_Y, 240, 3, fb); lcd_rect(0, F_Y + 18u, 240, 240u - F_Y - 18u, fb);
        if (scr) { lcd_rect(ST_X - 2u, F_Y + 3u, 2, 15, UI_PANEL); lcd_rect(ST_X + ST_W, F_Y + 3u, 240u - ST_X - ST_W, 15, UI_PANEL); }
        uc.full = 0;
    }
    if (scr == 0) {
        draw_status(f);
#if PX_BASS
        bp_play_top(f);
        bp_pedals(f);
        bp_input(f);
#else
        draw_play_top(f);
        draw_tiles(f);
        draw_info(f);
#endif
    } else draw_edit(f);
    draw_hint(f);
    if (f) { char s[12]; for (int i = 0; i < 12; i++) s[i] = uc.status[i]; uc.full = 1; ui_status(s, uc.status_kind); uc.full = 0; }
}

/* ---- actions ---- */
static void ui_enter_block(uint32_t b)
{
    if (!px_block_used((int)b)) return;               /* (OpenPocket Bass: a block taken out has no page) */
    ui_pvol = 0;
    if (ui_blk == b && UI_PAGE) PRESET.on[b] ^= 1u;   /* 2nd press on the same button: on/off */
    ui_blk = b; ui_mode = M_BLOCK; ui_item = 0;
}
static uint8_t mv_orig[PX_NBLK];            /* the order before the move (HOME puts it back) */
static void ui_move_start(void)
{
    mv_t0 = ui_now;
    ui_order_fix();
    for (int i = 0; i < PX_NBLK; i++) mv_orig[i] = PRESET.order[i];
    ui_mode = M_MOVE;
}
static void ui_move_drop(void) { UI_MV_CLR; ui_mode = M_CHAIN; }
static void ui_move_cancel(void) { UI_MV_CLR; for (int i = 0; i < PX_NBLK; i++) PRESET.order[i] = mv_orig[i]; ui_mode = M_CHAIN; }
static void ui_knob(int dd, int fast)
{
    if (ui_mode == M_CHAIN) {                          /* along the chain, in the preset's order */
        uint8_t v[PX_NBLK];
        ui_order_fix();
        const int n = ui_vis(v);
#if PX_BASS
        if (PX_BASS_UI) {                              /* the preset's VOL, the pedals on the board, the +; round */
            uint8_t f[PX_NBLK];
            const int m = bp_vis(v);
            bp_focus(v, m);
            const int last = m - 1 + (bp_free(f) > 0);
            int to = (ui_pvol == 3 ? -2 : ui_pvol == 1 ? -1 : ui_pvol == 2 ? m : ui_vpos_of(v, m, ui_blk)) + (dd > 0 ? 1 : -1);
            if (to < -2) to = last;
            if (to > last) to = -2;
            ui_pvol = to == -2 ? 3 : to < 0 ? 1 : to >= m ? 2 : 0;
            if (!ui_pvol) ui_blk = v[to];
            (void)n;
        } else
#endif
        ui_blk = v[(ui_vpos_of(v, n, ui_blk) + n + dd) % n];
    } else if (ui_mode == M_MOVE) {                    /* the grabbed block swaps with its neighbour (a shown one) */
        uint8_t v[PX_NBLK];
#if PX_BASS
        const int n = bp_vis(v), k = ui_vpos_of(v, n, ui_blk) + (dd > 0 ? 1 : -1);   /* (past the pedals not on the board) */
#else
        const int n = ui_vis(v), k = ui_vpos_of(v, n, ui_blk) + (dd > 0 ? 1 : -1);
#endif
#if PX_BASS
        if (mv_rm) { if ((dd > 0) != (mv_rm > 0)) mv_rm = 0; return; }   /* (off the board: back onto it, where it was) */
        if (k < 0 || k >= n) { mv_rm = k < 0 ? -1 : 1; return; }
#endif
        if (k >= 0 && k < n) {
            int i = ui_pos_of(ui_blk), j = ui_pos_of(v[k]);
            uint8_t t = PRESET.order[i]; PRESET.order[i] = PRESET.order[j]; PRESET.order[j] = t;
        }
#if PX_BASS
    } else if (ui_mode == M_ADD) {                     /* the pedals not on the board, round */
        uint8_t f[PX_NBLK];
        const int n = bp_free(f);
        if (n) bp_add = f[(ui_vpos_of(f, n, bp_add) + n + (dd > 0 ? 1 : -1)) % n];
#endif
    } else if (ui_mode == M_BLOCK) {                   /* v42: in the order drawn: ON (item 1) at the top, MODEL, the settings */
        int n = ui_nitems(), p = ui_item < 2u ? 1 - (int)ui_item : (int)ui_item;
#if PX_BASS_UI
        if (ui_blk == PX_B_AMP) {
            for (p = 0; p < 7 && PG_AMP[p] != ui_item; p++) { }
            ui_item = PG_AMP[(p + n + dd) % n];
            return;
        }
#endif
        p = (p + n + dd) % n;
        if (PX_BASS_UI && p == 1 && !ui_fixed() && !ui_many((int)ui_blk)) p = (p + n + dd) % n;
        ui_item = (uint32_t)(p < 2 ? 1 - p : p);
    } else if (ui_mode == M_PVOL && ui_pvol == 3) {    /* INPUT: 0.24 dB a step */
        const int v = (int)px_in_trim + dd * (fast ? 5 : 1);
        px_in_trim = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    } else if (ui_mode == M_PVOL) {                    /* the preset's level: 50 = 0 dB, 0.3 dB a step */
        int v = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] + dd * (fast ? 5 : 1);
        PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    } else if (ui_mode == M_EDIT) {
        const int k = ui_k_of(ui_item);
        if (ui_item == 0u && k < 0) {
            int nt = px_ntypes((int)ui_blk);
            for (int i = 0; i < nt; i++) {             /* (past the types not offered) */
                PRESET.type[ui_blk] = (uint8_t)((PRESET.type[ui_blk] + nt + dd) % nt);
                if (px_type_shown((int)ui_blk, PRESET.type[ui_blk])) break;
            }
        } else if (k >= 0) {
            int t = PRESET.type[ui_blk], ln = ui_list_n((int)ui_blk, t, k);
            if (ln) {                                  /* one filled item a detent, at any speed; it stops at the ends */
                char nm[12];
                for (int i = ui_list_of((int)ui_blk, PRESET.p[ui_blk][k]) + dd; i >= 0 && i < ln; i += dd)
                    if (ui_list_name((int)ui_blk, i, nm)) { PRESET.p[ui_blk][k] = (uint8_t)ui_list_val((int)ui_blk, i); break; }
                return;
            }
            if (ui_g7()) px_g7_init(&PRESET);
            uint8_t *pv = ui_pv(k);
            const int eq = PX_BASS_UI && ui_blk == PX_B_EQ;   /* the EQ's graph: 2 a detent, 6 turned fast (a point crosses in ~20) */
            int v = *pv + dd * (eq ? (fast ? 6 : 2) : (fast ? 5 : 1));
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            *pv = (uint8_t)v;
        }
    }
}
static void ui_push(void)
{
#if PX_BASS
    if (ui_mode == M_MOVE && mv_rm) {                  /* v49: taken off the board, and off; + puts it back, its settings and its place kept */
        uint8_t v[PX_NBLK];
        const uint32_t b = ui_blk;
        ui_move_cancel();
        int n = bp_vis(v);
        const int at = ui_vpos_of(v, n, b);
        PRESET.on[b] = 0; bp_was &= ~(1u << b); bp_keep &= ~(1u << b);
        n = bp_vis(v);
        if (n) ui_blk = v[at < n ? at : n - 1]; else ui_pvol = 2;
        return;
    }
#endif
    if (ui_mode == M_MOVE) { ui_move_drop(); return; }
    if (ui_mode == M_PVOL) { ui_mode = M_CHAIN; return; }
#if PX_BASS
    if (ui_mode == M_ADD) { PRESET.on[bp_add] = 1; ui_blk = bp_add; ui_pvol = 0; ui_mode = M_CHAIN; return; }   /* on the board, and on */
    if (ui_mode == M_CHAIN && ui_pvol == 2) {
        uint8_t f[PX_NBLK];
        if (bp_free(f)) { bp_add = f[0]; ui_mode = M_ADD; }
        return;
    }
#endif
    if (ui_mode == M_CHAIN && ui_pvol) { ui_mode = M_PVOL; return; }
    if (ui_mode == M_CHAIN) { ui_mode = M_BLOCK; ui_item = PX_BASS_UI && !PRESET.on[ui_blk] ? 1u : 0u; }   /* (one that is off: on its ON, PUSH again) */
    else if (ui_mode == M_BLOCK) {
        if (ui_item == 1u) PRESET.on[ui_blk] ^= 1u;
        else { ui_mode = M_EDIT; ui_sub = 0; }
    } else ui_mode = M_BLOCK;
}
static void ui_home(void) { if (ui_mode == M_MOVE) ui_move_cancel(); ui_mode = M_CHAIN; ui_item = 0; }

/* ===================================================== save page ======== */
/* hold PUSH: SAVE. KNOB picks the slot (01..52, then "FACTORY": this slot back to its factory preset), PUSH saves,
 * HOME cancels. Saving to another slot copies the sound there and moves to it. */
#define SV_FACTORY 52u
static uint32_t sv_dest, sv_shown = ~0u;
static void save_page(void)            /* the SAVE page drawn, its slot kept (back from NAME) */
{
    ui_mode = M_SAVE; sv_shown = ~0u;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    ft_box(8, 4, 232, "SAVE PRESET", &FT_MD, BLK, UI_ACC, 0);
    ft_box(0, 40, 240, PRESET.name, &FT_MD, UI_TXT, UI_BG, 1);
    lcd_rect(20, 70, 200, 1, C_LINE);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
}
static void save_open(void) { sv_dest = cur_preset; save_page(); }
static void save_draw(void)
{
    if (sv_shown == sv_dest) return;
    sv_shown = sv_dest;
    char b[20];
    int restore = sv_dest == SV_FACTORY, can = !restore || st_saved(cur_preset);   /* (v42: nothing to restore: PUSH does nothing) */
    ft_box(0, F_Y + 3u, 240, !can ? "KNOB: SLOT   HOME: NO" : restore ? "PUSH: RESTORE   HOME: NO" : "KNOB: SLOT  PUSH: SAVE  HOME: NO", &FT_SM, UI_DIM, UI_PANEL, 1);
    ft_box(0, 186, 240, restore ? "" : "FX: RENAME", &FT_SM, UI_DIM, UI_BG, 1);   /* (OpenPocket Bass: the pedal renames) */
    if (restore) {
        ft_box(0, 82, 240, "", &FT_XL, UI_ACC, UI_BG, 1);
        ft_box(0, 132, 240, "RESTORE FACTORY", &FT_MD, UI_TXT, UI_BG, 1);
        b[0] = 'S'; b[1] = 'L'; b[2] = 'O'; b[3] = 'T'; b[4] = ' ';
        b[5] = (char)('0' + (cur_preset + 1u) / 10u); b[6] = (char)('0' + (cur_preset + 1u) % 10u); b[7] = 0;
        ft_box(0, 160, 240, can ? b : "ALREADY THE FACTORY SOUND", &FT_SM, UI_DIM, UI_BG, 1);
        return;
    }
    px_preset_t d;
    st_get(sv_dest, &d);
    b[0] = (char)('0' + (sv_dest + 1u) / 10u); b[1] = (char)('0' + (sv_dest + 1u) % 10u); b[2] = 0;
    ft_box(0, 82, 240, b, &FT_XL, UI_ACC, UI_BG, 1);
    ft_box(0, 132, 240, sv_dest == cur_preset ? "THIS SLOT" : "REPLACES", &FT_MD, sv_dest == cur_preset ? UI_TXT : UI_DIM, UI_BG, 1);
    ft_box(0, 160, 240, sv_dest == cur_preset ? "" : d.name, &FT_SM, UI_TXT, UI_BG, 1);
}
static void save_close(void)
{
    ui_mode = M_CHAIN; ui_item = 0;
    lcd_rect(0, 0, 240, 240, UI_BG);
    uc.screen = -1;
    ui_invalidate();
}
static void save_knob(int dd)
{
    sv_dest = (sv_dest + SV_FACTORY + 1u + (uint32_t)(dd > 0 ? 1 : SV_FACTORY)) % (SV_FACTORY + 1u);
}
static void save_confirm(void)
{
    int rc;
    if (sv_dest == SV_FACTORY && !st_saved(cur_preset)) return;
    ft_box(0, 186, 240, "SAVING...", &FT_MD, UI_ACC, UI_BG, 1);
    if (sv_dest == SV_FACTORY) { rc = st_reset(cur_preset); }
    else { rc = st_save(sv_dest, &PRESET); if (!rc) cur_preset = sv_dest; }
    st_gen++;
    if (!rc) load_preset(cur_preset);
    {
        char b[16] = "ERROR -";
        if (rc) { b[7] = (char)('0' + (uint32_t)(-rc) % 10u); b[8] = 0; }
        ft_box(0, 186, 240, rc ? b : "SAVED", &FT_MD, rc ? RED : GRN, UI_BG, 1);
    }
    for (int i = 0; i < 7; i++) { fm1_wdt_feed(); fm1_delay_ms(100); }
    save_close();
}
/* ===================================================== NAME page ======== */
/* OpenPocket Bass: FX on the SAVE page renames the preset on the pedal. KNOB moves along the 13 letters and OK; PUSH on a
 * letter picks it (the KNOB then changes it, PUSH again keeps it); PUSH on OK takes the name back to SAVE; HOME leaves it
 * as it was. The name is saved with the preset (PUSH on SAVE). */
#define NM_LEN 13
static const char NM_SET[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+&#/.!";
static char nm_old[14];
static int nm_at, nm_ed, nm_drawn;
static int nm_idx(char c) { for (int i = 0; NM_SET[i]; i++) if (NM_SET[i] == c) return i; return 0; }
static void name_open(void)
{
    ui_mode = M_NAME; nm_at = 0; nm_ed = 0; nm_drawn = 0;
    for (int i = 0; i < 14; i++) nm_old[i] = PRESET.name[i];
    for (int i = 0; i < NM_LEN; i++) {                 /* letters the set has not (lower case...) become theirs or a space */
        char c = PRESET.name[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (!c) { for (int j = i; j < NM_LEN; j++) PRESET.name[j] = ' '; break; }
        PRESET.name[i] = NM_SET[nm_idx(c)];
    }
    PRESET.name[NM_LEN] = 0;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    ft_box(8, 4, 232, "PRESET NAME", &FT_MD, BLK, UI_ACC, 0);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
}
static void name_draw(void)
{
    static int last_at = -1, last_ed = -1;
    static char last[14];
    const int full = !nm_drawn;
    for (int i = 0; i < NM_LEN; i++) {                 /* 13 cells of 17 px */
        const int sel = i == nm_at, was = i == last_at;
        if (!full && last[i] == PRESET.name[i] && sel == was && (!sel || nm_ed == last_ed)) continue;
        const uint32_t x = 9u + (uint32_t)i * 17u;
        const uint16_t bg = sel ? (nm_ed ? UI_ACC : C_CARD) : UI_BG;
        char c[2] = {PRESET.name[i], 0};
        ui_rbox(x, 86, 16, 26, 3, bg, UI_BG);
        ft_box(x + 1u, 91, 14, c[0] == ' ' ? "" : c, &FT_SM, sel && nm_ed ? BLK : UI_TXT, bg, 1);
        lcd_rect(x + 2u, 115, 12, 2, sel ? (nm_ed ? UI_ACC : WHT) : (c[0] == ' ' ? C_LINE : UI_BG));
    }
    int chg = full;                                    /* the whole name, as PLAY shows it */
    for (int i = 0; i < 14; i++) if (last[i] != PRESET.name[i]) chg = 1;
    if (chg) ft_box(0, 44, 240, PRESET.name, &FT_MD, UI_TXT, UI_BG, 1);
    if (full || (nm_at == NM_LEN) != (last_at == NM_LEN)) {
        const int sel = nm_at == NM_LEN;
        ui_rbox(80, 140, 80, 34, 6, sel ? UI_ACC : C_CARD, UI_BG);
        ft_box(84, 145, 72, "OK", &FT_MD, sel ? BLK : UI_TXT, sel ? UI_ACC : C_CARD, 1);
    }
    if (full || nm_ed != last_ed || (nm_at == NM_LEN) != (last_at == NM_LEN))
        ft_box(0, F_Y + 3u, 240, nm_ed ? "KNOB: LETTER   PUSH: KEEP" : nm_at == NM_LEN ? "PUSH: DONE   HOME: CANCEL"
               : "KNOB: MOVE  PUSH: EDIT  HOME: NO", &FT_SM, UI_DIM, UI_PANEL, 1);
    for (int i = 0; i < 14; i++) last[i] = PRESET.name[i];
    last_at = nm_at; last_ed = nm_ed; nm_drawn = 1;
}
static void name_knob(int dd)
{
    if (nm_ed) {
        const int n = (int)sizeof NM_SET - 1, k = (nm_idx(PRESET.name[nm_at]) + n + (dd > 0 ? 1 : -1)) % n;
        PRESET.name[nm_at] = NM_SET[k];
    } else {
        nm_at += dd > 0 ? 1 : -1;
        if (nm_at < 0) nm_at = 0;
        if (nm_at > NM_LEN) nm_at = NM_LEN;
    }
}
static void name_done(int keep)
{
    if (keep) {                                        /* the spaces at the end dropped */
        int e = NM_LEN;
        while (e > 0 && PRESET.name[e - 1] == ' ') e--;
        for (int i = e; i < 14; i++) PRESET.name[i] = 0;
        if (!e) { PRESET.name[0] = '-'; }
    } else for (int i = 0; i < 14; i++) PRESET.name[i] = nm_old[i];
    save_page();
}
static void name_push(void)
{
    if (nm_at == NM_LEN) name_done(1);
    else nm_ed = !nm_ed;
}

/* ===================================================== MIDI page ======== */
/* hold FX: the MIDI settings (docs/MIDI.md). KNOB changes the selected row, PUSH moves to the next row and, after the
 * last one, leaves; HOME leaves. The settings are saved (a flash write, as SAVE) only if something changed.
 * v42: a fourth row, USB AUDIO (docs/USB-AUDIO.md): the row shows mi_ua, and the setting (px_ua_on) follows only on
 * leaving, because a change takes the pedal off USB for a second. */
#if OP_UAUDIO
enum { MI_CHAN, MI_SEND, MI_CLOCK, MI_UAUDIO, MI_ROWS };
#else
enum { MI_CHAN, MI_SEND, MI_CLOCK, MI_ROWS };
#endif
static uint32_t mi_row, mi_shown_hash = ~0u;
static uint8_t mi_orig, mi_ua;
static void midi_persist(void);                 /* openpocket.c: writes the settings to the store */
static void midi_open(void)
{
    ui_mode = M_MIDI; mi_row = 0; mi_shown_hash = ~0u; mi_orig = px_midi_cfg_pack(&mid_cfg); mi_ua = px_ua_on;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    ft_box(8, 4, 232, "MIDI", &FT_MD, BLK, UI_ACC, 0);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, "KNOB: SET   PUSH: NEXT   HOME: OK", &FT_SM, UI_DIM, UI_PANEL, 1);
}
static void midi_draw(void)
{
    uint32_t h = mi_row | (uint32_t)px_midi_cfg_pack(&mid_cfg) << 4 | (uint32_t)mid_usb_up << 12 |
                 (uint32_t)mid_last[0] << 13 | (uint32_t)mid_last[1] << 16 | (uint32_t)mid_last[2] << 23 | (uint32_t)mi_ua << 31;
    h ^= (uint32_t)mid_c1_off * 0x27D4EB2Fu;
    if (h == mi_shown_hash) return;
    mi_shown_hash = h;
#if OP_UAUDIO
    static const char *const NAME[MI_ROWS] = {"CHANNEL", "SEND", "CLOCK > DELAY", "USB AUDIO"};
#else
    static const char *const NAME[MI_ROWS] = {"CHANNEL", "SEND", "CLOCK > DELAY"};
#endif
    char v[MI_ROWS][8];
    if (mid_cfg.chan) { v[0][0] = (char)(mid_cfg.chan >= 10 ? '0' + mid_cfg.chan / 10 : ' '); v[0][1] = (char)('0' + mid_cfg.chan % 10); v[0][2] = 0; }
    else { v[0][0] = 'O'; v[0][1] = 'M'; v[0][2] = 'N'; v[0][3] = 'I'; v[0][4] = 0; }
    v[1][0] = v[2][0] = 0;
    b_str(v[1], mid_cfg.send ? "ON" : "OFF");
    b_str(v[2], mid_cfg.clock ? "ON" : "OFF");
#if OP_UAUDIO
    v[MI_UAUDIO][0] = 0;
    b_str(v[MI_UAUDIO], mi_ua ? "ON" : "OFF");
#endif
    for (uint32_t r = 0; r < MI_ROWS; r++) {       /* (v42: four rows of 30 px; three of 36 before) */
        uint32_t y = 36u + r * 30u;
        uint16_t bg = r == mi_row ? C_CARD : UI_BG;
        lcd_rect(0, y, 240, 28, bg);
        ft_box(8, y + 6u, 130, NAME[r], &FT_SM, r == mi_row ? UI_TXT : UI_DIM, bg, 0);
        ft_box(140, y + 2u, 92, v[r], &FT_MD, r == mi_row ? UI_ACC : UI_TXT, bg, 2);
    }
    ft_box(0, 162, 240, mid_usb_up ? "USB: HOST CONNECTED" : "USB: NO HOST", &FT_SM, mid_usb_up ? GRN : UI_DIM, UI_BG, 1);
    char l[24]; l[0] = 0;
    if (mid_last[0] == PXM_PC) { b_str(l, "LAST: PC "); b_num(l, mid_last[1] + 1u); }
    else if (mid_last[0] == PXM_CC) { b_str(l, "LAST: CC "); b_num(l, mid_last[1]); b_str(l, " = "); b_num(l, mid_last[2]); }
    else b_str(l, "LAST: NONE");
    ft_box(0, 186, 240, l, &FT_SM, UI_TXT, UI_BG, 1);
    /* v41: the second core retired (one core left until a power cycle: presets that need both go to BYP), and why */
    char c[32]; c[0] = 0;
    if (mid_c1_off) {
        static const char *const WHY[] = {"", "MISREAD", "LATE", "UNTIL POWER-OFF", "FAULT", "SILENT"};
        b_str(c, "CORE 2 OFF: "); b_str(c, mid_c1_off <= 5u ? WHY[mid_c1_off] : "?");
    }
    ft_box(0, 204, 240, c, &FT_SM, RED, UI_BG, 1);
}
static void midi_close(void)
{
    ui_mode = M_CHAIN; ui_item = 0;
    if (px_midi_cfg_pack(&mid_cfg) != mi_orig || mi_ua != px_ua_on) { px_ua_on = mi_ua; midi_persist(); }
    lcd_rect(0, 0, 240, 240, UI_BG);
    uc.screen = -1;
    ui_invalidate();
}
static void midi_knob(int dd)
{
    if (mi_row == MI_CHAN) mid_cfg.chan = (uint8_t)((mid_cfg.chan + 17u + (uint32_t)(dd > 0 ? 1 : 16)) % 17u);
    else if (mi_row == MI_SEND) mid_cfg.send ^= 1u;
    else if (mi_row == MI_CLOCK) mid_cfg.clock ^= 1u;
    else mi_ua ^= 1u;
}
static void midi_push(void) { if (++mi_row >= MI_ROWS) midi_close(); }

/* v42: one unsaved edit survives a preset change by foot or from the list: stepping away keeps it, coming back to its slot
 * gives it back (still EDITED). An edit elsewhere takes its place; it is dropped if its slot was saved over meanwhile. */
static px_preset_t ui_kept;
static uint32_t ui_kept_slot = ~0u, ui_kept_sum;     /* (the sum of what the slot held when the edit was kept) */
static uint32_t ui_sum(const px_preset_t *p)
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < sizeof *p; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}
static void ui_goto(uint32_t n)
{
    if (ui_dirty()) { ui_kept = PRESET; ui_kept_slot = cur_preset; ui_kept_sum = ui_sum(&ui_ref); }
    cur_preset = n;
    load_preset(n);
    if (ui_kept_slot == n) {
        if (ui_sum(&PRESET) == ui_kept_sum) PRESET = ui_kept;
        ui_kept_slot = ~0u;
    }
}
static int ui_stepped;                 /* the last footswitch's step (+1, -1; 0: none): both footswitches take it back */
static void ui_preset_step(int dd)
{
    int n = px_preset_count();
    ui_goto((uint32_t)(((int)cur_preset + n + dd) % n));
    ui_stepped = dd;
    if (ui_mode == M_PVOL) ui_mode = M_CHAIN;        /* (the knob must not go on setting the volume, of another preset now) */
    if (ui_pvol == 2) ui_pvol = 0;                   /* (nor stay on the + of another board) */
    if (UI_PAGE || ui_mode == M_LIST) { ui_mode = M_CHAIN; ui_item = 0; }   /* a footswitch on a block page goes back to PLAY, where the preset shows */
}
/* the FX button's blocks (the FX light follows them: px_lights.h) */
static const uint8_t UI_FXB[7] = {PX_B_DRIVE, PX_B_SFX, PX_B_SYN, PX_B_PITCH, PX_B_COMP, PX_B_GATE, PX_B_EQ};
static int ui_is_fx(uint32_t b) { for (int i = 0; i < 7; i++) if (UI_FXB[i] == b) return px_block_used((int)b); return 0; }
static void ui_fx_cycle(void)          /* FX: the next of its blocks along the preset's chain, as the tiles read (v42), else the first */
{
    ui_order_fix();
    ui_pvol = 0;
    int from = ui_is_fx(ui_blk) ? ui_pos_of(ui_blk) + 1 : 0;
    for (int i = 0; i < PX_NBLK; i++) {
        uint32_t b = PRESET.order[(from + i) % PX_NBLK];
        if (ui_is_fx(b)) { ui_blk = b; break; }
    }
    ui_mode = M_BLOCK; ui_item = 0;
}

/* ===================================================== preset list ======== */
/* v42: HOME on PLAY: the knob browses the presets by name without loading them, PUSH loads the one in the middle, HOME goes
 * back. The playing preset's number is amber. */
#define LS_Y0  38u
#define LS_ROW 36u
static uint32_t ls_at, ls_shown = ~0u;
static void list_open(void)
{
    ui_mode = M_LIST; ls_at = cur_preset; ls_shown = ~0u;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    ft_box(8, 4, 232, "PRESETS", &FT_MD, BLK, UI_ACC, 0);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, "KNOB: PRESET   PUSH: LOAD", &FT_SM, UI_DIM, UI_PANEL, 1);
    uc.screen = -1;
}
static void list_draw(void)
{
    uint32_t key = ls_at | cur_preset << 8 | st_gen << 16;
    if (key == ls_shown) return;
    ls_shown = key;
    int n = px_preset_count();
    for (uint32_t r = 0; r < 5u; r++) {
        uint32_t k = (uint32_t)(((int)ls_at + n + (int)r - 2) % n), y = LS_Y0 + r * LS_ROW;
        int sel = r == 2u;
        uint16_t bg = sel ? C_CARD : UI_BG;
        px_preset_t q;
        char b[4];
        st_get(k, &q);
        b[0] = (char)('0' + (k + 1u) / 10u); b[1] = (char)('0' + (k + 1u) % 10u); b[2] = 0;
        ui_rbox(4, y, 232, LS_ROW - 2u, 5, bg, UI_BG);
        if (sel) lcd_rect(4, y + 10u, 3, 14, UI_ACC);
        ft_box(12, y + 5u, 40, b, &FT_MD, k == cur_preset ? UI_ACC : sel ? UI_TXT : UI_DIM, bg, 0);
        ft_box(52, y + 5u, 180, q.name, &FT_MD, sel ? WHT : UI_DIM, bg, 0);
    }
}
static void list_knob(int dd) { int n = px_preset_count(); ls_at = (uint32_t)(((int)ls_at + n + dd) % n); }
static void list_close(void) { ui_mode = M_CHAIN; ui_item = 0; uc.screen = -1; ui_invalidate(); }
static void list_load(void) { if (ls_at != cur_preset) ui_goto(ls_at); list_close(); }

/* ===================================================== tuner ======== */
/* v42: the tuner only; the readings for a photo are on the diagnostics page, HOME held on past the tuner */
static const char *NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static int tn_last_note = -2, tn_last_x = -1, tn_last_c = 1000, tn_last_dir = 2;
#define TN_BAR_Y 172u
static void tuner_open(void)
{
    ui_mode = M_TUNER;
    a_tmute = 1;                                              /* v36: silent while tuning */
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 30, GRN);
    ft_box(8, 4, 140, "TUNER", &FT_MD, BLK, GRN, 0);
    ft_box(148, 8, 88, "A = 440", &FT_SM, BLK, GRN, 2);
    ui_rbox(18, TN_BAR_Y - 2u, 204, 14, 5, C_BAR, UI_BG);
    lcd_rect(110, TN_BAR_Y - 2u, 20, 14, ui_dark(GRN));
    lcd_rect(119, TN_BAR_Y - 10u, 2, 30, UI_TXT);
    ft_box(10, TN_BAR_Y + 18u, 40, "-50", &FT_SM, UI_DIM, UI_BG, 1);
    ft_box(100, TN_BAR_Y + 18u, 40, "0", &FT_SM, UI_DIM, UI_BG, 1);
    ft_box(190, TN_BAR_Y + 18u, 40, "+50", &FT_SM, UI_DIM, UI_BG, 1);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, "FX: DIAGNOSTICS   OTHERS: EXIT", &FT_SM, UI_DIM, UI_PANEL, 1);
    tn_last_note = -2; tn_last_x = -1; tn_last_c = 1000; tn_last_dir = 2;
}
static void tuner_close(void) { a_tmute = 0; ui_mode = M_CHAIN; lcd_rect(0, 0, 240, 240, UI_BG); uc.screen = -1; ui_invalidate(); }
static void tuner_draw(float hz)       /* hz <= 0: no note */
{
    int note = -1, c = 0; float cents = 0.0f;
    if (hz > 20.0f) {
        float st = 12.0f * logf(hz / 440.0f) * 1.44269504f;   /* semitones from A4 = 440 Hz */
        int r = (int)(st + (st >= 0 ? 0.5f : -0.5f));
        cents = (st - (float)r) * 100.0f;
        note = ((r % 12) + 12 + 9) % 12;                      /* A = 9 */
        c = (int)(cents + (cents >= 0 ? 0.5f : -0.5f));
    }
    int ok = (note >= 0 && c > -5 && c < 5);
    if (note != tn_last_note || (note >= 0 && (ok != (tn_last_c > -5 && tn_last_c < 5)))) {
        ft_box(56, 60, 128, note < 0 ? "-" : NOTE_N[note], &FT_LG, note < 0 ? UI_DIM : (ok ? GRN : UI_TXT), UI_BG, 1);
        tn_last_note = note;
    }
    int dir = note < 0 || ok ? 0 : c < 0 ? -1 : 1;           /* which way to turn: an arrow toward in tune, on the side the note is */
    if (dir != tn_last_dir) {
        ft_box(10, 76, 46, dir < 0 ? ">>" : "", &FT_MD, UI_ACC, UI_BG, 1);
        ft_box(184, 76, 46, dir > 0 ? "<<" : "", &FT_MD, UI_ACC, UI_BG, 1);
        tn_last_dir = dir;
    }
    if (c != tn_last_c || note < 0) {
        char b[8] = "";
        if (note >= 0) { int a = c < 0 ? -c : c; b[0] = (char)(c < 0 ? '-' : '+'); num3(b + 1, (uint32_t)a); }
        int i = 0; while (b[i]) i++;
        if (note >= 0) { b[i++] = ' '; b[i++] = 'c'; b[i++] = 't'; b[i] = 0; }
        ft_box(60, 128, 120, b, &FT_MD, ok ? GRN : UI_TXT, UI_BG, 1);
        tn_last_c = note < 0 ? 1000 : c;
    }
    int x = -1;
    if (note >= 0) { x = 120 + c * 2; if (x < 22) x = 22; if (x > 216) x = 216; }
    if (x != tn_last_x) {                                     /* needle: erase the old one, draw the new one */
        if (tn_last_x >= 0) {
            uint16_t under = (tn_last_x >= 108 && tn_last_x <= 132) ? ui_dark(GRN) : C_BAR;
            lcd_rect((uint32_t)tn_last_x - 3u, TN_BAR_Y - 2u, 7, 14, under);
            if (tn_last_x >= 107 && tn_last_x <= 133) { lcd_rect(110, TN_BAR_Y - 2u, 20, 14, ui_dark(GRN)); }
            lcd_rect(119, TN_BAR_Y - 10u, 2, 30, UI_TXT);
        }
        if (x >= 0) lcd_rect((uint32_t)x - 3u, TN_BAR_Y - 2u, 7, 14, (x >= 110 && x <= 130) ? GRN : UI_ACC);
        tn_last_x = x;
    }
}

/* ===================================================== diagnostics ======== */
/* v42 (on the tuner page before): what a bug report needs a photo of, as pictures with every figure written beside them.
 * HOME held on past the tuner; the knob turns the page (1: the DSP, 2: input and power); any control leaves. The sound
 * plays. Colours: green, amber above UI_LOAD_HIGH, red when a block ran late or the effects are bypassed. */
#define DG_X   8u
#define DG_W   228u
#define DG_BLK 4                       /* the blocks shown in "CPU PER BLOCK": the costliest, the first one highlighted */
static uint32_t dg_page, dg_hash[4], dg_clip_seen, dg_clip_hold;
static uint16_t dg_col(uint32_t pct, int bad) { return bad ? RED : pct > UI_LOAD_HIGH ? UI_ACC : GRN; }
static uint32_t dg_w(uint32_t v, uint32_t full, uint32_t w) { return v >= full ? w : v * w / full; }
/* a bar of w px for v of full, and a white tick at tick (0: none) with 2 px above and below it */
static void dg_bar(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t v, uint32_t full, uint16_t col, uint32_t tick)
{
    uint32_t f = dg_w(v, full, w);
    lcd_rect(x, y - 2u, w, 2, UI_BG); lcd_rect(x, y + h, w, 2, UI_BG);
    if (f) lcd_rect(x, y, f, h, col);
    if (f < w) lcd_rect(x + f, y, w - f, h, C_BAR);
    if (tick) { uint32_t t = dg_w(tick, full, w); lcd_rect(x + (t ? t - 1u : 0u), y - 2u, 2, h + 4u, WHT); }
}
static void dg_chip(uint32_t x, uint32_t y, uint32_t w, const char *s, uint16_t col)   /* a counter: its text on a dark chip */
{
    ui_rbox(x, y, w, 18, 4, C_CARD, UI_BG);
    ft_box(x + 3u, y + 2u, w - 6u, s, &FT_SM, col, C_CARD, 1);
}
static int dg_top(uint8_t *idx, int n)  /* the costliest blocks (a_pf; PX_NBLK = the NAM network), most first: how many */
{
    uint8_t used[PX_NBLK + 1] = {0};
    int c = 0;
    for (; c < n; c++) {
        int best = -1;
        for (int k = 0; k <= PX_NBLK; k++) if (!used[k] && a_pf[k] && (best < 0 || a_pf[k] > a_pf[best])) best = k;
        if (best < 0) break;
        used[best] = 1; idx[c] = (uint8_t)best;
    }
    return c;
}
static void dg_pct(char *b, const char *label, uint32_t v) { b[0] = 0; b_str(b, label); b_num(b, v > 999u ? 999u : v); b_str(b, "%"); }
static int dg_changed(int k, uint32_t h) { if (h == dg_hash[k]) return 0; dg_hash[k] = h; return 1; }
static uint32_t dg_mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static void diag_dsp(void)             /* page 1: the load against the guard, each core, the counters, the CPU per block */
{
    static const char *const CORES[3] = {"C0", "C1", "2C"};
    uint32_t late = (uint32_t)bat_raw[2], clip = (uint32_t)bat_raw[3], pk = (uint32_t)bat_raw[4];
    int bad = ui_dg.late || ui_dg.bypass;
    uint16_t c = dg_col(ui_dg.load, bad);
    char b[32];
    uint32_t h = 2166136261u;
    h = dg_mix(h, ui_dg.load); h = dg_mix(h, ui_dg.peak); h = dg_mix(h, ui_dg.cores); h = dg_mix(h, ui_dg.guard); h = dg_mix(h, (uint32_t)bad); h = dg_mix(h, ui_dg.hz);
    if (dg_changed(0, h)) {
        dg_pct(b, "DSP ", ui_dg.load);
        ft_box(DG_X, 34, 120, b, &FT_MD, c, UI_BG, 0);
        dg_pct(b, "PEAK ", ui_dg.peak);
        ft_box(128, 38, 104, b, &FT_SM, UI_TXT, UI_BG, 2);
        dg_bar(10, 60, 220, 6, ui_dg.load, 100, c, ui_dg.guard);
        b[0] = 0; if (!ui_dg.hz) b_str(b, "CORES "); b_str(b, CORES[ui_dg.cores < 3u ? ui_dg.cores : 0u]);
        if (ui_dg.hz) { b_str(b, "  "); b_num(b, (ui_dg.hz + 500u) / 1000u); b_str(b, "K"); }
        ft_box(DG_X, 70, 80, b, &FT_SM, UI_TXT, UI_BG, 0);
        dg_pct(b, "GUARD ", ui_dg.guard);
        ft_box(152, 70, 80, b, &FT_SM, UI_DIM, UI_BG, 2);
    }
    h = 2166136261u;
    for (int k = 0; k < 2; k++) h = dg_mix(h, ui_dg.cl[k]);
    h = dg_mix(h, ui_dg.split); h = dg_mix(h, ui_dg.guard);
    if (dg_changed(1, h)) {
        for (uint32_t k = 0; k < 2u; k++) {                  /* each core (with the layer split; else "--") */
            uint32_t y = 88u + k * 16u;
            b[0] = 0; b_str(b, k ? "CPU1 " : "CPU0 ");
            if (ui_dg.split) { b_num(b, ui_dg.cl[k]); b_str(b, "%"); } else b_str(b, "--");
            ft_box(DG_X, y, 78, b, &FT_SM, ui_dg.split ? UI_TXT : UI_DIM, UI_BG, 0);
            dg_bar(88, y + 5u, 144, 6, ui_dg.split ? ui_dg.cl[k] : 0u, 100, dg_col(ui_dg.cl[k], 0), ui_dg.guard);
        }
    }
    h = dg_mix(dg_mix(dg_mix(dg_mix(2166136261u, late), clip), pk), ui_dg.bypass);
    if (dg_changed(2, h)) {                                /* the counters since boot, red (or amber) once not zero */
        dg_pct(b, "PK ", pk);                              /* (the highest block load since boot) */
        ft_box(88, 70, 64, b, &FT_SM, dg_col(pk, pk >= 100u), UI_BG, 1);
        b[0] = 0; b_str(b, "LATE "); b_num(b, late > 9999u ? 9999u : late); dg_chip(2, 122, 76, b, late ? RED : GRN);
        b[0] = 0; b_str(b, "CLIP "); b_num(b, clip > 9999u ? 9999u : clip); dg_chip(79, 122, 76, b, clip ? UI_ACC : GRN);
        dg_chip(156, 122, 82, ui_dg.bypass ? "BYPASS ON" : "BYPASS OFF", ui_dg.bypass ? RED : GRN);
    }
    uint8_t top[DG_BLK];
    int n = dg_top(top, DG_BLK);
    h = dg_mix(2166136261u, a_wcut);
    for (int i = 0; i < n; i++) h = dg_mix(dg_mix(h, top[i]), a_pf[top[i]]);
    if (dg_changed(3, dg_mix(h, (uint32_t)n))) {
        ft_box(DG_X, 143, 140, "CPU PER BLOCK %", &FT_SM, UI_DIM, UI_BG, 0);
        b[0] = 0;
        if (a_wcut) { b_str(b, "CUT "); b_num(b, a_wcut > 9999u ? 9999u : a_wcut); }   /* v39: wet blocks cut short */
        ft_box(148, 143, 84, b, &FT_SM, RED, UI_BG, 2);
        for (int i = 0; i < DG_BLK; i++) {                   /* sorted, the heaviest in amber */
            uint32_t y = 160u + (uint32_t)i * 15u;
            if (i >= n) { lcd_rect(0, y, 240, 15, UI_BG); continue; }
            const char *l = top[i] == PX_NBLK ? "NAM" : px_block_label(top[i]);
            ft_box(DG_X, y, 42, l, &FT_SM, i ? UI_TXT : WHT, UI_BG, 0);
            dg_bar(52, y + 5u, 148, 5, a_pf[top[i]], 100, i ? UI_DIM : UI_ACC, 0);
            b[0] = 0; b_num(b, a_pf[top[i]]);
            ft_box(202, y, 34, b, &FT_SM, i ? UI_TXT : UI_ACC, UI_BG, 2);
        }
    }
}
#define DG_DB_MIN 90                    /* the input meters: -90 dB to full scale; the last 3 dB are the clip zone */
static int r_str(char *b, int32_t v) { if (v < 0) { b[0] = '-'; b[1] = '-'; return 2; } char t[8]; t[0] = 0; b_num(t, (uint32_t)v); int i = 0; while (t[i]) { b[i] = t[i]; i++; } return i; }
static void diag_power(void)           /* page 2: the input levels, the output's soft clip, the battery, the raw readings */
{
    char b[40];
    int lv[2] = {a_level_db(0), a_level_db(1)};
    uint32_t clip = (uint32_t)bat_raw[3];
    if (clip != dg_clip_seen) { dg_clip_seen = clip; dg_clip_hold = 20u; }   /* lit for 20 draws (2 s) after a clip */
    else if (dg_clip_hold) dg_clip_hold--;
    uint32_t h = dg_mix(dg_mix(2166136261u, (uint32_t)lv[0]), (uint32_t)lv[1]);
    if (dg_changed(0, h)) {
        for (int ch = 0; ch < 2; ch++) {                     /* "L -62 DB" and a meter: green, amber above -18, red above -6 */
            uint32_t y = 54u + (uint32_t)ch * 18u;
            int v = lv[ch] < -DG_DB_MIN ? -DG_DB_MIN : lv[ch] > 0 ? 0 : lv[ch];
            b[0] = 0; b_str(b, ch ? "R " : "L ");
            if (lv[ch] <= -199) b_str(b, "---"); else { if (lv[ch] < 0) b_str(b, "-"); b_num(b, (uint32_t)(lv[ch] < 0 ? -lv[ch] : lv[ch])); }
            b_str(b, " DB");
            ft_box(DG_X, y, 74, b, &FT_SM, UI_TXT, UI_BG, 0);
            uint32_t w = 150u, zone = w * 3u / DG_DB_MIN, f = dg_w((uint32_t)(v + DG_DB_MIN), DG_DB_MIN, w);
            lcd_rect(82, y + 2u, w, 2, UI_BG); lcd_rect(82, y + 12u, w, 2, UI_BG);
            if (f) lcd_rect(82, y + 4u, f, 8, v > -6 ? RED : v > -18 ? UI_ACC : GRN);
            if (f < w - zone) lcd_rect(82 + f, y + 4u, w - zone - f, 8, C_BAR);
            if (f < w) { uint32_t s = f > w - zone ? f : w - zone; lcd_rect(82 + s, y + 4u, w - s, 8, ui_dark(RED)); }   /* the clip zone */
        }
    }
    h = dg_mix(dg_mix(2166136261u, clip), dg_clip_hold ? 1u : 0u);
    if (dg_changed(1, h)) {                                  /* the output: a marker lit while it reaches the soft clipper */
        lcd_rect(DG_X, 112, 14, 14, dg_clip_hold ? RED : C_BAR);
        b[0] = 0; b_str(b, "SOFT CLIP: "); b_num(b, clip); b_str(b, " BLOCKS");
        ft_box(28, 111, 204, b, &FT_SM, dg_clip_hold ? RED : UI_TXT, UI_BG, 0);
    }
    int usb = bat_usb_mv > 4300, pct = bat_pct >= 0 ? bat_pct : bat_mv ? bat_percent(bat_mv) : -1;
    h = dg_mix(dg_mix(dg_mix(2166136261u, (uint32_t)bat_mv), (uint32_t)usb), (uint32_t)pct);
    if (dg_changed(2, h)) {                                  /* the battery: a cell, its volts, its percent (or USB) */
        uint16_t c = usb ? GRN : pct <= 15 ? RED : pct <= 30 ? UI_ACC : GRN;
        uint32_t f = pct < 0 ? 0u : (uint32_t)pct * 40u / 100u;
        lcd_rect(DG_X, 156, 46, 22, UI_TXT); lcd_rect(DG_X + 2u, 158, 42, 18, UI_BG); lcd_rect(DG_X + 46u, 162, 3, 10, UI_TXT);
        if (f) lcd_rect(DG_X + 3u, 159, f, 16, c);
        if (f < 40u) lcd_rect(DG_X + 3u + f, 159, 40u - f, 16, UI_BG);
        b[0] = 0;
        if (bat_mv) { b_num(b, (uint32_t)bat_mv / 1000u); b_str(b, "."); b_num(b, (uint32_t)bat_mv / 100u % 10u); b_num(b, (uint32_t)bat_mv / 10u % 10u); b_str(b, " V"); }
        else b_str(b, "-- V");
        ft_box(62, 156, 96, b, &FT_MD, UI_TXT, UI_BG, 0);
        b[0] = 0;
        if (usb) b_str(b, "USB"); else if (pct >= 0) { b_num(b, (uint32_t)pct); b_str(b, "%"); } else b_str(b, "--");
        ft_box(158, 160, 74, b, &FT_SM, c, UI_BG, 2);
    }
    h = dg_mix(dg_mix(dg_mix(dg_mix(2166136261u, (uint32_t)bat_raw[0]), (uint32_t)bat_raw[1]), ui_dg.c1why), ui_dg.c1stk);
    if (dg_changed(3, h)) {                                  /* the battery's raw reading (PC9) and the status bit beside it */
        int i = 0; b[0] = 0; b_str(b, "RAW  C9 "); while (b[i]) i++;
        i += r_str(b + i, bat_raw[0]); b[i] = 0; b_str(b, "  CH "); while (b[i]) i++; i += r_str(b + i, bat_raw[1]); b[i] = 0;
        ft_box(DG_X, 190, DG_W, b, &FT_SM, UI_DIM, UI_BG, 0);
        b[0] = 0;
        if (ui_dg.crash) {                                   /* v50: "CRASH 6 0200A1B4 02003C10": vector, PC, return address */
            static const char X[] = "0123456789ABCDEF";
            b_str(b, "CRASH "); b_num(b, ui_dg.cvec); i = 0; while (b[i]) i++;
            for (int k = 0; k < 2; k++) { b[i++] = ' '; for (int s = 28; s >= 0; s -= 4) b[i++] = X[(k ? ui_dg.crets : ui_dg.cpc) >> s & 15u]; }
            b[i] = 0;
        }
        if (ui_dg.c1why) {                                   /* v51: "C2 4 0201A1B4 01C63C10 E8": the second core's */
            static const char X[] = "0123456789ABCDEF";
            b[0] = 0; b_str(b, "C2 "); b_num(b, ui_dg.c1why); i = 0; while (b[i]) i++;
            for (int k = 0; k < 2; k++) { b[i++] = ' '; for (int s = 28; s >= 0; s -= 4) b[i++] = X[(k ? ui_dg.c1rets : ui_dg.c1pc) >> s & 15u]; }
            b[i++] = ' '; b[i++] = 'E'; for (int s = 4; s >= 0; s -= 4) b[i++] = X[ui_dg.c1emu >> s & 15u];
            b[i] = 0;
        }
        ft_box(DG_X, 205, DG_W, b, &FT_SM, RED, UI_BG, 0);
        b[0] = 0; b_str(b, "C2 STACK "); b_num(b, ui_dg.c1stk);
        ft_box(132, 138, 104, b, &FT_SM, UI_DIM, UI_BG, 2);
    }
}
static void diag_frame(void)           /* the page's fixed parts */
{
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 30, UI_DIM);
    ft_box(8, 4, 150, "DIAGNOSTICS", &FT_MD, BLK, UI_DIM, 0);
    {
        char b[16]; b[0] = 0;
        b_str(b, dg_page ? "2/2" : "1/2");
#ifdef OP_VERSION
        b_str(b, "  " OP_VERSION);
#endif
        ft_box(158, 8, 78, b, &FT_SM, BLK, UI_DIM, 2);
    }
    if (dg_page) {
        ft_box(DG_X, 36, DG_W, "INPUT (DB BELOW FULL SCALE)", &FT_SM, UI_DIM, UI_BG, 0);
        ft_box(DG_X, 94, DG_W, "OUTPUT", &FT_SM, UI_DIM, UI_BG, 0);
        ft_box(DG_X, 138, 110, "BATTERY", &FT_SM, UI_DIM, UI_BG, 0);
    }
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, dg_page ? "KNOB: PAGE 1   PHOTO BOTH PAGES" : "KNOB: PAGE 2   PHOTO BOTH PAGES", &FT_SM, UI_DIM, UI_PANEL, 1);
    for (int k = 0; k < 4; k++) dg_hash[k] = ~0u;
}
static void diag_open(void)
{
    ui_mode = M_DIAG;
    a_tmute = 0;                                              /* (the sound plays: the figures are of it) */
    dg_page = 0;
    dg_clip_seen = (uint32_t)bat_raw[3]; dg_clip_hold = 0;   /* (the marker lights for a clip from now on) */
    diag_frame();
}
static void diag_turn(void) { dg_page ^= 1u; diag_frame(); }
static void diag_close(void) { ui_mode = M_CHAIN; ui_item = 0; lcd_rect(0, 0, 240, 240, UI_BG); uc.screen = -1; ui_invalidate(); }
static void diag_draw(void) { if (dg_page) diag_power(); else diag_dsp(); }

/* ===================================================== controls ======== */
/* What each control does on each page, in one place: the main loop (openpocket.c) and the simulator (tests/edsim.c) give
 * ui_buttons the debounced buttons and ui_turn the knob; the simulator's named gestures call ui_action. */
enum { UB_FSUP, UB_FSDN, UB_PUSH, UB_HOME, UB_FX, UB_MOD, UB_AMP, UB_CAB, UB_DLY, UB_REV, UB_N };   /* a button: bit 1 << UB_x */
enum { UA_SAVE = UB_N, UA_MOVE, UA_TUNER, UA_MIDI, UA_FEET };   /* the gestures (a button's plain press is its UB_x) */
#define UI_HOLD_PUSH 800u              /* hold PUSH: SAVE */
#define UI_HOLD_HOME 500u              /* hold HOME: the tuner (v52: 0.5 s, it was 0.7) */
#define UI_HOLD_DIAG 900u              /* held on this long more: the diagnostics (v52: or FX on the tuner) */
#define UI_HOLD_FX   800u              /* hold FX: MIDI */
#define UI_CLICK2    350u              /* PUSH again within this, after a click opened a block from PLAY: MOVE that block */
#define UI_FEET_WAIT 120u              /* v54: a footswitch waits this long for the other one before it changes the preset */
#define UI_FEET      1500u             /* the other one later than that, the first still down: the tuner too, its step taken back */
static struct {
    uint32_t held, t[UB_N], clk_t, fs_t;
    uint8_t fired[UB_N], clk, clk_blk;
    int8_t fs, fs_dir;                 /* the last footswitch pressed (-1: none) and the step it made */
    int8_t fw;                         /* a footswitch that waits for the other one (-1: none), since fs_t */
} ug = {.fs = -1, .fw = -1};
static void ui_action(int a)
{
#if PX_BASS
    static const uint8_t BLK_OF[5] = {PX_B_EQ, PX_B_AMP, PX_B_CAB, PX_B_PITCH, PX_B_COMP};   /* MOD: EQ, DLY: OCTAVE, REV: COMP */
#else
    static const uint8_t BLK_OF[5] = {PX_B_MOD, PX_B_AMP, PX_B_CAB, PX_B_DELAY, PX_B_REVERB};
#endif
    switch (ui_mode) {
    case M_SAVE: if (a == UB_PUSH) save_confirm(); else if (a == UB_HOME) save_close(); else if (a == UB_FX && sv_dest != SV_FACTORY) name_open(); return;
    case M_NAME: if (a == UB_PUSH) name_push(); else if (a == UB_HOME) name_done(0); return;
    case M_MIDI: if (a == UB_PUSH) midi_push(); else if (a == UB_HOME) midi_close(); return;
    case M_TUNER: if (a == UA_TUNER || a == UB_FX) diag_open(); else tuner_close(); return;   /* any control leaves; HOME held on: diagnostics */
    case M_DIAG: if (a != UA_TUNER) diag_close(); return;
    case M_MOVE:
        if (PX_BASS_UI && (a == UB_FSUP || a == UB_FSDN)) { ui_move_drop(); break; }   /* (the feet change the preset from any screen of the board) */
        if (a == UB_PUSH) { if (UI_MV_RM) ui_push(); else ui_move_drop(); } else if (a == UB_HOME) ui_move_cancel();
        return;
    }
#if PX_BASS
    if (UI_PAGE && (a == UB_MOD || a == UB_DLY || a == UB_REV)) {   /* v52: a pedal's three keys */
        const int c = a == UB_MOD ? 0 : a == UB_DLY ? 1 : 2, k = ui_k_of(ui_item);
        const int8_t *m = uk_map() + 3 * c;
        if (m[0] < 0) return;
        int i = 0;
        if (ui_mode == M_EDIT && k >= 0 && uk_of(k) == c) { while (i < UK_MAX && m[i] != k) i++; i = i + 1 < UK_MAX && m[i + 1] >= 0 ? i + 1 : 0; }
        ui_item = (uint32_t)ui_it_of(m[i]); ui_mode = M_EDIT;
        return;
    }
    if (UI_PAGE && a == UB_FX) { PRESET.on[ui_blk] ^= 1u; return; }
#endif
    if (ui_mode == M_ADD && a != UB_PUSH) { ui_mode = M_CHAIN; if (a == UB_HOME) return; }   /* (HOME: nothing added) */
    switch (a) {
    case UB_FSUP: ui_preset_step(+1); break;
    case UB_FSDN: ui_preset_step(-1); break;
    case UB_PUSH: if (ui_mode == M_LIST) list_load(); else ui_push(); break;
    case UB_HOME: if (PX_BASS_UI && ui_mode == M_CHAIN && !ui_pvol) ui_move_start(); else if (ui_mode == M_CHAIN) list_open(); else if (ui_mode == M_LIST) list_close(); else ui_home(); break;
    case UB_FX: ui_fx_cycle(); break;
    case UA_SAVE: save_open(); break;
    case UA_MOVE: if (ui_mode == M_CHAIN && !ui_pvol) ui_move_start(); break;
    case UA_TUNER: case UA_FEET: tuner_open(); break;
    case UA_MIDI: midi_open(); break;
    default: ui_enter_block(BLK_OF[a - UB_MOD]);
    }
}
static void ui_turn(int dd, int fast)  /* the PARA knob, one detent (fast: turned quickly) */
{
    ug.clk = 0;
    if (ui_mode == M_SAVE) save_knob(dd);
    else if (ui_mode == M_NAME) name_knob(dd);
    else if (ui_mode == M_MIDI) midi_knob(dd);
    else if (ui_mode == M_LIST) list_knob(dd);
    else if (ui_mode == M_DIAG) diag_turn();
    else if (ui_mode != M_TUNER) ui_knob(dd, fast);
}
static void ui_foot(void)              /* the footswitch that waited: alone, it changes the preset */
{
    const int b = ug.fw;
    if (b < 0) return;
    ug.fw = -1;
    ui_stepped = 0;
    ui_action(b);
    ug.fs_dir = (int8_t)ui_stepped;
}
static void ui_press(int b, uint32_t now)   /* a button's plain press: at its press, PUSH HOME FX at a short release */
{
    if (b == UB_FSUP || b == UB_FSDN) {        /* both footswitches = the tuner. v54: the first waits for the other one before
                                                * it changes the preset (loading one keeps the buttons from being read for a
                                                * while, and the other foot was missed); a late one takes the step back */
        ug.clk = 0;
        if (ug.fw >= 0 && ug.fw != b) { ug.fw = ug.fs = -1; ui_action(UA_FEET); return; }
        ui_foot();                                       /* (the same one twice: two steps) */
        if (ug.fs >= 0 && ug.fs != b && (ug.held >> ug.fs & 1u) && now - ug.fs_t < UI_FEET) {
            int d = ug.fs_dir;
            ug.fs = -1;
            if (d) { ui_preset_step(-d); ui_action(UA_FEET); }
            return;
        }
        ug.fs = ug.fw = (int8_t)b; ug.fs_t = now; ug.fs_dir = 0;
        if (ui_mode == M_SAVE || ui_mode == M_NAME || ui_mode == M_MIDI || ui_mode == M_TUNER || ui_mode == M_DIAG) ui_foot();   /* (no preset to change there: at once) */
        return;
    }
    ui_foot();
    if (b == UB_PUSH) {                        /* v42: a click on PLAY opens the block at once; a 2nd one soon after: MOVE it */
        if (ug.clk && ui_mode == M_BLOCK && ui_item == (PX_BASS_UI && !PRESET.on[ui_blk] ? 1u : 0u) && ui_blk == ug.clk_blk) {
            ug.clk = 0;
            ui_mode = M_CHAIN;
            ui_action(UA_MOVE);
            return;
        }
        int chain = ui_mode == M_CHAIN;
        ui_action(UB_PUSH);
        ug.clk = (uint8_t)(!PX_BASS_UI && chain && ui_mode == M_BLOCK);   /* (Bass: no double click, a pedal is moved from HOME) */
        ug.clk_t = now; ug.clk_blk = (uint8_t)ui_blk;
        return;
    }
    ug.clk = 0;
    ui_action(b);
}
static void ui_buttons(uint32_t now, uint32_t held)   /* every pass: which buttons are down (debounced), bit 1 << UB_x */
{
    uint32_t dn = held & ~ug.held, up = ug.held & ~held;
    ui_now = now;
    ug.held = held;
    if (ug.clk && now - ug.clk_t >= UI_CLICK2) ug.clk = 0;
    for (int b = 0; b < UB_N; b++) {
        int timed = b == UB_PUSH || b == UB_HOME || b == UB_FX;   /* (these have a hold: they act at the release) */
        uint32_t hold = b == UB_PUSH ? UI_HOLD_PUSH : b == UB_HOME ? (ug.fired[b] ? UI_HOLD_DIAG : UI_HOLD_HOME) : UI_HOLD_FX;
        if (dn >> b & 1u) { ug.t[b] = now; ug.fired[b] = 0; if (!timed) ui_press(b, now); }
        else if (timed && (held >> b & 1u) && (b == UB_HOME || !ug.fired[b]) && now - ug.t[b] >= hold) {
            ug.fired[b] = 1; ug.t[b] = now; ug.clk = 0;              /* (HOME: each further hold as long goes one page on) */
            ui_action(b == UB_PUSH ? UA_SAVE : b == UB_HOME ? UA_TUNER : UA_MIDI);
        }
        if ((up >> b & 1u) && timed && !ug.fired[b]) ui_press(b, now);
    }
    if (ug.fw >= 0 && now - ug.fs_t >= UI_FEET_WAIT) ui_foot();
}
