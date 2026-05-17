import 'dotenv/config';
import http from 'node:http';
import path from 'node:path';
import fs from 'node:fs';
import express from 'express';
import cors from 'cors';
import mqtt from 'mqtt';
import { Server as SocketIOServer } from 'socket.io';

const PORT = Number(process.env.PORT) || 3001;
const MQTT_URL = process.env.MQTT_URL || 'mqtt://broker.hivemq.com:1883';
const MQTT_PREFIX = process.env.MQTT_PREFIX || 'metronome/oleg-kiv-dev/dev01';
const CLIENT_DIST = process.env.CLIENT_DIST || null;

const TOPIC_STATE = `${MQTT_PREFIX}/state`;
const TOPIC_TICK = `${MQTT_PREFIX}/tick`;
const TOPIC_ONLINE = `${MQTT_PREFIX}/online`;
const TOPIC_CMD = `${MQTT_PREFIX}/cmd`;

const log = (tag, ...rest) => console.log(`[${tag}]`, ...rest);

const state = {
  bpm: 120,
  volume: 50,
  mode: 'BPM',
  beats_per_bar: 4,
  beat: 0,
  running: true,
  online: false,
  lastBeatAt: 0,
  lastStateAt: 0,
};

const app = express();
app.use(cors());
app.use(express.json());
const server = http.createServer(app);
const io = new SocketIOServer(server, { cors: { origin: '*' } });

const clientId = 'metronome-bridge-' + Math.random().toString(16).slice(2, 10);
const mqttClient = mqtt.connect(MQTT_URL, {
  clientId,
  reconnectPeriod: 2000,
  connectTimeout: 10_000,
  clean: true,
});

mqttClient.on('connect', () => {
  log('mqtt', `connected to ${MQTT_URL} as ${clientId}`);
  log('mqtt', `subscribing under ${MQTT_PREFIX}/#`);
  mqttClient.subscribe([TOPIC_STATE, TOPIC_TICK, TOPIC_ONLINE], { qos: 0 }, (err) => {
    if (err) log('mqtt', 'subscribe error:', err.message);
  });
});

mqttClient.on('reconnect', () => log('mqtt', 'reconnecting...'));
mqttClient.on('close', () => log('mqtt', 'connection closed'));
mqttClient.on('error', (err) => log('mqtt', 'error:', err.message));

mqttClient.on('message', (topic, payload) => {
  const text = payload.toString();
  if (topic === TOPIC_STATE) {
    try {
      const next = JSON.parse(text);
      Object.assign(state, next);
      state.lastStateAt = Date.now();
      io.emit('state', state);
    } catch (e) {
      log('mqtt', 'bad state payload:', text);
    }
  } else if (topic === TOPIC_TICK) {
    try {
      const tick = JSON.parse(text);
      state.beat = tick.beat ?? state.beat;
      state.lastBeatAt = Date.now();
      io.emit('tick', { ...tick, receivedAt: state.lastBeatAt });
    } catch (e) {
      log('mqtt', 'bad tick payload:', text);
    }
  } else if (topic === TOPIC_ONLINE) {
    state.online = text === '1' || text.toLowerCase() === 'true';
    log('mqtt', `device online=${state.online}`);
    io.emit('state', state);
  }
});

io.on('connection', (socket) => {
  log('ws', 'client connected', socket.id);
  socket.emit('state', state);

  socket.on('cmd', (cmd) => {
    if (!cmd || typeof cmd !== 'object') return;
    const safe = sanitizeCmd(cmd);
    if (!safe) return;
    mqttClient.publish(TOPIC_CMD, JSON.stringify(safe), { qos: 0 }, (err) => {
      if (err) log('mqtt', 'publish error:', err.message);
    });
    log('ws->mqtt', 'cmd', safe);
  });

  socket.on('disconnect', () => log('ws', 'client gone', socket.id));
});

function sanitizeCmd(cmd) {
  const out = {};
  if (typeof cmd.action !== 'string') return null;
  out.action = cmd.action;
  if ('value' in cmd) out.value = cmd.value;
  switch (out.action) {
    case 'set_bpm':
      out.value = clamp(Number(out.value), 30, 300);
      return out;
    case 'set_volume':
      out.value = clamp(Number(out.value), 0, 100);
      return out;
    case 'set_mode':
      if (out.value !== 'BPM' && out.value !== 'VOL') return null;
      return out;
    case 'set_running':
      out.value = !!out.value;
      return out;
    case 'nudge_bpm':
      out.value = clamp(Number(out.value), -50, 50);
      return out;
    default:
      return null;
  }
}

function clamp(n, lo, hi) {
  if (Number.isNaN(n)) return lo;
  return Math.min(hi, Math.max(lo, n));
}

app.get('/api/health', (_req, res) => {
  res.json({
    ok: true,
    mqtt: { url: MQTT_URL, connected: mqttClient.connected, prefix: MQTT_PREFIX },
    state,
  });
});

if (CLIENT_DIST && fs.existsSync(CLIENT_DIST)) {
  log('http', `serving static client from ${CLIENT_DIST}`);
  app.use(express.static(CLIENT_DIST));
  app.get('*', (req, res, next) => {
    if (req.path.startsWith('/api') || req.path.startsWith('/socket.io')) return next();
    res.sendFile(path.join(CLIENT_DIST, 'index.html'));
  });
}

server.listen(PORT, () => {
  log('http', `listening on http://localhost:${PORT}`);
  log('http', `health endpoint: http://localhost:${PORT}/api/health`);
});
