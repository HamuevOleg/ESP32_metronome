// Pretend to be the ESP32 firmware. Publishes a few state/tick frames
// against the real public broker so we can verify the bridge end-to-end
// without flashing anything. Exits after the test sequence.

import mqtt from 'mqtt';

const URL = process.env.MQTT_URL || 'mqtt://broker.hivemq.com:1883';
const PREFIX = process.env.MQTT_PREFIX || 'metronome/oleg-kiv-dev/dev01';

const T_STATE = `${PREFIX}/state`;
const T_TICK = `${PREFIX}/tick`;
const T_ONLINE = `${PREFIX}/online`;
const T_CMD = `${PREFIX}/cmd`;

const c = mqtt.connect(URL, {
  clientId: 'fake-esp32-' + Math.random().toString(16).slice(2, 8),
  reconnectPeriod: 2000,
  will: { topic: T_ONLINE, payload: '0', qos: 0, retain: true },
});

let state = { bpm: 120, volume: 50, mode: 'BPM', beats_per_bar: 4, running: true };
let beat = 0;

function pubState() {
  c.publish(T_STATE, JSON.stringify(state), { retain: true });
}
function pubTick() {
  const accent = beat === 0;
  c.publish(T_TICK, JSON.stringify({
    beat, accent, ts_ms: Date.now(),
  }));
  beat = (beat + 1) % state.beats_per_bar;
}

c.on('connect', async () => {
  console.log('[fake-esp32] connected to', URL);
  console.log('[fake-esp32] prefix', PREFIX);
  c.publish(T_ONLINE, '1', { retain: true });
  c.subscribe(T_CMD);
  pubState();

  // Walk through a small scenario: bpm 120 -> 140, volume 50 -> 70
  await sleep(300); state.bpm = 140; pubState();
  await sleep(300); state.volume = 70; pubState();

  // Fire 8 ticks at the current BPM
  const period = 60000 / state.bpm;
  for (let i = 0; i < 8; i++) {
    await sleep(period);
    pubTick();
  }

  await sleep(200);
  c.publish(T_ONLINE, '0', { retain: true });
  await sleep(200);
  c.end(false, () => process.exit(0));
});

c.on('message', (topic, payload) => {
  if (topic === T_CMD) {
    console.log('[fake-esp32] CMD', payload.toString());
  }
});

c.on('error', (e) => console.error('[fake-esp32] error', e.message));

function sleep(ms) { return new Promise(r => setTimeout(r, ms)); }
