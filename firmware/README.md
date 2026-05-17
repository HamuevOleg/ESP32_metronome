# Firmware add-on - WiFi + MQTT bridge

`net.c` + `net.h` plug into your existing `main.c` and expose:

- `net_init(cb)` - brings WiFi up (Wokwi-GUEST by default) and connects to
  `mqtt://broker.hivemq.com:1883`.
- `net_publish_state(bpm, volume, mode, beats_per_bar, running)` - call after
  any parameter change (encoder, button, remote command).
- `net_publish_tick(beat, accent)` - call from your `beat_cb()`.
- Commands from the bridge (`<prefix>/cmd`) are parsed and dispatched
  through the callbacks you provide in `net_cmd_callbacks_t`.

## Files

| File                            | Purpose                                       |
|---------------------------------|-----------------------------------------------|
| `net.h`                         | Public API + callback struct                  |
| `net.c`                         | WiFi STA + esp-mqtt client + cJSON parser     |
| `CMakeLists.txt.example`        | What your `main/CMakeLists.txt` should look like |
| `sdkconfig.add.txt`             | sdkconfig defaults to merge                   |
| `main_integration.diff.md`      | Five edits to apply to your existing `main.c` |

## How the topic prefix works

`MQTT_PREFIX` is defined in `net.c` (currently `metronome/oleg-kiv-dev/dev01`)
and MUST match `MQTT_PREFIX` in `server/.env`. If two students try the same
prefix on the public broker they will get each other's beats - keep it
unique per device.

## Quick checklist

1. Drop `net.c` and `net.h` into your `main/` folder next to `main.c`.
2. Replace `main/CMakeLists.txt` with the contents of
   `CMakeLists.txt.example` in this folder.
3. Append `sdkconfig.add.txt` to your `sdkconfig.defaults`.
4. Apply the five edits from `main_integration.diff.md` to `main.c`.
5. Build and run in Wokwi. The OLED still works locally; meanwhile the
   bridge starts receiving state/tick messages and the Vue UI lights up.

## Wokwi WiFi

`Wokwi-GUEST` is the open network Wokwi exposes for free. No `wokwi.toml`
changes are needed - the firmware just calls `esp_wifi_*` like normal.

## TLS / production

If you later move off the public broker, swap `MQTT_BROKER_URI` to
`mqtts://...` and embed a CA cert. The skeleton in `net.c` is ready
for it (`CONFIG_MQTT_TRANSPORT_SSL=y` is already on).
