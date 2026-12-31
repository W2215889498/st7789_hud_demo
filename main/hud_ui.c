/*
 * ST7789 HUD demo - LVGL UI (navigation screen only)
 *
 * Single screen, 240x240, Apple-style dark palette:
 *   navigation : turn arrow + distance + street/lane + speed/ETA cards
 */
#include "hud_ui.h"
#include "hud_config.h"

#include <stdio.h>

/* ------------------------------------------------------------------ */
/* widget handles                                                      */
/* ------------------------------------------------------------------ */
static lv_obj_t *s_scr;
static int       s_cur = 0;

static lv_obj_t *s_nav_icon, *s_nav_dist, *s_nav_street, *s_nav_lane;
static lv_obj_t *s_nav_speed, *s_nav_eta, *s_nav_left_lbl;

/* ------------------------------------------------------------------ */
/* mock state (refreshed at 1 Hz)                                      */
/* ------------------------------------------------------------------ */
static int   s_speed     = 62;
static float s_nav_rem_m = 120.0f;
static float s_nav_left  = 2.4f;
static int   s_turn      = 0;
static int   s_street    = 0;
static int   s_lane      = 0;
static int   s_mock_now  = 14 * 60 + 32;   /* mock clock, minutes */
static unsigned int s_rand = 0x2545F491u;

static const char *TURNS[]   = { "左转", "直行", "右转" };
static const char *STREETS[] = { "人民路", "建国路", "长安街", "解放大道", "中山北路", "科创大道" };
static const char *LANES[]   = { "前方 300 m 靠右侧车道", "前方 500 m 靠左侧车道",
                                 "保持当前车道", "前方 200 m 进入辅路" };
#define TURN_COUNT   3
#define STREET_COUNT 6
#define LANE_COUNT   4

static float frand(void)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return (float)((s_rand >> 16) & 0x7FFF) / 32767.0f;
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */
static lv_obj_t *mk_screen(void)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s, HUD_COL_CANVAS, 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s, 0, 0);
    lv_obj_set_scrollable(s, false);
    return s;
}

static lv_obj_t *mk_label(lv_obj_t *parent, const char *txt,
                          const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    return l;
}

static lv_obj_t *mk_card(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_set_pos(c, x, y);
    lv_obj_set_size(c, w, h);
    lv_obj_set_style_bg_color(c, HUD_COL_CARD, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, 12, 0);
    lv_obj_set_style_border_width(c, 0, 0);
    lv_obj_set_style_pad_all(c, 0, 0);
    lv_obj_set_scrollable(c, false);
    return c;
}

/* ------------------------------------------------------------------ */
/* navigation screen                                                   */
/* ------------------------------------------------------------------ */
static void build_nav(void)
{
    lv_obj_t *s = mk_screen();
    s_scr = s;

    /* status bar */
    lv_obj_t *st = mk_label(s, "导航中", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_ACCENT);
    lv_obj_align(st, LV_ALIGN_TOP_LEFT, 12, 12);
    s_nav_left_lbl = mk_label(s, "剩余 2.4 km", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_T2);
    lv_obj_align(s_nav_left_lbl, LV_ALIGN_TOP_RIGHT, -12, 12);

    /* turn arrow */
    s_nav_icon = mk_label(s, LV_SYMBOL_UP, &lv_font_montserrat_48, HUD_COL_ACCENT);
    lv_obj_align(s_nav_icon, LV_ALIGN_TOP_MID, 0, 28);
    lv_obj_set_style_transform_scale(s_nav_icon, 360, 0);

    s_nav_dist = mk_label(s, "120 m", &lv_font_montserrat_28, HUD_COL_T1);
    lv_obj_align(s_nav_dist, LV_ALIGN_TOP_MID, 0, 98);

    s_nav_street = mk_label(s, "左转进入 人民路", &lv_font_source_han_sans_sc_16_cjk, HUD_COL_T3);
    lv_obj_set_width(s_nav_street, 216);
    lv_obj_set_style_text_align(s_nav_street, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_nav_street, LV_ALIGN_TOP_MID, 0, 132);

    s_nav_lane = mk_label(s, "前方 300 m 靠右侧车道", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_T2);
    lv_obj_set_width(s_nav_lane, 216);
    lv_obj_set_style_text_align(s_nav_lane, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_nav_lane, LV_ALIGN_TOP_MID, 0, 154);

    /* bottom cards : current speed + ETA */
    lv_obj_t *c1 = mk_card(s, 12, 186, 104, 42);
    s_nav_speed = mk_label(c1, "62", &lv_font_montserrat_20, HUD_COL_T1);
    lv_obj_align(s_nav_speed, LV_ALIGN_TOP_MID, -16, 5);
    lv_obj_t *u = mk_label(c1, "km/h", &lv_font_montserrat_14, HUD_COL_T2);
    lv_obj_align(u, LV_ALIGN_TOP_MID, 22, 9);
    lv_obj_t *l1 = mk_label(c1, "当前车速", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_T2);
    lv_obj_align(l1, LV_ALIGN_BOTTOM_MID, 0, -3);

    lv_obj_t *c2 = mk_card(s, 124, 186, 104, 42);
    s_nav_eta = mk_label(c2, "14:36", &lv_font_montserrat_20, HUD_COL_T1);
    lv_obj_align(s_nav_eta, LV_ALIGN_TOP_MID, 0, 5);
    lv_obj_t *l2 = mk_label(c2, "到达", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_T2);
    lv_obj_align(l2, LV_ALIGN_BOTTOM_MID, 0, -3);
}

/* ------------------------------------------------------------------ */
/* public API                                                          */
/* ------------------------------------------------------------------ */
void hud_ui_init(void)
{
    build_nav();

    lv_screen_load(s_scr);
    s_cur = 0;
    hud_ui_update();
}

void hud_ui_show(int idx)
{
    if (idx != 0) {
        return;
    }
    if (s_cur != 0) {
        s_cur = 0;
        lv_screen_load_anim(s_scr, LV_SCR_LOAD_ANIM_FADE_IN, 220, 0, false);
    }
}

void hud_ui_next(void)
{
}

void hud_ui_prev(void)
{
}

int hud_ui_current(void)
{
    return s_cur;
}

static const char *arrow_symbol(int turn)
{
    switch (turn) {
    case 0:  return LV_SYMBOL_LEFT;
    case 2:  return LV_SYMBOL_RIGHT;
    default: return LV_SYMBOL_UP;
    }
}

void hud_ui_update(void)
{
    /* --- speed : mean-reverting random walk around 62 --- */
    float next = (float)s_speed
               + (62.0f - (float)s_speed) * 0.18f
               + (frand() * 4.0f - 2.0f);
    s_speed = clampi((int)(next + 0.5f), 38, 88);

    /* --- navigation --- */
    s_nav_rem_m -= (float)s_speed * 1000.0f / 3600.0f;
    if (s_nav_rem_m <= 0.0f) {
        s_nav_rem_m = 640.0f + frand() * 420.0f;
        s_turn   = (s_turn + 1) % TURN_COUNT;
        s_street = (s_street + 1) % STREET_COUNT;
        s_lane   = (s_lane + 1) % LANE_COUNT;
    }
    s_nav_left -= (float)s_speed / 3600.0f;
    if (s_nav_left <= 0.2f) {
        s_nav_left = 9.6f;
    }

    s_mock_now++;

    /* --- refresh nav --- */
    lv_label_set_text(s_nav_icon, arrow_symbol(s_turn));
    lv_label_set_text_fmt(s_nav_dist, "%d m", (int)(s_nav_rem_m + 0.5f));
    lv_label_set_text_fmt(s_nav_street, "%s进入 %s", TURNS[s_turn], STREETS[s_street]);
    lv_label_set_text(s_nav_lane, LANES[s_lane]);
    lv_label_set_text_fmt(s_nav_speed, "%d", s_speed);
    lv_label_set_text_fmt(s_nav_left_lbl, "剩余 %.1f km", s_nav_left);

    float eta_min = (float)s_speed > 0.0f ? (s_nav_left / (float)s_speed * 60.0f) : 0.0f;
    int eta = s_mock_now + (int)(eta_min + 0.999f);
    lv_label_set_text_fmt(s_nav_eta, "%02d:%02d", (eta / 60) % 24, eta % 60);
}
