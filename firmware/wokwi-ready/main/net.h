/* See firmware/net.h - this is the same file, copied into the
 * Wokwi project tree so the build picks it up next to main.c. */
#pragma once
#include <stdbool.h>

typedef struct {
    void (*on_set_bpm)(int value);
    void (*on_set_volume)(int value);
    void (*on_set_mode)(const char *mode);
    void (*on_set_running)(bool running);
    void (*on_nudge_bpm)(int delta);
    /* Fires on every MQTT_EVENT_CONNECTED. Use to (re)publish state -
     * net_init() returns before MQTT is up, so doing it eagerly is a no-op. */
    void (*on_mqtt_connected)(void);
} net_cmd_callbacks_t;

void net_init(const net_cmd_callbacks_t *cb);
void net_publish_state(int bpm, int volume, const char *mode,
                       int beats_per_bar, bool running);
void net_publish_tick(int beat, bool accent);
