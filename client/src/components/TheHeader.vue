<script setup>
defineProps({
  wsConnected: Boolean,
  deviceLive: Boolean,
  sinceBeat: { type: Number, default: Infinity },
  lastError: { type: String, default: null },
  soundOn: { type: Boolean, default: false },
});
defineEmits(['toggle-sound', 'show-shortcuts']);

function ago(ms) {
  if (!isFinite(ms)) return '—';
  if (ms < 1000) return `${ms}ms`;
  if (ms < 60_000) return `${(ms / 1000).toFixed(1)}s`;
  return `${Math.floor(ms / 60_000)}m`;
}
</script>

<template>
  <header class="hdr">
    <div class="brand">
      <span class="mark" aria-hidden="true">
        <svg viewBox="0 0 24 24" width="18" height="18" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round">
          <path d="M9 21 L12 3 L15 21 Z"/>
          <path d="M12 3 L18 9"/>
          <line x1="6" y1="21" x2="18" y2="21"/>
        </svg>
      </span>
      <span class="name">metronome</span>
      <span class="path mono">/ control</span>
    </div>

    <div class="status">
      <span class="stat" :title="`bridge ${wsConnected ? 'connected' : 'down'}`">
        <span class="dot" :class="wsConnected ? 'on' : 'bad'"></span>
        <span class="stat-k">bridge</span>
      </span>
      <span class="stat" :title="`device ${deviceLive ? 'online' : 'offline'}`">
        <span class="dot" :class="deviceLive ? 'on' : 'off'"></span>
        <span class="stat-k">esp32</span>
      </span>
      <span class="stat ink-mute mono" :title="`last beat ${ago(sinceBeat)} ago`">
        beat <span class="ink">{{ ago(sinceBeat) }}</span>
      </span>

      <span class="sep"></span>

      <button class="btn ghost sound-btn" :class="{ on: soundOn }" @click="$emit('toggle-sound')">
        <svg v-if="soundOn" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
          <path d="M11 5 L6 9 H2 V15 H6 L11 19 Z"/>
          <path d="M15.5 8.5 a5 5 0 0 1 0 7"/>
        </svg>
        <svg v-else width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
          <path d="M11 5 L6 9 H2 V15 H6 L11 19 Z"/>
          <line x1="16" y1="9" x2="22" y2="15"/>
          <line x1="22" y1="9" x2="16" y2="15"/>
        </svg>
        {{ soundOn ? 'audio' : 'muted' }}
        <kbd>m</kbd>
      </button>

      <button class="btn ghost" @click="$emit('show-shortcuts')">
        <kbd>?</kbd>
      </button>
    </div>

    <div v-if="lastError" class="err">{{ lastError }}</div>
  </header>
</template>

<style scoped>
.hdr {
  position: relative;
  display: flex;
  align-items: center;
  justify-content: space-between;
  height: 52px;
  border-bottom: 1px solid var(--line);
  padding: 0 4px;
}

.brand {
  display: flex;
  align-items: center;
  gap: 10px;
}
.mark {
  display: grid;
  place-items: center;
  width: 28px;
  height: 28px;
  border: 1px solid var(--line-strong);
  border-radius: var(--radius-sm);
  color: var(--accent);
}
.name {
  font-size: 14px;
  font-weight: 600;
  letter-spacing: -0.01em;
}
.path {
  font-size: 12px;
  color: var(--ink-mute);
}

.status {
  display: flex;
  align-items: center;
  gap: 14px;
}
.stat {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  color: var(--ink);
}
.stat-k {
  color: var(--ink-mute);
  font-size: 11.5px;
  letter-spacing: 0.02em;
}
.sep {
  width: 1px;
  height: 16px;
  background: var(--line);
  margin: 0 4px;
}

.sound-btn.on {
  color: var(--accent);
}
.sound-btn.on kbd {
  color: var(--accent);
  border-color: rgba(215, 105, 62, 0.35);
}

.ink { color: var(--ink); }
.ink-mute { color: var(--ink-mute); }

.err {
  position: absolute;
  top: 100%;
  right: 0;
  margin-top: 6px;
  font-size: 11.5px;
  color: var(--bad);
  font-family: 'Geist Mono', ui-monospace, monospace;
}
</style>
