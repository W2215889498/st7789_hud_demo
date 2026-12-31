/*
 * ST7789 HUD demo - LVGL UI (navigation screen only)
 *
 * Single screen, 360x360, Apple-style dark palette:
 *   navigation : turn arrow + distance + street/lane + speed/ETA cards
 *   disconnected : shows "未连接" until the phone app connects over BLE
 */
#include "hud_ui.h"
#include "hud_config.h"
#include "hud_state.h"

#include "esp_timer.h"

#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(lv_font_hud_cjk_14)
LV_FONT_DECLARE(lv_font_hud_cjk_16)

/* ------------------------------------------------------------------ */
/* widget handles                                                      */
/* ------------------------------------------------------------------ */
static lv_obj_t *s_scr;
static int       s_cur = 0;

static lv_obj_t *s_nav_icon, *s_nav_dist, *s_nav_street, *s_nav_lane;
static lv_obj_t *s_nav_speed, *s_nav_eta, *s_nav_left_lbl, *s_nav_status;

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
    s_nav_status = mk_label(s, "未连接", &lv_font_hud_cjk_16, HUD_COL_T2);
    lv_obj_align(s_nav_status, LV_ALIGN_TOP_LEFT, 18, 16);
    s_nav_left_lbl = mk_label(s, "", &lv_font_hud_cjk_16, HUD_COL_T2);
    lv_obj_align(s_nav_left_lbl, LV_ALIGN_TOP_RIGHT, -18, 16);

    /* turn arrow */
    s_nav_icon = mk_label(s, LV_SYMBOL_CLOSE, &lv_font_montserrat_48, HUD_COL_T2);
    lv_obj_align(s_nav_icon, LV_ALIGN_TOP_MID, 0, 34);
    lv_obj_set_style_transform_scale(s_nav_icon, 420, 0);

    s_nav_dist = mk_label(s, "-- m", &lv_font_montserrat_48, HUD_COL_T1);
    lv_obj_align(s_nav_dist, LV_ALIGN_TOP_MID, 0, 128);

    s_nav_street = mk_label(s, "未连接", &lv_font_hud_cjk_16, HUD_COL_T3);
    lv_obj_set_width(s_nav_street, 320);
    lv_obj_set_style_text_align(s_nav_street, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_nav_street, LV_ALIGN_TOP_MID, 0, 200);

    s_nav_lane = mk_label(s, "", &lv_font_hud_cjk_16, HUD_COL_T2);
    lv_obj_set_width(s_nav_lane, 320);
    lv_obj_set_style_text_align(s_nav_lane, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_nav_lane, LV_ALIGN_TOP_MID, 0, 232);

    /* bottom cards : current speed + ETA */
    lv_obj_t *c1 = mk_card(s, 18, 286, 156, 56);
    s_nav_speed = mk_label(c1, "--", &lv_font_montserrat_28, HUD_COL_T1);
    lv_obj_align(s_nav_speed, LV_ALIGN_TOP_MID, -24, 4);
    lv_obj_t *u = mk_label(c1, "km/h", &lv_font_montserrat_14, HUD_COL_T2);
    lv_obj_align(u, LV_ALIGN_TOP_MID, 32, 10);
    lv_obj_t *l1 = mk_label(c1, "当前车速", &lv_font_hud_cjk_14, HUD_COL_T2);
    lv_obj_align(l1, LV_ALIGN_BOTTOM_MID, 0, -4);

    lv_obj_t *c2 = mk_card(s, 186, 286, 156, 56);
    s_nav_eta = mk_label(c2, "--:--", &lv_font_montserrat_28, HUD_COL_T1);
    lv_obj_align(s_nav_eta, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_t *l2 = mk_label(c2, "到达", &lv_font_hud_cjk_14, HUD_COL_T2);
    lv_obj_align(l2, LV_ALIGN_BOTTOM_MID, 0, -4);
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

static bool valid_text(const char *s)
{
    return s != NULL && s[0] != '\0' && strcmp(s, "-") != 0;
}

static void fmt_distance(char *buf, size_t sz, long long meters)
{
    if (meters < 0) {
        snprintf(buf, sz, "--");
    } else if (meters >= 1000) {
        snprintf(buf, sz, "%.1f km", meters / 1000.0);
    } else {
        snprintf(buf, sz, "%lld m", meters);
    }
}

static void fmt_remaining(char *buf, size_t sz, long long meters)
{
    if (meters < 0) {
        snprintf(buf, sz, "剩余 -");
    } else if (meters >= 1000) {
        snprintf(buf, sz, "剩余 %.1f km", meters / 1000.0);
    } else {
        snprintf(buf, sz, "剩余 %lld m", meters);
    }
}

static const char *action_text(int code)
{
    switch (code) {
    case 1:  return "车辆";
    case 2:  return "左转";
    case 3:  return "右转";
    case 4:  return "左前方";
    case 5:  return "右前方";
    case 6:  return "左后方";
    case 7:  return "右后方";
    case 8:  return "左转掉头";
    case 9:  return "直行";
    case 10: return "到达途经点";
    case 11: return "进入环岛";
    case 12: return "驶出环岛";
    case 13: return "到达服务区";
    case 14: return "到达收费站";
    case 15: return "到达目的地";
    case 16: return "进入隧道";
    case 17: return "进入环岛";
    case 18: return "驶出环岛";
    case 19: return "右转掉头";
    case 20: return "顺行";
    case 21: return "小环岛左转";
    case 22: return "小环岛右转";
    case 23: return "小环岛直行";
    case 24: return "小环岛掉头";
    case 25: return "小环岛左转";
    case 26: return "小环岛右转";
    case 27: return "小环岛直行";
    case 28: return "小环岛掉头";
    case 65: return "靠左并道";
    case 66: return "靠右并道";
    default: return NULL;
    }
}

static const char *action_symbol(int code)
{
    switch (code) {
    case 2: case 6: case 21: case 25: case 65:
        return LV_SYMBOL_LEFT;
    case 3: case 7: case 19: case 22: case 26: case 66:
        return LV_SYMBOL_RIGHT;
    case 8: case 11: case 12: case 17: case 18: case 24: case 28:
        return LV_SYMBOL_REFRESH;
    case 15:
        return LV_SYMBOL_OK;
    default:
        return LV_SYMBOL_UP;
    }
}

static void update_idle(bool connected)
{
    lv_label_set_text(s_nav_status, connected ? "已连接" : "未连接");
    lv_obj_set_style_text_color(s_nav_status, connected ? HUD_COL_ACCENT : HUD_COL_T2, 0);
    lv_label_set_text(s_nav_left_lbl, "");

    lv_label_set_text(s_nav_icon, connected ? LV_SYMBOL_UP : LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(s_nav_icon, HUD_COL_T2, 0);
    lv_label_set_text(s_nav_dist, "-- m");

    lv_label_set_text(s_nav_street, connected ? "等待导航" : "未连接");
    lv_label_set_text(s_nav_lane, connected ? "打开高德地图开始导航" : "");

    lv_label_set_text(s_nav_speed, "--");
    lv_label_set_text(s_nav_eta, "--:--");
}

static void update_from_ble(const hud_nav_data_t *d)
{
    char buf[128];
    bool active = d->nav_active;

    if (d->arrived) {
        lv_label_set_text(s_nav_status, "已到达");
        lv_obj_set_style_text_color(s_nav_status, HUD_COL_WARN, 0);
    } else if (active) {
        lv_label_set_text(s_nav_status, "导航中");
        lv_obj_set_style_text_color(s_nav_status, HUD_COL_ACCENT, 0);
    } else {
        lv_label_set_text(s_nav_status, "已连接");
        lv_obj_set_style_text_color(s_nav_status, HUD_COL_ACCENT, 0);
    }

    if (active && !d->arrived) {
        fmt_remaining(buf, sizeof(buf), d->dist_m);
        lv_label_set_text(s_nav_left_lbl, buf);
    } else if (valid_text(d->clock)) {
        lv_label_set_text(s_nav_left_lbl, d->clock);
    } else {
        lv_label_set_text(s_nav_left_lbl, "");
    }

    if (active) {
        lv_label_set_text(s_nav_icon, action_symbol(d->act));
        lv_obj_set_style_text_color(s_nav_icon, HUD_COL_ACCENT, 0);
        long long dist = d->next_m >= 0 ? d->next_m : d->dist_m;
        fmt_distance(buf, sizeof(buf), dist);
        lv_label_set_text(s_nav_dist, buf);
    } else if (d->arrived) {
        lv_label_set_text(s_nav_icon, LV_SYMBOL_OK);
        lv_obj_set_style_text_color(s_nav_icon, HUD_COL_WARN, 0);
        lv_label_set_text(s_nav_dist, "0 m");
    } else {
        lv_label_set_text(s_nav_icon, LV_SYMBOL_UP);
        lv_obj_set_style_text_color(s_nav_icon, HUD_COL_T2, 0);
        lv_label_set_text(s_nav_dist, "-- m");
    }

    if (d->arrived) {
        lv_label_set_text(s_nav_street, "已到达目的地");
    } else if (active) {
        const char *act = action_text(d->act);
        bool has_next = valid_text(d->next_road);
        if (act && has_next) {
            snprintf(buf, sizeof(buf), "%s %s", act, d->next_road);
        } else if (act) {
            snprintf(buf, sizeof(buf), "%s", act);
        } else if (has_next) {
            snprintf(buf, sizeof(buf), "前往 %s", d->next_road);
        } else if (valid_text(d->road)) {
            snprintf(buf, sizeof(buf), "%s", d->road);
        } else {
            snprintf(buf, sizeof(buf), "导航中");
        }
        lv_label_set_text(s_nav_street, buf);
    } else {
        lv_label_set_text(s_nav_street, "等待导航");
    }

    if (active) {
        if (valid_text(d->msg)) {
            lv_label_set_text(s_nav_lane, d->msg);
        } else if (valid_text(d->road)) {
            snprintf(buf, sizeof(buf), "当前 %s", d->road);
            lv_label_set_text(s_nav_lane, buf);
        } else {
            lv_label_set_text(s_nav_lane, "-");
        }
    } else if (d->arrived) {
        lv_label_set_text(s_nav_lane, "");
    } else {
        lv_label_set_text(s_nav_lane, "打开高德地图开始导航");
    }

    if (active && d->spd >= 0) {
        snprintf(buf, sizeof(buf), "%.0f", d->spd);
        lv_label_set_text(s_nav_speed, buf);
    } else {
        lv_label_set_text(s_nav_speed, "--");
    }

    if (active && valid_text(d->eta)) {
        lv_label_set_text(s_nav_eta, d->eta);
    } else {
        lv_label_set_text(s_nav_eta, "--:--");
    }
}

void hud_ui_update(void)
{
    hud_nav_data_t d;
    hud_state_copy(&d);
    int64_t now_ms = esp_timer_get_time() / 1000;
    bool fresh = d.has_data && (now_ms - d.last_rx_ms <= HUD_BLE_DATA_STALE_MS);
    if (fresh) {
        update_from_ble(&d);
    } else {
        update_idle(d.connected);
    }
}
