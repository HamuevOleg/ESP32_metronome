# metronome-server

Node.js bridge: subscribes to ESP32 metronome MQTT topics and re-broadcasts them to the
Vue UI over Socket.IO. Also forwards UI commands back to the device.

## Run

```powershell
cd server
npm install
copy .env.example .env   # or: cp .env.example .env
npm run dev
```

Default endpoint: `http://localhost:3001`
Health probe:    `http://localhost:3001/api/health`

## MQTT topics (prefix from `.env`, default `metronome/oleg-kiv-dev/dev01`)

| Direction | Topic              | Payload                                           |
|-----------|--------------------|---------------------------------------------------|
| ESP -> srv | `<prefix>/state`   | `{"bpm":120,"volume":50,"mode":"BPM","beats_per_bar":4,"running":true}` |
| ESP -> srv | `<prefix>/tick`    | `{"beat":0,"accent":true,"ts_ms":12345}`          |
| ESP -> srv | `<prefix>/online`  | `"1"` retained, LWT `"0"`                         |
| srv -> ESP | `<prefix>/cmd`     | `{"action":"set_bpm","value":140}` and similar    |

## Commands the UI can send

| action        | value                        | meaning                          |
|---------------|------------------------------|----------------------------------|
| `set_bpm`     | int 30..300                  | absolute BPM                     |
| `set_volume`  | int 0..100                   | absolute volume %                |
| `set_mode`    | `"BPM"` or `"VOL"`           | which param the encoder edits    |
| `set_running` | bool                         | start/stop the click             |
| `nudge_bpm`   | signed int -50..50           | delta to current BPM             |
