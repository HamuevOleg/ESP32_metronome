# metronome-client

Vue 3 + Vite UI. Connects to the Node bridge over Socket.IO and shows BPM, volume, beat,
and an OLED mirror. Sends commands back to the ESP32.

## Run

```powershell
cd client
npm install
npm run dev
```

Open http://localhost:5173

By default the client expects the bridge at `http://localhost:3001`.
To override:

```powershell
$env:VITE_SERVER_URL = "http://192.168.1.10:3001"
npm run dev
```
