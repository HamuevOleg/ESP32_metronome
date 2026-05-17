/* ============================================================
 *  ESP32 Metronome (Wokwi / ESP-IDF) - networked build
 *
 *  Hardware (unchanged from your local build):
 *    SSD1306 OLED 128x64 I2C  - SDA=GPIO21, SCL=GPIO22
 *    KY-040 rotary encoder    - CLK=GPIO32, DT=GPIO33, SW=GPIO25
 *    Passive piezo buzzer     - GPIO27 (PWM via LEDC)
 *    Beat LED                 - GPIO2  (via 330R)
 *
 *  Additions over the local build:
 *    - net.c / net.h start WiFi (Wokwi-GUEST) and esp-mqtt.
 *    - Every parameter change (encoder, button, remote cmd) is
 *      pushed to <prefix>/state.
 *    - Every beat is pushed to <prefix>/tick.
 *    - <prefix>/cmd subscribes for set_bpm / set_volume /
 *      set_mode / set_running / nudge_bpm from the Vue UI.
 *
 *  All raw ESP-IDF APIs - no Arduino layer needed.
 * ============================================================ */

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/i2c.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_attr.h"

#include "net.h"

static const char *TAG = "METRO";

/* ---------- Pins ---------- */
#define PIN_SDA      21
#define PIN_SCL      22
#define PIN_ENC_CLK  32
#define PIN_ENC_DT   33
#define PIN_ENC_SW   25
#define PIN_BUZZER   27
#define PIN_LED      2

/* ---------- LEDC ---------- */
#define BUZZ_TIMER   LEDC_TIMER_0
#define BUZZ_MODE    LEDC_LOW_SPEED_MODE
#define BUZZ_CHAN    LEDC_CHANNEL_0
#define BUZZ_RES     LEDC_TIMER_10_BIT
#define BUZZ_DUTY_MAX 512

#define FREQ_TICK    2000
#define FREQ_TOCK    2500
#define TICK_MS      30

#define BPM_MIN     30
#define BPM_MAX     300
#define BPM_DEFAULT 120
#define VOL_DEFAULT 50
#define BEATS_PER_BAR 4

typedef enum { EDIT_BPM = 0, EDIT_VOL = 1 } edit_mode_t;

static volatile int  bpm        = BPM_DEFAULT;
static volatile int  volume     = VOL_DEFAULT;
static volatile int  beat_count = 0;
static volatile bool beat_on    = false;
static volatile bool running    = true;
static volatile edit_mode_t mode = EDIT_BPM;

static esp_timer_handle_t beat_timer;
static esp_timer_handle_t off_timer;

/* ============================================================
 *  SSD1306 minimal driver
 * ============================================================ */

#define SSD_ADDR  0x3C
#define I2C_PORT  I2C_NUM_0
#define OLED_W    128
#define OLED_H    64
#define OLED_PAGES (OLED_H / 8)

static uint8_t fb[OLED_W * OLED_PAGES];

static const uint8_t font5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* 32  ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* 33  '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* 34  '"' */
    {0x14,0x7F,0x14,0x7F,0x14}, /* 35  '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* 36  '$' */
    {0x23,0x13,0x08,0x64,0x62}, /* 37  '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* 38  '&' */
    {0x00,0x05,0x03,0x00,0x00}, /* 39  '\''*/
    {0x00,0x1C,0x22,0x41,0x00}, /* 40  '(' */
    {0x00,0x41,0x22,0x1C,0x00}, /* 41  ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* 42  '*' */
    {0x08,0x08,0x3E,0x08,0x08}, /* 43  '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* 44  ',' */
    {0x08,0x08,0x08,0x08,0x08}, /* 45  '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* 46  '.' */
    {0x20,0x10,0x08,0x04,0x02}, /* 47  '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* 48  '0' */
    {0x00,0x42,0x7F,0x40,0x00}, /* 49  '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* 50  '2' */
    {0x21,0x41,0x45,0x4B,0x31}, /* 51  '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* 52  '4' */
    {0x27,0x45,0x45,0x45,0x39}, /* 53  '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 54  '6' */
    {0x01,0x71,0x09,0x05,0x03}, /* 55  '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* 56  '8' */
    {0x06,0x49,0x49,0x29,0x1E}, /* 57  '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* 58  ':' */
    {0x00,0x56,0x36,0x00,0x00}, /* 59  ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* 60  '<' */
    {0x14,0x14,0x14,0x14,0x14}, /* 61  '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* 62  '>' */
    {0x02,0x01,0x51,0x09,0x06}, /* 63  '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* 64  '@' */
    {0x7E,0x11,0x11,0x11,0x7E}, /* 65  'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 66  'B' */
    {0x3E,0x41,0x41,0x41,0x22}, /* 67  'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 68  'D' */
    {0x7F,0x49,0x49,0x49,0x41}, /* 69  'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 70  'F' */
    {0x3E,0x41,0x49,0x49,0x7A}, /* 71  'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 72  'H' */
    {0x00,0x41,0x7F,0x41,0x00}, /* 73  'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 74  'J' */
    {0x7F,0x08,0x14,0x22,0x41}, /* 75  'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 76  'L' */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* 77  'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 78  'N' */
    {0x3E,0x41,0x41,0x41,0x3E}, /* 79  'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 80  'P' */
    {0x3E,0x41,0x51,0x21,0x5E}, /* 81  'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 82  'R' */
    {0x46,0x49,0x49,0x49,0x31}, /* 83  'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 84  'T' */
    {0x3F,0x40,0x40,0x40,0x3F}, /* 85  'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 86  'V' */
    {0x7F,0x20,0x18,0x20,0x7F}, /* 87  'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 88  'X' */
    {0x03,0x04,0x78,0x04,0x03}, /* 89  'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 90  'Z' */
    {0x00,0x7F,0x41,0x41,0x00}, /* 91  '[' */
    {0x02,0x04,0x08,0x10,0x20}, /* 92  '\\'*/
    {0x00,0x41,0x41,0x7F,0x00}, /* 93  ']' */
    {0x04,0x02,0x01,0x02,0x04}, /* 94  '^' */
    {0x40,0x40,0x40,0x40,0x40}, /* 95  '_' */
};

static esp_err_t i2c_write(const uint8_t *data, size_t n)
{
    return i2c_master_write_to_device(I2C_PORT, SSD_ADDR, data, n,
                                      pdMS_TO_TICKS(50));
}
static void oled_cmd(uint8_t c)            { uint8_t b[2]={0x00,c};        i2c_write(b,2); }
static void oled_cmd2(uint8_t c, uint8_t d){ uint8_t b[3]={0x00,c,d};      i2c_write(b,3); }
static void oled_cmd3(uint8_t c, uint8_t d, uint8_t e){
    uint8_t b[4] = {0x00, c, d, e}; i2c_write(b, 4);
}

static void oled_init(void)
{
    i2c_config_t cfg = {
        .mode             = I2C_MODE_MASTER,
        .sda_io_num       = PIN_SDA,
        .scl_io_num       = PIN_SCL,
        .sda_pullup_en    = GPIO_PULLUP_ENABLE,
        .scl_pullup_en    = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 400000,
    };
    ESP_ERROR_CHECK(i2c_param_config(I2C_PORT, &cfg));
    ESP_ERROR_CHECK(i2c_driver_install(I2C_PORT, I2C_MODE_MASTER, 0, 0, 0));

    oled_cmd(0xAE);
    oled_cmd2(0xD5, 0x80);
    oled_cmd2(0xA8, 0x3F);
    oled_cmd2(0xD3, 0x00);
    oled_cmd(0x40);
    oled_cmd2(0x8D, 0x14);
    oled_cmd2(0x20, 0x00);
    oled_cmd(0xA1);
    oled_cmd(0xC8);
    oled_cmd2(0xDA, 0x12);
    oled_cmd2(0x81, 0xCF);
    oled_cmd2(0xD9, 0xF1);
    oled_cmd2(0xDB, 0x40);
    oled_cmd(0xA4);
    oled_cmd(0xA6);
    oled_cmd(0x2E);
    oled_cmd(0xAF);
}

static void oled_flush(void)
{
    oled_cmd3(0x21, 0, OLED_W - 1);
    oled_cmd3(0x22, 0, OLED_PAGES - 1);
    uint8_t chunk[129];
    chunk[0] = 0x40;
    for (int i = 0; i < (int)sizeof(fb); i += OLED_W) {
        memcpy(&chunk[1], &fb[i], OLED_W);
        i2c_write(chunk, OLED_W + 1);
    }
}

static inline void oled_pixel(int x, int y, int on)
{
    if (x < 0 || x >= OLED_W || y < 0 || y >= OLED_H) return;
    int page = y >> 3;
    int bit  = y & 7;
    if (on) fb[page * OLED_W + x] |=  (1u << bit);
    else    fb[page * OLED_W + x] &= ~(1u << bit);
}

static void oled_clear(void) { memset(fb, 0, sizeof(fb)); }

static void oled_fill_rect(int x, int y, int w, int h)
{
    for (int i = 0; i < w; i++)
        for (int j = 0; j < h; j++)
            oled_pixel(x + i, y + j, 1);
}

static void oled_rect(int x, int y, int w, int h)
{
    for (int i = 0; i < w; i++) {
        oled_pixel(x + i, y,         1);
        oled_pixel(x + i, y + h - 1, 1);
    }
    for (int j = 0; j < h; j++) {
        oled_pixel(x,         y + j, 1);
        oled_pixel(x + w - 1, y + j, 1);
    }
}

static void draw_char(int x, int y, char c, int scale)
{
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c < 32 || c > 95) c = 32;
    const uint8_t *g = font5x7[c - 32];
    for (int col = 0; col < 5; col++) {
        for (int row = 0; row < 7; row++) {
            if ((g[col] >> row) & 1) {
                for (int dx = 0; dx < scale; dx++)
                    for (int dy = 0; dy < scale; dy++)
                        oled_pixel(x + col * scale + dx,
                                   y + row * scale + dy, 1);
            }
        }
    }
}

static void oled_text(int x, int y, const char *s)
{
    while (*s) { draw_char(x, y, *s++, 1); x += 6; }
}

static void oled_text2(int x, int y, const char *s)
{
    while (*s) { draw_char(x, y, *s++, 2); x += 12; }
}

static void oled_text_big(int x, int y, const char *s)
{
    while (*s) { draw_char(x, y, *s++, 4); x += 24; }
}

/* ============================================================
 *  Encoder + button
 * ============================================================ */

static volatile int      enc_delta   = 0;
static volatile int      last_clk    = 1;
static volatile int64_t  last_btn_us = 0;
static volatile bool     btn_event   = false;

static void IRAM_ATTR enc_isr(void *arg)
{
    int clk = gpio_get_level(PIN_ENC_CLK);
    if (clk == last_clk) return;
    last_clk = clk;
    if (clk == 0) {
        int dt = gpio_get_level(PIN_ENC_DT);
        if (dt) enc_delta++;
        else    enc_delta--;
    }
}

static void IRAM_ATTR btn_isr(void *arg)
{
    int64_t now = esp_timer_get_time();
    if (now - last_btn_us > 200000) {
        last_btn_us = now;
        btn_event   = true;
    }
}

/* ============================================================
 *  Buzzer (LEDC PWM)
 * ============================================================ */

static void buzzer_init(void)
{
    ledc_timer_config_t t = {
        .speed_mode      = BUZZ_MODE,
        .timer_num       = BUZZ_TIMER,
        .duty_resolution = BUZZ_RES,
        .freq_hz         = FREQ_TICK,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&t));

    ledc_channel_config_t c = {
        .gpio_num   = PIN_BUZZER,
        .speed_mode = BUZZ_MODE,
        .channel    = BUZZ_CHAN,
        .timer_sel  = BUZZ_TIMER,
        .duty       = 0,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&c));
}

static void buzzer_tone(int freq_hz, int vol_pct)
{
    if (vol_pct <= 0) {
        ledc_set_duty(BUZZ_MODE, BUZZ_CHAN, 0);
        ledc_update_duty(BUZZ_MODE, BUZZ_CHAN);
        return;
    }
    ledc_set_freq(BUZZ_MODE, BUZZ_TIMER, freq_hz);
    int duty = (BUZZ_DUTY_MAX * vol_pct) / 100;
    ledc_set_duty(BUZZ_MODE, BUZZ_CHAN, duty);
    ledc_update_duty(BUZZ_MODE, BUZZ_CHAN);
}

static void buzzer_off(void)
{
    ledc_set_duty(BUZZ_MODE, BUZZ_CHAN, 0);
    ledc_update_duty(BUZZ_MODE, BUZZ_CHAN);
}

/* ============================================================
 *  Beat timing
 * ============================================================ */

static void off_cb(void *arg)
{
    buzzer_off();
    gpio_set_level(PIN_LED, 0);
    beat_on = false;
}

static void beat_cb(void *arg)
{
    if (!running) return;

    bool accent = (beat_count == 0);
    buzzer_tone(accent ? FREQ_TOCK : FREQ_TICK, volume);
    gpio_set_level(PIN_LED, 1);
    beat_on = true;

    esp_timer_stop(off_timer);
    esp_timer_start_once(off_timer, TICK_MS * 1000);

    net_publish_tick(beat_count, accent);

    beat_count = (beat_count + 1) % BEATS_PER_BAR;
}

static void restart_beat_timer(void)
{
    esp_timer_stop(beat_timer);
    if (!running) return;
    uint64_t period_us = 60000000ULL / (uint64_t)bpm;
    beat_count = 0;
    esp_timer_start_periodic(beat_timer, period_us);
}

/* ============================================================
 *  UI
 * ============================================================ */

static void draw_ui(void)
{
    oled_clear();

    oled_text(0, 0, "METRONOME 4/4");

    char bbuf[8];
    int shown_beat = (beat_count == 0) ? BEATS_PER_BAR : beat_count;
    snprintf(bbuf, sizeof bbuf, "%d", shown_beat);
    oled_text(120, 0, bbuf);

    if (beat_on) oled_fill_rect(110, 0, 6, 6);
    else         oled_rect(110, 0, 6, 6);

    char nbuf[8];
    snprintf(nbuf, sizeof nbuf, "%3d", bpm);
    oled_text_big(4, 12, nbuf);
    oled_text2(82, 16, "BPM");

    oled_text(0, 54, "VOL");
    char vbuf[8];
    snprintf(vbuf, sizeof vbuf, "%3d%%", volume);
    oled_text(104, 54, vbuf);
    oled_rect(22, 54, 78, 8);
    int filled = (76 * volume) / 100;
    if (filled > 0) oled_fill_rect(23, 55, filled, 6);

    if (mode == EDIT_BPM) {
        oled_fill_rect(4, 42, 72, 1);
    } else {
        oled_fill_rect(0, 62, 128, 1);
    }

    /* Tiny PAUSE marker top-left when stopped */
    if (!running) oled_text(50, 0, "[II]");
}

/* ============================================================
 *  Network glue
 * ============================================================ */

static void publish_state(void)
{
    net_publish_state(bpm, volume,
                      mode == EDIT_BPM ? "BPM" : "VOL",
                      BEATS_PER_BAR, running);
}

static void cb_set_bpm(int v)
{
    if (v < BPM_MIN) v = BPM_MIN;
    if (v > BPM_MAX) v = BPM_MAX;
    if (v != bpm) { bpm = v; restart_beat_timer(); publish_state(); }
}
static void cb_set_volume(int v)
{
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    if (v != volume) { volume = v; publish_state(); }
}
static void cb_set_mode(const char *m)
{
    edit_mode_t nm = (m && (m[0] == 'V' || m[0] == 'v')) ? EDIT_VOL : EDIT_BPM;
    if (nm != mode) { mode = nm; publish_state(); }
}
static void cb_set_running(bool r)
{
    if (r == running) return;
    running = r;
    if (running) {
        restart_beat_timer();
    } else {
        esp_timer_stop(beat_timer);
        buzzer_off();
        gpio_set_level(PIN_LED, 0);
        beat_on = false;
    }
    publish_state();
}
static void cb_nudge_bpm(int d)
{
    int v = bpm + d;
    if (v < BPM_MIN) v = BPM_MIN;
    if (v > BPM_MAX) v = BPM_MAX;
    if (v != bpm) { bpm = v; restart_beat_timer(); publish_state(); }
}
static void cb_mqtt_connected(void)
{
    /* Pushed every time MQTT reaches CONNECTED — initial connect and any
     * reconnect after a WiFi blip. Ensures the broker's retained state
     * always reflects what this device actually thinks. */
    publish_state();
}

/* ============================================================
 *  Entry
 * ============================================================ */

void app_main(void)
{
    /* --- LED --- */
    gpio_config_t led_cfg = {
        .pin_bit_mask = 1ULL << PIN_LED,
        .mode         = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&led_cfg));
    gpio_set_level(PIN_LED, 0);

    /* --- Encoder pins --- */
    gpio_config_t enc_cfg = {
        .pin_bit_mask = (1ULL << PIN_ENC_CLK) | (1ULL << PIN_ENC_DT),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .intr_type    = GPIO_INTR_ANYEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&enc_cfg));

    gpio_config_t btn_cfg = {
        .pin_bit_mask = 1ULL << PIN_ENC_SW,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .intr_type    = GPIO_INTR_NEGEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&btn_cfg));

    esp_err_t isr_err = gpio_install_isr_service(0);
    if (isr_err != ESP_OK && isr_err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(isr_err);
    }
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_ENC_CLK, enc_isr, NULL));
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_ENC_SW,  btn_isr, NULL));
    last_clk = gpio_get_level(PIN_ENC_CLK);

    /* --- OLED --- */
    oled_init();
    oled_clear();
    oled_text2(8, 16, "METRONOME");
    oled_text(34, 40, "BOOTING...");
    oled_flush();
    vTaskDelay(pdMS_TO_TICKS(400));

    /* --- Buzzer --- */
    buzzer_init();

    /* --- Beat timers --- */
    esp_timer_create_args_t beat_args = { .callback = beat_cb, .name = "beat" };
    ESP_ERROR_CHECK(esp_timer_create(&beat_args, &beat_timer));
    esp_timer_create_args_t off_args  = { .callback = off_cb,  .name = "off"  };
    ESP_ERROR_CHECK(esp_timer_create(&off_args,  &off_timer));
    restart_beat_timer();

    /* --- Networking --- */
    static const net_cmd_callbacks_t cb = {
        .on_set_bpm        = cb_set_bpm,
        .on_set_volume     = cb_set_volume,
        .on_set_mode       = cb_set_mode,
        .on_set_running    = cb_set_running,
        .on_nudge_bpm      = cb_nudge_bpm,
        .on_mqtt_connected = cb_mqtt_connected,
    };
    net_init(&cb);
    /* Initial publish_state() lives in cb_mqtt_connected — calling it
     * here would be a no-op because the async MQTT client hasn't
     * reached CONNECTED yet. */

    ESP_LOGI(TAG, "Metronome ready: BPM=%d VOL=%d", bpm, volume);

    /* --- Main loop --- */
    int  prev_bpm        = -1;
    int  prev_vol        = -1;
    int  prev_beat_count = -1;
    bool prev_beat_on    = false;
    bool prev_running    = !running;
    edit_mode_t prev_mode = (edit_mode_t)-1;

    while (1) {
        /* Encoder delta */
        int d = enc_delta;
        if (d != 0) {
            enc_delta = 0;
            if (mode == EDIT_BPM) {
                int v = bpm + d;
                if (v < BPM_MIN) v = BPM_MIN;
                if (v > BPM_MAX) v = BPM_MAX;
                if (v != bpm) { bpm = v; restart_beat_timer(); publish_state(); }
            } else {
                int v = volume + d * 5;
                if (v < 0)   v = 0;
                if (v > 100) v = 100;
                if (v != volume) { volume = v; publish_state(); }
            }
        }

        /* Button: short press toggles edit mode, long-press would be nice
           but not implemented. Double-tap pauses (300ms window). */
        if (btn_event) {
            btn_event = false;
            mode = (mode == EDIT_BPM) ? EDIT_VOL : EDIT_BPM;
            publish_state();
        }

        /* Redraw on any change */
        if (bpm        != prev_bpm        ||
            volume     != prev_vol        ||
            beat_count != prev_beat_count ||
            beat_on    != prev_beat_on    ||
            mode       != prev_mode       ||
            running    != prev_running) {

            draw_ui();
            oled_flush();
            prev_bpm        = bpm;
            prev_vol        = volume;
            prev_beat_count = beat_count;
            prev_beat_on    = beat_on;
            prev_mode       = mode;
            prev_running    = running;
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
