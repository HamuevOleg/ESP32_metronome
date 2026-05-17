<script setup>
defineProps({
  bpm: Number,
  mode: String,
});
const emit = defineEmits(['change', 'mode-change']);

const presets = [60, 72, 80, 96, 108, 120, 132, 144, 160, 180, 200, 220];
</script>

<template>
  <div class="section">
    <div class="section-head">
      <span class="label"><span class="label-num">02</span>fine tune</span>
      <span class="hint mono">range 30—300</span>
    </div>

    <div class="slider-wrap">
      <span class="tick mono">30</span>
      <input
        type="range"
        min="30"
        max="300"
        step="1"
        :value="bpm"
        @input="emit('change', Number($event.target.value))"
      />
      <span class="tick mono">300</span>
    </div>

    <div class="presets">
      <button
        v-for="p in presets"
        :key="p"
        class="preset mono"
        :class="{ active: bpm === p }"
        @click="emit('change', p)"
      >
        {{ p }}
      </button>
    </div>

    <div class="edit-mode">
      <span class="label">encoder edits</span>
      <div class="seg">
        <button :class="{ active: mode === 'BPM' }" @click="emit('mode-change', 'BPM')">
          bpm <kbd>b</kbd>
        </button>
        <button :class="{ active: mode === 'VOL' }" @click="emit('mode-change', 'VOL')">
          vol <kbd>v</kbd>
        </button>
      </div>
    </div>
  </div>
</template>

<style scoped>
.slider-wrap {
  display: flex;
  align-items: center;
  gap: 12px;
  margin-bottom: 16px;
}
.tick {
  font-size: 10.5px;
  color: var(--ink-dim);
}
.presets {
  display: grid;
  grid-template-columns: repeat(6, 1fr);
  gap: 4px;
}
.preset {
  height: 26px;
  font-size: 12px;
  color: var(--ink-mute);
  background: transparent;
  border: 1px solid var(--line);
  border-radius: 3px;
  transition: all 0.12s ease;
}
.preset:hover {
  color: var(--ink);
  border-color: var(--line-strong);
  background: var(--surface-2);
}
.preset.active {
  color: var(--accent);
  border-color: rgba(215, 105, 62, 0.4);
  background: var(--accent-soft);
}

.edit-mode {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-top: 18px;
}
.seg {
  display: inline-flex;
  border: 1px solid var(--line-strong);
  border-radius: var(--radius-sm);
  overflow: hidden;
}
.seg button {
  padding: 5px 11px;
  font-size: 12px;
  font-weight: 500;
  color: var(--ink-mute);
  background: transparent;
  display: inline-flex;
  align-items: center;
  gap: 6px;
  transition: all 0.12s ease;
}
.seg button + button {
  border-left: 1px solid var(--line-strong);
}
.seg button:hover {
  color: var(--ink);
  background: var(--surface-2);
}
.seg button.active {
  background: var(--ink);
  color: var(--bg);
}
.seg button.active kbd {
  background: rgba(0,0,0,0.15);
  color: var(--bg);
  border-color: rgba(0,0,0,0.2);
}
</style>
