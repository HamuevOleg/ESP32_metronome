# wokwi-ready - drop-in Wokwi project

Complete ESP-IDF project with WiFi + MQTT already wired into `main.c`.
You should NOT need to edit C code unless you want to change the topic
prefix or broker.

## Files

```
wokwi-ready/
  CMakeLists.txt          # top-level IDF project
  sdkconfig.defaults      # MQTT + WiFi + stack sizes
  wokwi.toml              # points Wokwi at the built binary
  diagram.json            # same wiring as your local diagram
  main/
    main.c                # metronome + 5 net integration edits applied
    net.c                 # WiFi STA + esp-mqtt + cJSON cmd parser
    net.h                 # public API
    CMakeLists.txt        # component sources + REQUIRES list
```

## Topic prefix

Edit one constant in `main/net.c` if you change it on the server:

```c
#define MQTT_PREFIX  "metronome/oleg-kiv-dev/dev01"
```

It MUST match `MQTT_PREFIX` in `server/.env`.

## How to use in Wokwi

### Option A - Wokwi for VS Code (recommended)

1. `idf.py build` locally (or use Wokwi VS Code extension's build).
2. Open `wokwi-ready/` as the project folder.
3. Press F1 -> "Wokwi: Start Simulator".

### Option B - Wokwi web

1. Create a new ESP32 (ESP-IDF) project at https://wokwi.com.
2. Paste `main/main.c`, then add `main/net.c` and `main/net.h` as
   new files (use the "+" tab inside the editor).
3. Paste `main/CMakeLists.txt`, `CMakeLists.txt`, `sdkconfig.defaults`,
   `diagram.json` into their respective places.
4. Press Play. If the build server is busy, retry in a minute.

## What changed vs your original main.c

1. Entry point is `app_main()` again (not `setup()/loop()`). This
   matches the pure ESP-IDF template Wokwi expects.
2. `static volatile bool running` added; `beat_cb` and
   `restart_beat_timer` honour it.
3. `cb_set_*` callbacks wire UI commands from MQTT to local state.
4. `net_publish_tick()` fires from `beat_cb` after each tick.
5. `publish_state()` fires after every encoder/button change.
6. OLED shows `[II]` in the top row when running == false.
