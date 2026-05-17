<script setup>
import { computed } from 'vue';

const props = defineProps({
  bpm: Number,
  volume: Number,
  mode: String,
  beat: Number,
  beatsPerBar: { type: Number, default: 4 },
  running: Boolean,
  online: Boolean,
  sinceBeat: { type: Number, default: Infinity },
});

const shownBeat = computed(() => {
  const b = props.beat % props.beatsPerBar;
  return b === 0 ? props.beatsPerBar : b;
});

function ago(ms) {
  if (!isFinite(ms)) return '—';
  if (ms < 1000) return `${ms}ms`;
  if (ms < 60_000) return `${(ms / 1000).toFixed(1)}s`;
  return `${Math.floor(ms / 60_000)}m`;
}
</script>

<template>
  <div class="section">
    <div class="section-head">
      <span class="label"><span class="label-num">a</span>device</span>
      <span class="hint" :class="online ? 'on' : ''">
        <span class="dot" :class="online ? 'on' : 'off'"></span>
        {{ online ? 'online' : 'offline' }}
      </span>
    </div>

    <table class="kv">
      <tr>
        <td class="k">bpm</td>
        <td class="v mono">{{ bpm }}</td>
      </tr>
      <tr>
        <td class="k">volume</td>
        <td class="v mono">{{ volume }}%</td>
      </tr>
      <tr>
        <td class="k">mode</td>
        <td class="v mono">{{ mode }}</td>
      </tr>
      <tr>
        <td class="k">bar</td>
        <td class="v mono">{{ shownBeat }} / {{ beatsPerBar }}</td>
      </tr>
      <tr>
        <td class="k">state</td>
        <td class="v mono" :class="{ accent: !running }">
          {{ running ? 'running' : 'paused' }}
        </td>
      </tr>
      <tr>
        <td class="k">last tick</td>
        <td class="v mono">{{ ago(sinceBeat) }}</td>
      </tr>
    </table>
  </div>

  <div class="section">
    <div class="section-head">
      <span class="label"><span class="label-num">b</span>pinmap</span>
      <span class="hint mono">esp32-devkit-c v4</span>
    </div>
    <table class="kv">
      <tr><td class="k">i2c sda</td><td class="v mono">gpio21</td></tr>
      <tr><td class="k">i2c scl</td><td class="v mono">gpio22</td></tr>
      <tr><td class="k">encoder clk</td><td class="v mono">gpio32</td></tr>
      <tr><td class="k">encoder dt</td><td class="v mono">gpio33</td></tr>
      <tr><td class="k">encoder sw</td><td class="v mono">gpio25</td></tr>
      <tr><td class="k">buzzer pwm</td><td class="v mono">gpio27</td></tr>
      <tr><td class="k">beat led</td><td class="v mono">gpio2</td></tr>
    </table>
  </div>
</template>

<style scoped>
.hint.on { color: var(--good); }

table.kv {
  width: 100%;
  border-collapse: collapse;
  font-size: 12.5px;
}
table.kv td {
  padding: 7px 0;
  border-bottom: 1px solid var(--line);
  vertical-align: baseline;
}
table.kv tr:last-child td { border-bottom: 0; }
table.kv .k {
  color: var(--ink-mute);
  text-align: left;
  font-weight: 400;
}
table.kv .v {
  text-align: right;
  color: var(--ink);
}
table.kv .v.accent { color: var(--accent); }
</style>
