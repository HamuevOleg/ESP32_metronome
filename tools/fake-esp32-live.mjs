// Continuous fake ESP32 for the Docker demo. Ticks forever at the
// current BPM and slowly wanders BPM/volume so the UI looks alive.

import mqtt from 'mqtt';

const URL = process.env.MQTT_URL || 'mqtt://broker.hivemq.com:1883';
const PREFIX = process.env.MQTT_PREFIX || 'metronome/oleg-kiv-dev/dev01';

const T_STATE = `${PREFIX}/state`;
const T_TICK = `${PREFIX}/tick`;
const T_ONLINE = `${PREFIX}/online`;
const T_CMD = `${PREFIX}/cmd`;

const c = mqtt.connect(URL, {
  clientId: 'fake-esp32-live-' + Math.random().toString(16).slice(2, 8),
  reconnectPeriod: 2000,
  will: { topic: T_ONLINE, payload: '0', qos: 0, retain: true },
});

const state = {
  bpm: 96,
  volume: 50,
  mode: 'BPM',
  beats_per_bar: 4,
  running: true,
};
let beat = 0;
let beatTimer = null;
let wanderTimer = null;

function pubState() {
  c.publish(T_STATE, JSON.stringify(state), { retain: true });
}

function pubTick() {
  if (!state.running) return;
  const accent = beat === 0;
  c.publish(T_TICK, JSON.stringify({
    beat, accent, ts_ms: Date.now(),
  }));
  beat = (beat + 1) % state.beats_per_bar;
}

function rescheduleBeats() {
  if (beatTimer) clearInterval(beatTimer);
  const periodMs = 60000 / state.bpm;
  beatTimer = setInterval(pubTick, periodMs);
}

function wander() {
  // Every ~12 s tweak BPM by ±5 within [70, 160], every ~25s nudge volume.
  if (Math.random() < 0.5) {
    const step = (Math.random() < 0.5 ? -1 : 1) * 5;
    state.bpm = Math.max(70, Math.min(160, state.bpm + step));
    rescheduleBeats();
  } else {
    const step = (Math.random() < 0.5 ? -1 : 1) * 10;
    state.volume = Math.max(20, Math.min(90, state.volume + step));
  }
  pubState();
}

c.on('connect', () => {
  console.log('[fake-esp32-live] connected to', URL);
  console.log('[fake-esp32-live] prefix', PREFIX);
  c.publish(T_ONLINE, '1', { retain: true });
  c.subscribe(T_CMD);
  pubState();
  rescheduleBeats();
  wanderTimer = setInterval(wander, 12_000);
});

c.on('message', (topic, payload) => {
  if (topic !== T_CMD) return;
  let cmd;
  try { cmd = JSON.parse(payload.toString()); }
  catch { return; }
  switch (cmd.action) {
    case 'set_bpm':
      state.bpm = Math.max(30, Math.min(300, Number(cmd.value) || state.bpm));
      rescheduleBeats(); break;
    case 'set_volume':
      state.volume = Math.max(0, Math.min(100, Number(cmd.value) || 0)); break;
    case 'set_mode':
      state.mode = cmd.value === 'VOL' ? 'VOL' : 'BPM'; break;
    case 'set_running':
      state.running = !!cmd.value;
      if (state.running) rescheduleBeats();
      else if (beatTimer) { clearInterval(beatTimer); beatTimer = null; }
      break;
    case 'nudge_bpm':
      state.bpm = Math.max(30, Math.min(300, state.bpm + (Number(cmd.value) || 0)));
      rescheduleBeats(); break;
  }
  console.log('[fake-esp32-live] cmd', cmd, '->', { bpm: state.bpm, vol: state.volume, mode: state.mode, running: state.running });
  pubState();
});

function shutdown() {
  console.log('[fake-esp32-live] shutting down');
  if (beatTimer) clearInterval(beatTimer);
  if (wanderTimer) clearInterval(wanderTimer);
  c.publish(T_ONLINE, '0', { retain: true }, () => {
    c.end(false, () => process.exit(0));
  });
}
process.on('SIGTERM', shutdown);
process.on('SIGINT', shutdown);

c.on('error', (e) => console.error('[fake-esp32-live] error', e.message));
