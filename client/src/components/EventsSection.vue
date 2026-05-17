<script setup>
defineProps({
  events: { type: Array, default: () => [] },
});

function fmt(ts) {
  const d = new Date(ts);
  const pad = (n, w = 2) => String(n).padStart(w, '0');
  return `${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}`;
}
</script>

<template>
  <div class="section events">
    <div class="section-head">
      <span class="label"><span class="label-num">c</span>events</span>
      <span class="hint mono">{{ events.length }}</span>
    </div>

    <ol class="list">
      <li v-if="events.length === 0" class="empty">
        nothing yet — events from the bridge will land here as the device updates.
      </li>
      <li v-for="e in events" :key="e.id" class="row" :class="`k-${e.kind}`">
        <span class="ts mono">{{ fmt(e.at) }}</span>
        <span class="kind mono">{{ e.kind }}</span>
        <span class="msg mono">{{ e.text }}</span>
      </li>
    </ol>
  </div>
</template>

<style scoped>
.events { display: flex; flex-direction: column; min-height: 0; }
.list {
  margin: 0;
  padding: 0;
  list-style: none;
  max-height: 280px;
  overflow-y: auto;
  font-size: 11.5px;
}
.empty {
  padding: 16px 0;
  color: var(--ink-dim);
  font-size: 12px;
  font-family: 'Geist Mono', ui-monospace, monospace;
  border-top: 1px solid var(--line);
}
.row {
  display: grid;
  grid-template-columns: 60px 50px 1fr;
  gap: 8px;
  padding: 5px 0;
  border-top: 1px solid var(--line);
  align-items: baseline;
}
.row:hover { background: var(--surface-2); margin: 0 -8px; padding-left: 8px; padding-right: 8px; border-radius: 3px; }
.ts { color: var(--ink-dim); font-size: 11px; }
.kind {
  font-size: 10px;
  font-weight: 500;
  letter-spacing: 0.05em;
  text-transform: uppercase;
  color: var(--ink-mute);
}
.k-state .kind { color: var(--accent); }
.k-ws .kind { color: var(--good); }
.msg { color: var(--ink); }
</style>
