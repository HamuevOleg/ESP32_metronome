<script setup>
import { ref } from 'vue';

const props = defineProps({
  bpm: Number,
  running: Boolean,
  beat: Number,
  beatsPerBar: { type: Number, default: 4 },
  pulse: Number,
  lastAccent: Boolean,
});
const emit = defineEmits(['change', 'nudge', 'running-change']);

const taps = ref([]);
function tap() {
  const now = performance.now();
  taps.value.push(now);
  const cutoff = now - 3000;
  taps.value = taps.value.filter(t => t >= cutoff).slice(-6);
  if (taps.value.length < 2) return;
  const intervals = [];
  for (let i = 1; i < taps.value.length; i++) {
    intervals.push(taps.value[i] - taps.value[i - 1]);
  }
  const avg = intervals.reduce((a, b) => a + b, 0) / intervals.length;
  const newBpm = Math.round(60000 / avg);
  emit('change', Math.max(30, Math.min(300, newBpm)));
}

defineExpose({ tap });
</script>

<template>
  <div class="section transport">
    <div class="section-head">
      <span class="label"><span class="label-num">01</span>tempo</span>
      <span class="hint mono">
        {{ Math.round(60000 / bpm) }}ms · {{ beatsPerBar }}/4
      </span>
    </div>

    <div class="display">
      <span class="num mono">{{ String(bpm).padStart(3, ' ') }}</span>
      <div class="meta">
        <span class="unit">bpm</span>
        <span class="state" :class="{ running, idle: !running }">
          <span class="state-dot"></span>
          {{ running ? 'running' : 'paused' }}
        </span>
      </div>
    </div>

    <div class="beats">
      <div
        v-for="i in beatsPerBar"
        :key="i"
        class="beat"
        :class="{
          accent: i === 1,
          live: i - 1 === beat,
        }"
      >
        <span class="beat-num mono">{{ i }}</span>
      </div>
    </div>

    <div class="controls">
      <button class="btn primary" @click="emit('running-change', !running)">
        <svg v-if="running" width="11" height="11" viewBox="0 0 14 14"><rect x="3" y="2" width="3" height="10" fill="currentColor"/><rect x="8" y="2" width="3" height="10" fill="currentColor"/></svg>
        <svg v-else width="11" height="11" viewBox="0 0 14 14"><path d="M3 2 L12 7 L3 12 Z" fill="currentColor"/></svg>
        {{ running ? 'pause' : 'play' }}
        <kbd style="margin-left: 4px;">space</kbd>
      </button>
      <button class="btn" @click="emit('nudge', -5)">−5</button>
      <button class="btn" @click="emit('nudge', -1)">
        −1 <kbd>↓</kbd>
      </button>
      <button class="btn" @click="emit('nudge', 1)">
        +1 <kbd>↑</kbd>
      </button>
      <button class="btn" @click="emit('nudge', 5)">+5</button>
      <button class="btn accent" @click="tap">
        tap <kbd style="border-color: rgba(215,105,62,0.35); color: var(--accent);">t</kbd>
      </button>
    </div>
  </div>
</template>

<style scoped>
.transport { padding-bottom: 22px; }

.display {
  display: flex;
  align-items: flex-end;
  gap: 16px;
  margin-bottom: 18px;
}
.num {
  font-size: clamp(64px, 9.5vw, 96px);
  font-weight: 300;
  line-height: 0.95;
  letter-spacing: -0.045em;
  color: var(--ink);
  white-space: pre;
}
.meta {
  display: flex;
  flex-direction: column;
  gap: 6px;
  padding-bottom: 8px;
}
.unit {
  font-size: 12px;
  font-weight: 500;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: var(--ink-mute);
}
.state {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 11.5px;
  color: var(--ink-mute);
}
.state-dot {
  width: 6px; height: 6px;
  border-radius: 50%;
  background: var(--good);
}
.state.idle .state-dot { background: var(--ink-dim); }

/* beat row */
.beats {
  display: grid;
  grid-template-columns: repeat(v-bind('beatsPerBar'), 1fr);
  gap: 8px;
  margin-bottom: 18px;
}
.beat {
  position: relative;
  height: 28px;
  background: transparent;
  border: 1px solid var(--line-strong);
  border-radius: var(--radius-sm);
  display: flex;
  align-items: center;
  justify-content: center;
  transition: background 0.18s ease, border-color 0.18s ease, color 0.18s ease;
}
.beat-num {
  font-size: 11px;
  color: var(--ink-dim);
  font-weight: 500;
}
.beat.accent .beat-num { color: var(--ink-mute); }
.beat.live {
  background: var(--ink);
  border-color: var(--ink);
}
.beat.live .beat-num { color: var(--bg); }
.beat.accent.live {
  background: var(--accent);
  border-color: var(--accent);
}
.beat.accent.live .beat-num { color: #1a0e07; }

/* transport controls row */
.controls {
  display: flex;
  gap: 6px;
  flex-wrap: wrap;
}
.controls .btn kbd {
  margin-left: 2px;
}
</style>
