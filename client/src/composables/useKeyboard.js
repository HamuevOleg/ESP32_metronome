// Tiny global keyboard handler. Ignores keys when an input/textarea is focused.

import { onMounted, onUnmounted } from 'vue';

const NAMED = {
  ' ': 'space',
  'arrowup': 'up',
  'arrowdown': 'down',
  'arrowleft': 'left',
  'arrowright': 'right',
  'escape': 'esc',
  '?': 'question',
};

export function useKeyboard(handlers) {
  function handler(e) {
    // Don't steal keys from form fields.
    const t = e.target;
    if (!t) return;
    const tag = t.tagName;
    if (tag === 'INPUT' || tag === 'TEXTAREA' || t.isContentEditable) {
      // Only listen for Escape inside inputs (to blur), nothing else.
      if (e.key !== 'Escape') return;
    }

    const raw = e.key.toLowerCase();
    const canonical = NAMED[raw] || raw;
    const mods = [
      e.metaKey || e.ctrlKey ? 'mod' : '',
      e.shiftKey ? 'shift' : '',
      e.altKey ? 'alt' : '',
    ].filter(Boolean);
    const combo = [...mods, canonical].join('+');

    const fn = handlers[combo] || handlers[canonical];
    if (fn) {
      e.preventDefault();
      fn(e);
    }
  }

  onMounted(() => window.addEventListener('keydown', handler));
  onUnmounted(() => window.removeEventListener('keydown', handler));
}
