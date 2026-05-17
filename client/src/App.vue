<script setup>
import { ref, reactive, computed, onMounted, onUnmounted } from 'vue';
import { io } from 'socket.io-client';

import TheHeader from './components/TheHeader.vue';
import TransportSection from './components/TransportSection.vue';
import TempoSection from './components/TempoSection.vue';
import VolumeSection from './components/VolumeSection.vue';
import DeviceSection from './components/DeviceSection.vue';
import EventsSection from './components/EventsSection.vue';
import ShortcutsHelp from './components/ShortcutsHelp.vue';

import { useClickPlayer } from './composables/useClickPlayer.js';
import { useKeyboard } from './composables/useKeyboard.js';

const SERVER_URL = import.meta.env.VITE_SERVER_URL
  ?? (import.meta.env.PROD ? '' : 'http://localhost:3001');

const click = useClickPlayer();
const showShortcuts = ref(false);

const wsConnected = ref(false);
const lastError = ref(null);

const state = reactive({
  bpm: 120,
  volume: 50,
  mode: 'BPM',
  beats_per_bar: 4,
  beat: 0,
  running: true,
  online: false,
  lastBeatAt: 0,
  lastStateAt: 0,
});

const pulse = ref(0);
const lastTickAt = ref(0);
const lastAccent = ref(false);
const events = ref([]);

const socket = io(SERVER_URL, {
  transports: ['websocket', 'polling'],
  reconnection: true,
});

socket.on('connect', () => {
  wsConnected.value = true;
  lastError.value = null;
  pushEvent('ws', 'connected to bridge');
});
socket.on('disconnect', (reason) => {
  wsConnected.value = false;
  pushEvent('ws', `disconnected — ${reason}`);
});
socket.on('connect_error', (err) => {
  wsConnected.value = false;
  lastError.value = err.message;
});

socket.on('state', (next) => {
  const prev = { ...state };
  Object.assign(state, next);
  for (const k of ['bpm', 'volume', 'mode', 'running', 'online']) {
    if (prev[k] !== state[k]) pushEvent('state', `${k} → ${state[k]}`);
  }
});

socket.on('tick', (tick) => {
  state.beat = tick.beat ?? 0;
  lastTickAt.value = tick.receivedAt ?? Date.now();
  lastAccent.value = !!tick.accent;
  pulse.value++;
  click.play(!!tick.accent, state.volume);
});

function sendCmd(action, value) {
  socket.emit('cmd', { action, value });
}

function onBpmChange(v) {
  state.bpm = Math.max(30, Math.min(300, Number(v) || state.bpm));
  sendCmd('set_bpm', state.bpm);
}
function onVolumeChange(v) {
  state.volume = Math.max(0, Math.min(100, Number(v) || 0));
  sendCmd('set_volume', state.volume);
}
function onModeChange(m) {
  state.mode = m;
  sendCmd('set_mode', m);
}
function onRunningChange(running) {
  state.running = running;
  sendCmd('set_running', running);
}
function onNudge(delta) {
  state.bpm = Math.min(300, Math.max(30, state.bpm + delta));
  sendCmd('nudge_bpm', delta);
}

const transportRef = ref(null);
function doTap() {
  transportRef.value?.tap();
}

function pushEvent(kind, text) {
  events.value.unshift({ id: Date.now() + Math.random(), kind, text, at: Date.now() });
  if (events.value.length > 120) events.value.length = 120;
}

const deviceLive = computed(() => state.online && wsConnected.value);
const sinceState = ref(Infinity);
const sinceBeat = ref(Infinity);

let ticker;
onMounted(() => {
  ticker = setInterval(() => {
    sinceState.value = state.lastStateAt ? Date.now() - state.lastStateAt : Infinity;
    sinceBeat.value = lastTickAt.value ? Date.now() - lastTickAt.value : Infinity;
  }, 200);
});
onUnmounted(() => {
  clearInterval(ticker);
  socket.close();
});

// ---------- Keyboard shortcuts ----------
useKeyboard({
  space: () => onRunningChange(!state.running),
  up: () => onNudge(1),
  down: () => onNudge(-1),
  'shift+up': () => onNudge(5),
  'shift+down': () => onNudge(-5),
  t: () => doTap(),
  m: () => click.toggle(),
  b: () => onModeChange('BPM'),
  v: () => onModeChange('VOL'),
  question: () => { showShortcuts.value = !showShortcuts.value; },
  'shift+/': () => { showShortcuts.value = !showShortcuts.value; },
  esc: () => { showShortcuts.value = false; },
});
</script>

<template>
  <TheHeader
    :ws-connected="wsConnected"
    :device-live="deviceLive"
    :since-beat="sinceBeat"
    :last-error="lastError"
    :sound-on="click.enabled.value"
    @toggle-sound="click.toggle"
    @show-shortcuts="showShortcuts = true"
  />

  <main class="layout">
    <section class="col-main panel">
      <TransportSection
        ref="transportRef"
        :bpm="state.bpm"
        :running="state.running"
        :beat="state.beat"
        :beats-per-bar="state.beats_per_bar"
        :pulse="pulse"
        :last-accent="lastAccent"
        @change="onBpmChange"
        @nudge="onNudge"
        @running-change="onRunningChange"
      />
      <TempoSection
        :bpm="state.bpm"
        :mode="state.mode"
        @change="onBpmChange"
        @mode-change="onModeChange"
      />
      <VolumeSection
        :volume="state.volume"
        :mode="state.mode"
        @change="onVolumeChange"
        @mode-change="onModeChange"
      />
    </section>

    <aside class="col-side panel">
      <DeviceSection
        :bpm="state.bpm"
        :volume="state.volume"
        :mode="state.mode"
        :beat="state.beat"
        :beats-per-bar="state.beats_per_bar"
        :running="state.running"
        :online="deviceLive"
        :since-beat="sinceBeat"
      />
      <EventsSection :events="events" />
    </aside>
  </main>

  <footer class="foot">
    <span class="mono">
      mqtt · broker.hivemq.com / metronome/oleg-kiv-dev/dev01
    </span>
    <span class="mono ink-dim">esp32 control surface v1</span>
  </footer>

  <ShortcutsHelp v-if="showShortcuts" @close="showShortcuts = false" />
</template>

<style scoped>
.layout {
  display: grid;
  grid-template-columns: minmax(0, 1.35fr) minmax(0, 1fr);
  gap: 24px;
  margin-top: 20px;
}

.col-main, .col-side {
  min-width: 0;
}

@media (max-width: 920px) {
  .layout { grid-template-columns: 1fr; }
}

.foot {
  margin-top: 32px;
  padding-top: 16px;
  border-top: 1px solid var(--line);
  display: flex;
  justify-content: space-between;
  font-size: 11px;
  color: var(--ink-mute);
}
.ink-dim { color: var(--ink-dim); }
</style>
