#include "hud_state.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdlib.h>
#include <string.h>

static const char *TAG = "hud_state";

#define TEXT_HEADER_SIZE 24
#define TEXT_PACKET_VERSION 2
#define TEXT_PACKET_TYPE 1
#define TEXT_FLAG_LAST 0x01
#define TEXT_FLAG_CLEAR 0x02
#define TEXT_BMP_BUF_SIZE 4096

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static hud_nav_data_t s_data;

static uint8_t s_bmp_buf[TEXT_BMP_BUF_SIZE];
static int s_bmp_used;
static int s_bmp_area;
static int s_bmp_total;
static bool s_bmp_active;

typedef struct {
    const char *p;
    const char *end;
} json_cur_t;

static bool skip_value(json_cur_t *c, int depth);

static void skip_ws(json_cur_t *c)
{
    while (c->p < c->end &&
           (*c->p == ' ' || *c->p == '\t' || *c->p == '\n' || *c->p == '\r')) {
        c->p++;
    }
}

static bool expect_char(json_cur_t *c, char ch)
{
    skip_ws(c);
    if (c->p < c->end && *c->p == ch) {
        c->p++;
        return true;
    }
    return false;
}

static int hex_val(char ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static bool parse_hex4(json_cur_t *c, uint32_t *out)
{
    if (c->end - c->p < 4) return false;
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        int h = hex_val(c->p[i]);
        if (h < 0) return false;
        v = (v << 4) | (uint32_t)h;
    }
    c->p += 4;
    *out = v;
    return true;
}

static void put_utf8(char *out, size_t outsz, size_t *pos, uint32_t cp)
{
    char tmp[4];
    int n = 0;
    if (cp < 0x80) {
        tmp[n++] = (char)cp;
    } else if (cp < 0x800) {
        tmp[n++] = (char)(0xC0 | (cp >> 6));
        tmp[n++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        tmp[n++] = (char)(0xE0 | (cp >> 12));
        tmp[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[n++] = (char)(0x80 | (cp & 0x3F));
    } else {
        tmp[n++] = (char)(0xF0 | (cp >> 18));
        tmp[n++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        tmp[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[n++] = (char)(0x80 | (cp & 0x3F));
    }
    for (int i = 0; i < n; i++) {
        if (*pos + 1 < outsz) out[(*pos)++] = tmp[i];
    }
}

static bool parse_string(json_cur_t *c, char *out, size_t outsz)
{
    skip_ws(c);
    if (c->p >= c->end || *c->p != '"') return false;
    c->p++;
    size_t pos = 0;
    while (c->p < c->end) {
        unsigned char ch = (unsigned char)*c->p++;
        if (ch == '"') {
            if (out && outsz) out[pos < outsz ? pos : outsz - 1] = '\0';
            return true;
        }
        if (ch == '\\') {
            if (c->p >= c->end) return false;
            char esc = *c->p++;
            uint32_t cp = 0;
            switch (esc) {
            case '"': cp = '"'; break;
            case '\\': cp = '\\'; break;
            case '/': cp = '/'; break;
            case 'b': cp = '\b'; break;
            case 'f': cp = '\f'; break;
            case 'n': cp = '\n'; break;
            case 'r': cp = '\r'; break;
            case 't': cp = '\t'; break;
            case 'u':
                if (!parse_hex4(c, &cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF &&
                    c->end - c->p >= 6 && c->p[0] == '\\' && c->p[1] == 'u') {
                    const char *save = c->p;
                    c->p += 2;
                    uint32_t lo = 0;
                    if (!parse_hex4(c, &lo)) {
                        c->p = save;
                    } else if (lo >= 0xDC00 && lo <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    } else {
                        c->p = save;
                    }
                }
                break;
            default:
                cp = (unsigned char)esc;
                break;
            }
            if (out && outsz) {
                if (cp == '\n' || cp == '\r' || cp == '\t' || cp == '\b' || cp == '\f') cp = ' ';
                if (cp == 0) cp = ' ';
                put_utf8(out, outsz, &pos, cp);
            }
        } else {
            if (out && outsz) {
                if (pos + 1 < outsz) out[pos++] = (char)ch;
            }
        }
    }
    return false;
}

static bool parse_number_tok(json_cur_t *c, char *tok, size_t toksz)
{
    skip_ws(c);
    const char *start = c->p;
    while (c->p < c->end) {
        char ch = *c->p;
        if ((ch >= '0' && ch <= '9') || ch == '-' || ch == '+' ||
            ch == '.' || ch == 'e' || ch == 'E') {
            c->p++;
        } else {
            break;
        }
    }
    size_t n = (size_t)(c->p - start);
    if (n == 0 || n + 1 > toksz) return false;
    memcpy(tok, start, n);
    tok[n] = '\0';
    return true;
}

static bool parse_long(json_cur_t *c, long long *out)
{
    char tok[48];
    if (!parse_number_tok(c, tok, sizeof(tok))) return false;
    char *endp = NULL;
    long long v = strtoll(tok, &endp, 10);
    if (endp == tok || *endp != '\0') return false;
    *out = v;
    return true;
}

static bool parse_double(json_cur_t *c, double *out)
{
    char tok[48];
    if (!parse_number_tok(c, tok, sizeof(tok))) return false;
    char *endp = NULL;
    double v = strtod(tok, &endp);
    if (endp == tok || *endp != '\0') return false;
    *out = v;
    return true;
}

static bool parse_int_array(json_cur_t *c, int *out, int max)
{
    int count = 0;
    if (!expect_char(c, '[')) return false;
    skip_ws(c);
    if (c->p < c->end && *c->p == ']') {
        c->p++;
        return true;
    }
    for (;;) {
        skip_ws(c);
        if (c->p < c->end && (*c->p == 'n' || *c->p == 't' || *c->p == 'f')) {
            if (!skip_value(c, 2)) return false;
        } else {
            char tok[32];
            if (!parse_number_tok(c, tok, sizeof(tok))) return false;
            char *endp = NULL;
            long v = strtol(tok, &endp, 10);
            if (endp == tok || *endp != '\0') return false;
            if (count < max) out[count++] = (int)v;
        }
        skip_ws(c);
        if (c->p < c->end && *c->p == ',') {
            c->p++;
            continue;
        }
        return expect_char(c, ']');
    }
}

static bool skip_value(json_cur_t *c, int depth)
{
    if (depth > 8) return false;
    skip_ws(c);
    if (c->p >= c->end) return false;
    char ch = *c->p;
    if (ch == '"') {
        return parse_string(c, NULL, 0);
    }
    if (ch == '{') {
        c->p++;
        skip_ws(c);
        if (c->p < c->end && *c->p == '}') {
            c->p++;
            return true;
        }
        for (;;) {
            if (!parse_string(c, NULL, 0)) return false;
            if (!expect_char(c, ':')) return false;
            if (!skip_value(c, depth + 1)) return false;
            skip_ws(c);
            if (c->p < c->end && *c->p == ',') {
                c->p++;
                continue;
            }
            return expect_char(c, '}');
        }
    }
    if (ch == '[') {
        c->p++;
        skip_ws(c);
        if (c->p < c->end && *c->p == ']') {
            c->p++;
            return true;
        }
        for (;;) {
            if (!skip_value(c, depth + 1)) return false;
            skip_ws(c);
            if (c->p < c->end && *c->p == ',') {
                c->p++;
                continue;
            }
            return expect_char(c, ']');
        }
    }
    if (c->end - c->p >= 4 && memcmp(c->p, "true", 4) == 0) {
        c->p += 4;
        return true;
    }
    if (c->end - c->p >= 5 && memcmp(c->p, "false", 5) == 0) {
        c->p += 5;
        return true;
    }
    if (c->end - c->p >= 4 && memcmp(c->p, "null", 4) == 0) {
        c->p += 4;
        return true;
    }
    char tok[48];
    return parse_number_tok(c, tok, sizeof(tok));
}

static void set_defaults(hud_nav_data_t *d)
{
    memset(d, 0, sizeof(*d));
    d->dist_m = -1;
    d->time_s = -1;
    d->spd = -1.0;
    d->next_m = -1;
    d->act = -1;
    d->lights = -1;
    d->tl_s = -1;
    d->tl_status = -1;
    d->lane_cur = -1;
    strcpy(d->clock, "");
    strcpy(d->road, "-");
    strcpy(d->next_road, "-");
    strcpy(d->eta, "-");
    strcpy(d->msg, "-");
}

static bool parse_nav_json(const char *json, int len, hud_nav_data_t *d)
{
    set_defaults(d);
    json_cur_t c = { json, json + len };
    skip_ws(&c);
    if (c.p >= c.end || *c.p != '{') return false;
    c.p++;
    skip_ws(&c);
    if (c.p < c.end && *c.p == '}') {
        c.p++;
        return true;
    }
    for (;;) {
        char key[32];
        if (!parse_string(&c, key, sizeof(key))) return false;
        if (!expect_char(&c, ':')) return false;

        bool ok = true;
        long long iv = 0;
        if (strcmp(key, "v") == 0) {
            ok = parse_long(&c, &iv);
            d->v = (int)iv;
        } else if (strcmp(key, "ts") == 0) {
            ok = parse_long(&c, &d->ts);
        } else if (strcmp(key, "clock") == 0) {
            ok = parse_string(&c, d->clock, sizeof(d->clock));
        } else if (strcmp(key, "nav_active") == 0) {
            ok = parse_long(&c, &iv);
            d->nav_active = iv != 0;
        } else if (strcmp(key, "arrived") == 0) {
            ok = parse_long(&c, &iv);
            d->arrived = iv != 0;
        } else if (strcmp(key, "arrival_event") == 0) {
            ok = parse_long(&c, &d->arrival_event);
        } else if (strcmp(key, "amap_connected") == 0) {
            ok = parse_long(&c, &iv);
            d->amap_connected = iv != 0;
        } else if (strcmp(key, "road") == 0) {
            ok = parse_string(&c, d->road, sizeof(d->road));
        } else if (strcmp(key, "next_road") == 0) {
            ok = parse_string(&c, d->next_road, sizeof(d->next_road));
        } else if (strcmp(key, "dist_m") == 0) {
            ok = parse_long(&c, &d->dist_m);
        } else if (strcmp(key, "time_s") == 0) {
            ok = parse_long(&c, &d->time_s);
        } else if (strcmp(key, "eta") == 0) {
            ok = parse_string(&c, d->eta, sizeof(d->eta));
        } else if (strcmp(key, "spd") == 0) {
            ok = parse_double(&c, &d->spd);
        } else if (strcmp(key, "next_m") == 0) {
            ok = parse_long(&c, &d->next_m);
        } else if (strcmp(key, "act") == 0) {
            ok = parse_long(&c, &iv);
            d->act = (int)iv;
        } else if (strcmp(key, "lights") == 0) {
            ok = parse_long(&c, &d->lights);
        } else if (strcmp(key, "tl_s") == 0) {
            ok = parse_long(&c, &d->tl_s);
        } else if (strcmp(key, "tl_status") == 0) {
            ok = parse_long(&c, &d->tl_status);
        } else if (strcmp(key, "lane_n") == 0) {
            ok = parse_long(&c, &iv);
            d->lane_n = (int)iv;
            if (d->lane_n < 0) d->lane_n = 0;
            if (d->lane_n > HUD_NAV_LANE_MAX) d->lane_n = HUD_NAV_LANE_MAX;
        } else if (strcmp(key, "lane_arrow") == 0) {
            ok = parse_int_array(&c, d->lane_arrow, HUD_NAV_LANE_MAX);
        } else if (strcmp(key, "lane_opt") == 0) {
            ok = parse_int_array(&c, d->lane_opt, HUD_NAV_LANE_MAX);
        } else if (strcmp(key, "lane_rec_dir") == 0) {
            ok = parse_int_array(&c, d->lane_rec_dir, HUD_NAV_LANE_MAX);
        } else if (strcmp(key, "lane_cur") == 0) {
            ok = parse_long(&c, &iv);
            d->lane_cur = (int)iv;
        } else if (strcmp(key, "msg") == 0) {
            ok = parse_string(&c, d->msg, sizeof(d->msg));
        } else {
            ok = skip_value(&c, 1);
        }
        if (!ok) return false;

        skip_ws(&c);
        if (c.p < c.end && *c.p == ',') {
            c.p++;
            continue;
        }
        if (c.p < c.end && *c.p == '}') {
            c.p++;
            return true;
        }
        return false;
    }
}

void hud_state_init(void)
{
    portENTER_CRITICAL(&s_lock);
    set_defaults(&s_data);
    s_data.connected = false;
    s_data.has_data = false;
    s_data.last_rx_ms = 0;
    portEXIT_CRITICAL(&s_lock);
    s_bmp_used = 0;
    s_bmp_area = 0;
    s_bmp_total = 0;
    s_bmp_active = false;
}

void hud_state_set_ble_connected(bool connected)
{
    portENTER_CRITICAL(&s_lock);
    s_data.connected = connected;
    if (!connected) {
        s_data.has_data = false;
        s_data.last_rx_ms = 0;
    }
    portEXIT_CRITICAL(&s_lock);
    if (!connected) {
        s_bmp_active = false;
        s_bmp_used = 0;
    }
}

void hud_state_copy(hud_nav_data_t *out)
{
    if (!out) return;
    portENTER_CRITICAL(&s_lock);
    *out = s_data;
    portEXIT_CRITICAL(&s_lock);
}

void hud_state_handle_json(const char *data, int len)
{
    if (!data || len <= 0 || len > 1024) return;
    hud_nav_data_t parsed;
    if (!parse_nav_json(data, len, &parsed)) {
        ESP_LOGW(TAG, "json parse failed (len=%d)", len);
        return;
    }

    bool prev_active = false;
    portENTER_CRITICAL(&s_lock);
    prev_active = s_data.nav_active;
    parsed.connected = s_data.connected;
    parsed.has_data = true;
    parsed.last_rx_ms = esp_timer_get_time() / 1000;
    parsed.json_packets = s_data.json_packets + 1;
    parsed.text_bitmaps = s_data.text_bitmaps;
    s_data = parsed;
    portEXIT_CRITICAL(&s_lock);

    if (prev_active != parsed.nav_active) {
        ESP_LOGI(TAG, "nav_active=%d arrived=%d road=%s next=%s",
                 parsed.nav_active ? 1 : 0, parsed.arrived ? 1 : 0,
                 parsed.road, parsed.next_road);
    }
}

void hud_state_handle_text_packet(const uint8_t *data, int len)
{
    if (!data || len < TEXT_HEADER_SIZE) return;
    if (data[0] != 'N' || data[1] != 'B') return;
    if (data[2] != TEXT_PACKET_VERSION || data[3] != TEXT_PACKET_TYPE) return;

    int area = data[4];
    int flags = data[5];
    int16_t x = (int16_t)(data[6] | (data[7] << 8));
    int16_t y = (int16_t)(data[8] | (data[9] << 8));
    int16_t w = (int16_t)(data[10] | (data[11] << 8));
    int16_t h = (int16_t)(data[12] | (data[13] << 8));
    uint16_t fg = (uint16_t)(data[14] | (data[15] << 8));
    uint16_t bg = (uint16_t)(data[16] | (data[17] << 8));
    int chunk_index = (int)(int16_t)(data[18] | (data[19] << 8));
    int chunk_total = (int)(int16_t)(data[20] | (data[21] << 8));
    int payload = (int)(int16_t)(data[22] | (data[23] << 8));
    if (payload < 0 || payload > len - TEXT_HEADER_SIZE) return;

    if (flags & TEXT_FLAG_CLEAR) {
        s_bmp_active = false;
        s_bmp_used = 0;
        ESP_LOGI(TAG, "text area=%d cleared", area);
        return;
    }

    if (chunk_index <= 0) {
        s_bmp_used = 0;
        s_bmp_area = area;
        s_bmp_total = chunk_total;
        s_bmp_active = true;
    } else if (!s_bmp_active || s_bmp_area != area ||
               chunk_total != s_bmp_total || chunk_index > chunk_total) {
        s_bmp_active = false;
        return;
    }

    if (s_bmp_used + payload > TEXT_BMP_BUF_SIZE) {
        s_bmp_active = false;
        return;
    }
    if (payload > 0) {
        memcpy(s_bmp_buf + s_bmp_used, data + TEXT_HEADER_SIZE, (size_t)payload);
        s_bmp_used += payload;
    }

    if (flags & TEXT_FLAG_LAST) {
        portENTER_CRITICAL(&s_lock);
        s_data.text_bitmaps++;
        portEXIT_CRITICAL(&s_lock);
        ESP_LOGI(TAG, "text bitmap area=%d %dx%d at (%d,%d) len=%d chunks=%d fg=%04x bg=%04x",
                 area, (int)w, (int)h, (int)x, (int)y, s_bmp_used, chunk_total,
                 (unsigned)fg, (unsigned)bg);
        s_bmp_active = false;
        s_bmp_used = 0;
    }
}
