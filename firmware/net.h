/* ============================================================
 *  net.h - WiFi + MQTT glue for the ESP32 metronome.
 *
 *  Drop-in module. Compile alongside main.c (add to
 *  main/CMakeLists.txt SRCS list). Requires ESP-IDF components:
 *      esp_wifi nvs_flash mqtt esp_event esp_netif json
 *
 *  Wokwi note: connects to "Wokwi-GUEST" (open) by default.
 *  Override via menuconfig or by editing the defines below.
 * ============================================================ */
#pragma once
#include <stdbool.h>

/* ---- Hooks the firmware exposes to the bridge ---- */
typedef struct {
    void (*on_set_bpm)(int value);                /* 30..300 */
    void (*on_set_volume)(int value);             /* 0..100  */
    void (*on_set_mode)(const char *mode);        /* "BPM" or "VOL" */
    void (*on_set_running)(bool running);
    void (*on_nudge_bpm)(int delta);              /* signed   */
    /* Fires every time esp-mqtt reaches MQTT_EVENT_CONNECTED (initial
     * connect and any reconnect). Use this hook to (re)publish the
     * device's current state — net_init() returns BEFORE the async
     * client is up, so calling net_publish_state() right after
     * net_init() is a no-op. */
    void (*on_mqtt_connected)(void);
} net_cmd_callbacks_t;

/* Call once in setup() AFTER the metronome state is initialised. */
void net_init(const net_cmd_callbacks_t *cb);

/* Push the current parameter set. Cheap, throttled internally. */
void net_publish_state(int bpm, int volume, const char *mode,
                       int beats_per_bar, bool running);

/* Push a beat. Safe to call from esp_timer callbacks. */
void net_publish_tick(int beat, bool accent);
