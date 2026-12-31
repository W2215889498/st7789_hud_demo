/*
 * ST7789 HUD demo - LVGL UI
 *
 * Re-implements the four screens of st7789-hud-demo.html with plain LVGL
 * widgets (arc / bar / label / obj), 240x240, Apple-style dark palette.
 *
 *   0  驾驶主屏 : 270 deg thin ring + huge speed number
 *   1  导航转向 : turn arrow + distance + street/lane + speed/ETA cards
 *   2  媒体播放 : gradient album art + progress + transport controls
 *   3  来电通知 : avatar + name + answer / hangup buttons
 */
#include "hud_ui.h"
#include "hud_config.h"

#include <stdio.h>

/* ------------------------------------------------------------------ */
/* widget handles                                                      */
/* ------------------------------------------------------------------ */
static lv_obj_t *s_scr[4];
static int       s_cur = 0;

static lv_obj_t *s_dash_arc;
static lv_obj_t *s_dash_num;

static lv_obj_t *s_nav_icon, *s_nav_dist, *s_nav_street, *s_nav_lane;
static lv_obj_t *s_nav_speed, *s_nav_eta, *s_nav_left_lbl;

static lv_obj_t *s_media_song, *s_media_artist, *s_media_bar;
static lv_obj_t *s_media_t_cur, *s_media_t_tot;

/* ------------------------------------------------------------------ */
/* mock state (mirrors the HTML demo, refreshed at 1 Hz)               */
/* ------------------------------------------------------------------ */
static int   s_speed     = 62;
static float s_nav_rem_m = 120.0f;
static float s_nav_left  = 2.4f;
static int   s_turn      = 0;
static int   s_street    = 0;
static int   s_lane      = 0;
static int   s_song      = 0;
static int   s_media_pos = 72;
static int   s_mock_now  = 14 * 60 + 32;   /* mock clock, minutes */
static unsigned int s_rand = 0x2545F491u;

static const char *TURNS[]   = { "左转", "直行", "右转" };
static const char *STREETS[] = { "人民路", "建国路", "长安街", "解放大道", "中山北路", "科创大道" };
static const char *LANES[]   = { "前方 300 m 靠右侧车道", "前方 500 m 靠左侧车道",
                                 "保持当前车道", "前方 200 m 进入辅路" };
#define TURN_COUNT   3
#define STREET_COUNT 6
#define LANE_COUNT   4

typedef struct {
    const char *title;
    const char *artist;
    int         dur;
} song_t;

static const song_t SONGS[] = {
    { "Weightless",       "Marconi Union",  278 },
    { "Nightfall",        "Olafur Arnalds", 245 },
    { "Koln, January 24", "Keith Jarrett",  412 },
};
#define SONG_COUNT (sizeof(SONGS) / sizeof(SONGS[0]))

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

static lv_obj_t *mk_circle(lv_obj_t *parent, int size, lv_color_t color)
{
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_set_size(c, size, size);
    lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(c, color, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(c, 0, 0);
    lv_obj_set_style_pad_all(c, 0, 0);
    lv_obj_set_scrollable(c, false);
    return c;
}

/* ------------------------------------------------------------------ */
/* screen 0 : 驾驶主屏                                                  */
/* ------------------------------------------------------------------ */
static void build_dash(void)
{
    lv_obj_t *s = mk_screen();
    s_scr[0] = s;

    /* faint inner circle */
    lv_obj_t *ring = lv_obj_create(s);
    lv_obj_set_size(ring, 152, 152);
    lv_obj_center(ring);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ring, 1, 0);
    lv_obj_set_style_border_color(ring, lv_color_white(), 0);
    lv_obj_set_style_border_opa(ring, LV_OPA_10, 0);
    lv_obj_set_scrollable(ring, false);

    /* 270 deg gauge */
    lv_obj_t *arc = lv_arc_create(s);
    lv_obj_set_size(arc, 180, 180);
    lv_obj_center(arc);
    lv_arc_set_rotation(arc, 135);
    lv_arc_set_bg_angles(arc, 0, 270);
    lv_arc_set_range(arc, 0, 120);
    lv_arc_set_value(arc, s_speed);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_set_clickable(arc, false);
    lv_obj_set_style_arc_width(arc, 5, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 5, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, HUD_COL_TRACK, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, HUD_COL_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_pad_all(arc, 0, 0);
    s_dash_arc = arc;

    /* huge speed number (montserrat_48 scaled up to ~68px) */
    s_dash_num = mk_label(s, "62", &lv_font_montserrat_48, HUD_COL_T1);
    lv_obj_align(s_dash_num, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_style_transform_scale(s_dash_num, 360, 0);

    lv_obj_t *unit = mk_label(s, "km/h", &lv_font_montserrat_14, HUD_COL_T2);
    lv_obj_align(unit, LV_ALIGN_CENTER, 0, 46);
    lv_obj_set_style_text_letter_space(unit, 2, 0);
}

/* ------------------------------------------------------------------ */
/* screen 1 : 导航转向                                                  */
/* ------------------------------------------------------------------ */
static void build_nav(void)
{
    lv_obj_t *s = mk_screen();
    s_scr[1] = s;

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
/* screen 2 : 媒体播放                                                  */
/* ------------------------------------------------------------------ */
static void build_media(void)
{
    lv_obj_t *s = mk_screen();
    s_scr[2] = s;

    lv_obj_t *hdr = mk_label(s, "正在播放", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_T2);
    lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 12);

    /* gradient album art */
    lv_obj_t *album = lv_obj_create(s);
    lv_obj_set_size(album, 88, 88);
    lv_obj_align(album, LV_ALIGN_TOP_MID, 0, 32);
    lv_obj_set_style_radius(album, 12, 0);
    lv_obj_set_style_border_width(album, 0, 0);
    lv_obj_set_style_bg_color(album, HUD_COL_ALBUM_A, 0);
    lv_obj_set_style_bg_grad_color(album, HUD_COL_ALBUM_B, 0);
    lv_obj_set_style_bg_grad_dir(album, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_pad_all(album, 0, 0);
    lv_obj_set_scrollable(album, false);
    lv_obj_t *note = mk_label(album, LV_SYMBOL_AUDIO, &lv_font_montserrat_32, HUD_COL_T1);
    lv_obj_center(note);

    s_media_song = mk_label(s, "Weightless", &lv_font_source_han_sans_sc_16_cjk, HUD_COL_T1);
    lv_obj_set_width(s_media_song, 216);
    lv_obj_set_style_text_align(s_media_song, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_media_song, LV_ALIGN_TOP_MID, 0, 126);

    s_media_artist = mk_label(s, "Marconi Union", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_T2);
    lv_obj_set_width(s_media_artist, 216);
    lv_obj_set_style_text_align(s_media_artist, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_media_artist, LV_ALIGN_TOP_MID, 0, 146);

    s_media_bar = lv_bar_create(s);
    lv_obj_set_size(s_media_bar, 216, 4);
    lv_obj_align(s_media_bar, LV_ALIGN_TOP_MID, 0, 168);
    lv_bar_set_range(s_media_bar, 0, 1000);
    lv_bar_set_value(s_media_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_radius(s_media_bar, 2, 0);
    lv_obj_set_style_bg_color(s_media_bar, HUD_COL_TRACK2, 0);
    lv_obj_set_style_bg_opa(s_media_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_media_bar, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_media_bar, 2, LV_PART_INDICATOR);

    s_media_t_cur = mk_label(s, "01:12", &lv_font_montserrat_14, HUD_COL_T2);
    lv_obj_align(s_media_t_cur, LV_ALIGN_TOP_LEFT, 12, 178);
    s_media_t_tot = mk_label(s, "04:38", &lv_font_montserrat_14, HUD_COL_T2);
    lv_obj_align(s_media_t_tot, LV_ALIGN_TOP_RIGHT, -12, 178);

    /* transport controls */
    lv_obj_t *prev = mk_label(s, LV_SYMBOL_PREV, &lv_font_montserrat_20, HUD_COL_T1);
    lv_obj_align(prev, LV_ALIGN_TOP_MID, -46, 200);
    lv_obj_t *next = mk_label(s, LV_SYMBOL_NEXT, &lv_font_montserrat_20, HUD_COL_T1);
    lv_obj_align(next, LV_ALIGN_TOP_MID, 46, 200);

    lv_obj_t *play = mk_circle(s, 34, lv_color_white());
    lv_obj_align(play, LV_ALIGN_TOP_MID, 0, 193);
    lv_obj_t *pico = mk_label(play, LV_SYMBOL_PLAY, &lv_font_montserrat_20, lv_color_black());
    lv_obj_center(pico);
}

/* ------------------------------------------------------------------ */
/* screen 3 : 来电通知                                                  */
/* ------------------------------------------------------------------ */
static lv_obj_t *mk_round_btn(lv_obj_t *parent, int x, int y, lv_color_t color,
                              const char *sym)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, 44, 44);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(b, color, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_scrollable(b, false);
    lv_obj_t *i = mk_label(b, sym, &lv_font_montserrat_20, HUD_COL_T1);
    lv_obj_center(i);
    return b;
}

static void build_call(void)
{
    lv_obj_t *s = mk_screen();
    s_scr[3] = s;

    lv_obj_t *lbl = mk_label(s, "来电", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_T2);
    lv_obj_align(lbl, LV_ALIGN_TOP_MID, 0, 34);

    lv_obj_t *av = mk_circle(s, 56, lv_color_hex(0x2a2a2c));
    lv_obj_align(av, LV_ALIGN_TOP_MID, 0, 62);
    lv_obj_t *avi = mk_label(av, LV_SYMBOL_CALL, &lv_font_montserrat_28, HUD_COL_T2);
    lv_obj_center(avi);

    lv_obj_t *name = mk_label(s, "张伟", &lv_font_source_han_sans_sc_16_cjk, HUD_COL_T1);
    lv_obj_align(name, LV_ALIGN_TOP_MID, 0, 130);
    lv_obj_t *sub = mk_label(s, "移动电话", &lv_font_source_han_sans_sc_14_cjk, HUD_COL_T2);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, 154);

    mk_round_btn(s, 62, 180, HUD_COL_ALERT, LV_SYMBOL_CLOSE);
    mk_round_btn(s, 134, 180, HUD_COL_OK, LV_SYMBOL_CALL);
}

/* ------------------------------------------------------------------ */
/* public API                                                          */
/* ------------------------------------------------------------------ */
void hud_ui_init(void)
{
    build_dash();
    build_nav();
    build_media();
    build_call();

    lv_screen_load(s_scr[0]);
    s_cur = 0;
    hud_ui_update();
}

static void show_dir(int idx, lv_screen_load_anim_t anim)
{
    if (idx == s_cur) {
        return;
    }
    s_cur = idx;
    lv_screen_load_anim(s_scr[idx], anim, 220, 0, false);
}

void hud_ui_show(int idx)
{
    if (idx < 0 || idx > 3) {
        return;
    }
    show_dir(idx, LV_SCR_LOAD_ANIM_FADE_IN);
}

void hud_ui_next(void)
{
    show_dir((s_cur + 1) & 3, LV_SCR_LOAD_ANIM_MOVE_LEFT);
}

void hud_ui_prev(void)
{
    show_dir((s_cur + 3) & 3, LV_SCR_LOAD_ANIM_MOVE_RIGHT);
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

    /* --- media progress --- */
    s_media_pos++;
    if (s_media_pos >= SONGS[s_song].dur) {
        s_media_pos = 0;
        s_song = (s_song + 1) % SONG_COUNT;
    }

    s_mock_now++;

    /* --- refresh dash --- */
    lv_label_set_text_fmt(s_dash_num, "%d", s_speed);
    lv_arc_set_value(s_dash_arc, s_speed);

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

    /* --- refresh media --- */
    const song_t *song = &SONGS[s_song];
    lv_label_set_text(s_media_song, song->title);
    lv_label_set_text(s_media_artist, song->artist);
    lv_bar_set_value(s_media_bar, s_media_pos * 1000 / song->dur, LV_ANIM_OFF);
    lv_label_set_text_fmt(s_media_t_cur, "%02d:%02d", s_media_pos / 60, s_media_pos % 60);
    lv_label_set_text_fmt(s_media_t_tot, "%02d:%02d", song->dur / 60, song->dur % 60);
}
