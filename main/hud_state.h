#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HUD_NAV_LANE_MAX 8

typedef struct {
    bool connected;
    bool has_data;
    int64_t last_rx_ms;
    int v;
    long long ts;
    char clock[16];
    bool nav_active;
    bool arrived;
    long long arrival_event;
    bool amap_connected;
    char road[64];
    char next_road[64];
    long long dist_m;
    long long time_s;
    char eta[16];
    double spd;
    long long next_m;
    int act;
    long long lights;
    long long tl_s;
    long long tl_status;
    int lane_n;
    int lane_arrow[HUD_NAV_LANE_MAX];
    int lane_opt[HUD_NAV_LANE_MAX];
    int lane_rec_dir[HUD_NAV_LANE_MAX];
    int lane_cur;
    char msg[128];
    uint32_t json_packets;
    uint32_t text_bitmaps;
} hud_nav_data_t;

void hud_state_init(void);
void hud_state_set_ble_connected(bool connected);
void hud_state_handle_json(const char *data, int len);
void hud_state_handle_text_packet(const uint8_t *data, int len);
void hud_state_copy(hud_nav_data_t *out);

#ifdef __cplusplus
}
#endif
