<script setup>
defineEmits(['close']);

const groups = [
  {
    title: 'transport',
    items: [
      { keys: ['space'], label: 'play / pause' },
      { keys: ['↑'], label: 'bpm + 1' },
      { keys: ['↓'], label: 'bpm − 1' },
      { keys: ['shift', '↑'], label: 'bpm + 5' },
      { keys: ['shift', '↓'], label: 'bpm − 5' },
      { keys: ['t'], label: 'tap tempo' },
    ],
  },
  {
    title: 'mode',
    items: [
      { keys: ['b'], label: 'encoder → bpm' },
      { keys: ['v'], label: 'encoder → volume' },
    ],
  },
  {
    title: 'audio',
    items: [
      { keys: ['m'], label: 'toggle browser sound' },
    ],
  },
  {
    title: 'general',
    items: [
      { keys: ['?'], label: 'this help' },
      { keys: ['esc'], label: 'close help' },
    ],
  },
];
</script>

<template>
  <div class="backdrop" @click.self="$emit('close')">
    <div class="modal panel" role="dialog" aria-label="keyboard shortcuts">
      <div class="head">
        <div>
          <p class="label" style="margin: 0 0 4px;">keyboard</p>
          <h2>shortcuts</h2>
        </div>
        <button class="btn ghost sq" @click="$emit('close')" aria-label="close">
          <svg width="12" height="12" viewBox="0 0 12 12" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round">
            <line x1="2" y1="2" x2="10" y2="10"/>
            <line x1="10" y1="2" x2="2" y2="10"/>
          </svg>
        </button>
      </div>

      <div class="groups">
        <div v-for="g in groups" :key="g.title" class="group">
          <p class="label group-title">{{ g.title }}</p>
          <ul>
            <li v-for="(it, idx) in g.items" :key="idx">
              <span class="lbl">{{ it.label }}</span>
              <span class="keys">
                <template v-for="(k, ki) in it.keys" :key="ki">
                  <kbd>{{ k }}</kbd>
                  <span v-if="ki < it.keys.length - 1" class="plus">+</span>
                </template>
              </span>
            </li>
          </ul>
        </div>
      </div>

      <div class="foot">
        <span class="hint mono">esc to close</span>
      </div>
    </div>
  </div>
</template>

<style scoped>
.backdrop {
  position: fixed;
  inset: 0;
  background: rgba(8, 7, 6, 0.72);
  backdrop-filter: blur(2px);
  display: grid;
  place-items: center;
  z-index: 100;
  animation: fade 0.12s ease-out;
}
@keyframes fade { from { opacity: 0 } to { opacity: 1 } }

.modal {
  width: 560px;
  max-width: calc(100vw - 32px);
  max-height: calc(100vh - 32px);
  overflow: auto;
  border-color: var(--line-strong);
}

.head {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  padding: 20px 22px 16px;
  border-bottom: 1px solid var(--line);
}
.head h2 {
  margin: 0;
  font-size: 19px;
  font-weight: 600;
  letter-spacing: -0.015em;
}

.groups {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 24px 32px;
  padding: 22px;
}
.group-title { margin: 0 0 10px; }
.group ul {
  list-style: none;
  margin: 0;
  padding: 0;
}
.group li {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  padding: 5px 0;
  font-size: 12.5px;
}
.lbl { color: var(--ink-mute); }
.keys {
  display: inline-flex;
  align-items: center;
  gap: 3px;
}
.plus {
  font-size: 10px;
  color: var(--ink-dim);
}

.foot {
  padding: 12px 22px 16px;
  border-top: 1px solid var(--line);
  text-align: right;
}
</style>
