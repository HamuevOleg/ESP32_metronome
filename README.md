# ESP32 metronome

Annual university project. A Wokwi-simulated ESP32 metronome (rotary encoder
+ OLED + piezo buzzer) bridged to a modern Vue control surface over MQTT.

```
  [ Wokwi ESP32 ]                     [ Node bridge ]                    [ Vue UI ]
  main.c + net.c   --MQTT-->   broker.hivemq.com   --MQTT-->   server   --WS-->   browser
       ^                                                          |
       +--------------- commands ---------------------------------+
```

The firmware publishes `state` and per-beat `tick` events to a public MQTT broker.
The Node server subscribes, rebroadcasts to the browser over Socket.IO, and
forwards user commands back to the device.

## Folders

| Folder        | What it is                                                       |
|---------------|------------------------------------------------------------------|
| `server/`     | Node 18+ MQTT <-> WebSocket bridge (Express + Socket.IO)         |
| `client/`     | Vue 3 + Vite dashboard with BPM, beat grid, volume, OLED mirror  |
| `firmware/`   | `net.c` + `net.h` to drop into your existing ESP-IDF project     |

## Run order

### 1. Server

```powershell
cd server
npm install
copy .env.example .env
npm run dev
```

Listens on `http://localhost:3001`. Health probe: `GET /api/health`.

### 2. Client

```powershell
cd client
npm install
npm run dev
```

Open `http://localhost:5173`. The "BRIDGE" pill should light up.

### 3. ESP32

Follow `firmware/README.md`:
1. Drop `net.c` / `net.h` into your `main/` folder.
2. Update `main/CMakeLists.txt` and `sdkconfig.defaults`.
3. Apply the five edits from `firmware/main_integration.diff.md` to `main.c`.
4. Run on Wokwi - it connects to `Wokwi-GUEST` and the same HiveMQ topic prefix.

The "ESP32" pill in the UI lights up when the device's retained `online=1`
message comes through. After that you see BPM/volume changes from the encoder
in real time, and the beat row pulses on every tick from the firmware.

## Bidirectional control

Anything you do in the browser (slider, presets, +/-1, +/-5, TAP, Play/Pause,
BPM<->VOL mode toggle) ships a JSON command over WebSocket, which the bridge
relays as MQTT to `<prefix>/cmd`. The firmware's `handle_cmd` parses it and
calls the matching callback you wired in `setup()`.

## Topic prefix

Default is `metronome/oleg-kiv-dev/dev01`. Change it in two places that MUST
agree:
- `server/.env`           - `MQTT_PREFIX`
- `firmware/net.c`        - `#define MQTT_PREFIX`

The public broker has thousands of strangers on it; keep this prefix unique.

## Why MQTT and not a direct WebSocket to the ESP32

Wokwi's simulated WiFi only routes to the public internet via Wokwi-GUEST -
it cannot reach your localhost server directly. A public MQTT broker is the
simplest meeting point both sides can talk to. The bridge then puts a normal
WebSocket between the broker and the browser so the UI stays snappy and
can serve multiple tabs.
