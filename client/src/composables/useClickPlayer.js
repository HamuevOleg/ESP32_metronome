// Pleasant synthesized metronome click. Not a square buzzer.
//
// Each click = sine "body" with a fast downward pitch sweep + a tiny
// high-passed noise burst for the wooden "tick" transient. Exponential
// decay envelope. Accent (beat 0) is pitched higher and a touch louder.
//
// Web Audio requires a user gesture before sound, so enable() must be
// called from a click/tap handler (the SOUND pill in the header).

import { ref } from 'vue';

export function useClickPlayer() {
  const enabled = ref(false);
  let ctx = null;
  let master = null;

  function ensureCtx() {
    if (ctx) return ctx;
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return null;
    ctx = new AC();
    master = ctx.createGain();
    master.gain.value = 0.7;
    master.connect(ctx.destination);
    return ctx;
  }

  async function enable() {
    const c = ensureCtx();
    if (!c) return;
    if (c.state === 'suspended') {
      try { await c.resume(); } catch {}
    }
    enabled.value = true;
  }

  function disable() {
    enabled.value = false;
  }

  function toggle() {
    if (enabled.value) disable();
    else return enable();
  }

  function play(accent, volumePct = 100) {
    if (!enabled.value || !ctx) return;
    const now = ctx.currentTime;
    const vol = Math.max(0, Math.min(1, volumePct / 100));
    if (vol < 0.001) return;

    // ---- Tonal body: sine with pitch sweep down ----
    // Accent: higher pitch + a touch louder, mimicking the firmware's
    // 2500 Hz accent vs 2000 Hz tick, but in a musical register.
    const peakBody = vol * (accent ? 0.55 : 0.45);
    const startFreq = accent ? 2400 : 1800;
    const endFreq   = accent ? 1500 : 1100;
    const decay = accent ? 0.085 : 0.070;

    const osc = ctx.createOscillator();
    osc.type = 'sine';
    osc.frequency.setValueAtTime(startFreq, now);
    osc.frequency.exponentialRampToValueAtTime(endFreq, now + 0.015);

    const gain = ctx.createGain();
    gain.gain.setValueAtTime(0, now);
    gain.gain.linearRampToValueAtTime(peakBody, now + 0.0025);
    gain.gain.exponentialRampToValueAtTime(0.0001, now + decay);

    osc.connect(gain).connect(master);
    osc.start(now);
    osc.stop(now + decay + 0.02);

    // ---- Transient: very short noise burst, high-passed for "tick" bite ----
    const noiseDur = 0.014;
    const sampleCount = Math.ceil(ctx.sampleRate * noiseDur);
    const buf = ctx.createBuffer(1, sampleCount, ctx.sampleRate);
    const data = buf.getChannelData(0);
    for (let i = 0; i < sampleCount; i++) {
      // Bias the noise so its own envelope decays — softer than raw white noise.
      const env = 1 - i / sampleCount;
      data[i] = (Math.random() * 2 - 1) * env;
    }

    const noise = ctx.createBufferSource();
    noise.buffer = buf;

    const hp = ctx.createBiquadFilter();
    hp.type = 'highpass';
    hp.frequency.value = accent ? 3500 : 3000;
    hp.Q.value = 0.7;

    const ngain = ctx.createGain();
    const peakNoise = vol * (accent ? 0.28 : 0.22);
    ngain.gain.setValueAtTime(0, now);
    ngain.gain.linearRampToValueAtTime(peakNoise, now + 0.001);
    ngain.gain.exponentialRampToValueAtTime(0.0001, now + noiseDur);

    noise.connect(hp);
    hp.connect(ngain);
    ngain.connect(master);
    noise.start(now);
    noise.stop(now + noiseDur + 0.01);
  }

  return { enabled, enable, disable, toggle, play };
}
