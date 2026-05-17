<script setup>
defineProps({
  volume: Number,
  mode: String,
});
const emit = defineEmits(['change']);

const quick = [0, 25, 50, 75, 100];
</script>

<template>
  <div class="section">
    <div class="section-head">
      <span class="label"><span class="label-num">03</span>volume</span>
      <span class="value mono">{{ volume }}<span class="pct">%</span></span>
    </div>

    <div class="slider-wrap">
      <span class="tick mono">0</span>
      <input
        type="range"
        min="0"
        max="100"
        step="1"
        :value="volume"
        @input="emit('change', Number($event.target.value))"
      />
      <span class="tick mono">100</span>
    </div>

    <div class="quick">
      <button
        v-for="v in quick"
        :key="v"
        class="q mono"
        :class="{ active: volume === v }"
        @click="emit('change', v)"
      >
        {{ v }}
      </button>
    </div>
  </div>
</template>

<style scoped>
.value {
  font-size: 18px;
  font-weight: 400;
  color: var(--ink);
}
.pct {
  color: var(--ink-mute);
  margin-left: 1px;
}
.slider-wrap {
  display: flex;
  align-items: center;
  gap: 12px;
  margin-bottom: 14px;
}
.tick {
  font-size: 10.5px;
  color: var(--ink-dim);
}
.quick {
  display: grid;
  grid-template-columns: repeat(5, 1fr);
  gap: 4px;
}
.q {
  height: 26px;
  font-size: 12px;
  color: var(--ink-mute);
  background: transparent;
  border: 1px solid var(--line);
  border-radius: 3px;
  transition: all 0.12s ease;
}
.q:hover {
  color: var(--ink);
  background: var(--surface-2);
  border-color: var(--line-strong);
}
.q.active {
  color: var(--ink);
  background: var(--surface-2);
  border-color: var(--ink-dim);
}
</style>
