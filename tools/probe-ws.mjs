// Connect to the bridge over Socket.IO, log incoming events, exit
// after the timeout. Used to verify the MQTT->WS rebroadcast.

import { io } from 'socket.io-client';

const URL = process.env.SERVER_URL || 'http://localhost:3001';
const RUN_MS = Number(process.env.RUN_MS || 8000);

const counts = { state: 0, tick: 0 };
const log = [];

const s = io(URL, { transports: ['websocket'], reconnection: false });

s.on('connect', () => log.push(`[ws] connected ${s.id}`));
s.on('connect_error', e => log.push(`[ws] connect_error ${e.message}`));
s.on('disconnect', r => log.push(`[ws] disconnect ${r}`));

s.on('state', (state) => {
  counts.state++;
  log.push(`[state #${counts.state}] bpm=${state.bpm} vol=${state.volume} mode=${state.mode} online=${state.online} running=${state.running}`);
});
s.on('tick', (t) => {
  counts.tick++;
  log.push(`[tick #${counts.tick}] beat=${t.beat} accent=${t.accent}`);
});

setTimeout(() => {
  console.log(log.join('\n'));
  console.log(`\nTOTAL: state=${counts.state} tick=${counts.tick}`);
  s.close();
  process.exit(0);
}, RUN_MS);
