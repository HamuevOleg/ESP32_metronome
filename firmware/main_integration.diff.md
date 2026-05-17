# Integrating `net.c` into your existing `main.c`

Five small changes. All locations are line numbers from the `main.c`
you sent (the one with `setup()` / `loop()` at the bottom).

## 1. Add the include near the top

After your existing `#include "esp_attr.h"` add:

```c
#include "esp_timer.h"   // already there
#include "net.h"
```

## 2. Add a helper that pushes state to the bridge

Place anywhere above `setup()`:

```c
static void publish_state(void)
{
    net_publish_state(bpm, volume,
                      mode == EDIT_BPM ? "BPM" : "VOL",
                      BEATS_PER_BAR,
                      true /* running flag if you add one later */);
}
```

## 3. Wire the command handlers and start networking in `setup()`

Just before `ESP_LOGI(TAG, "Metronome ready ...");`, add:

```c
static const net_cmd_callbacks_t cb = {
    .on_set_bpm = [](int v){
        if (v < BPM_MIN) v = BPM_MIN;
        if (v > BPM_MAX) v = BPM_MAX;
        if (v != bpm) { bpm = v; restart_beat_timer(); publish_state(); }
    },
    .on_set_volume = [](int v){
        if (v < 0) v = 0; if (v > 100) v = 100;
        if (v != volume) { volume = v; publish_state(); }
    },
    .on_set_mode = [](const char *m){
        mode = (m && m[0] == 'V') ? EDIT_VOL : EDIT_BPM;
        publish_state();
    },
    .on_set_running = [](bool r){ (void)r; /* TODO: wire to esp_timer start/stop */ },
    .on_nudge_bpm = [](int d){
        int v = bpm + d;
        if (v < BPM_MIN) v = BPM_MIN;
        if (v > BPM_MAX) v = BPM_MAX;
        if (v != bpm) { bpm = v; restart_beat_timer(); publish_state(); }
    },
};
net_init(&cb);
publish_state();
```

> NOTE: lambdas above use C++ syntax. Since your file is `main.c`,
> either rename it to `main.cpp` (recommended - keeps everything in
> one place) or convert each lambda to a regular static function.
> If you keep `.c`, here is the equivalent in C:

```c
static void cb_set_bpm(int v) {
    if (v < BPM_MIN) v = BPM_MIN;
    if (v > BPM_MAX) v = BPM_MAX;
    if (v != bpm) { bpm = v; restart_beat_timer(); publish_state(); }
}
static void cb_set_volume(int v) {
    if (v < 0) v = 0; if (v > 100) v = 100;
    if (v != volume) { volume = v; publish_state(); }
}
static void cb_set_mode(const char *m) {
    mode = (m && m[0] == 'V') ? EDIT_VOL : EDIT_BPM;
    publish_state();
}
static void cb_set_running(bool r) { (void)r; }
static void cb_nudge_bpm(int d) {
    int v = bpm + d;
    if (v < BPM_MIN) v = BPM_MIN;
    if (v > BPM_MAX) v = BPM_MAX;
    if (v != bpm) { bpm = v; restart_beat_timer(); publish_state(); }
}
static void cb_mqtt_connected(void) {
    /* Called on initial MQTT connect AND on every reconnect after a WiFi
     * blip. Republishing here guarantees the broker's retained state
     * always reflects the device. Calling publish_state() right after
     * net_init() does NOT work — esp-mqtt is async and not connected yet. */
    publish_state();
}

/* ... inside setup(): */
static const net_cmd_callbacks_t cb = {
    .on_set_bpm        = cb_set_bpm,
    .on_set_volume     = cb_set_volume,
    .on_set_mode       = cb_set_mode,
    .on_set_running    = cb_set_running,
    .on_nudge_bpm      = cb_nudge_bpm,
    .on_mqtt_connected = cb_mqtt_connected,
};
net_init(&cb);
/* Do NOT call publish_state() here - net_init returns before MQTT is
 * up. The initial publish happens automatically from cb_mqtt_connected. */
```

## 4. Publish a tick from `beat_cb`

In `beat_cb`, after `beat_count = (beat_count + 1) % BEATS_PER_BAR;`,
add:

```c
net_publish_tick(beat_count, accent);
```

## 5. Publish state on local changes from the encoder

In `loop()`, replace the encoder block:

```c
if (mode == EDIT_BPM) {
    int v = bpm + d;
    ...
    if (v != bpm) { bpm = v; restart_beat_timer(); }
} else {
    int v = volume + d * 5;
    ...
    volume = v;
}
```

with:

```c
if (mode == EDIT_BPM) {
    int v = bpm + d;
    if (v < BPM_MIN) v = BPM_MIN;
    if (v > BPM_MAX) v = BPM_MAX;
    if (v != bpm) { bpm = v; restart_beat_timer(); publish_state(); }
} else {
    int v = volume + d * 5;
    if (v < 0) v = 0; if (v > 100) v = 100;
    if (v != volume) { volume = v; publish_state(); }
}
```

And in the button handler, after `mode = (mode == EDIT_BPM) ? EDIT_VOL : EDIT_BPM;`
add `publish_state();`.
