#!/bin/sh
# Launch the bridge in the background, then the live fake-ESP32. The bridge
# is PID 1's wait-target; if it dies the container exits.

set -e

cleanup() {
  echo "[start] SIGTERM, stopping children..."
  kill -TERM "$FAKE_PID" 2>/dev/null || true
  kill -TERM "$BRIDGE_PID" 2>/dev/null || true
  wait
}
trap cleanup TERM INT

echo "[start] launching bridge on :$PORT"
node /app/server/src/index.js &
BRIDGE_PID=$!

# Wait for bridge to bind, then start the publisher. /api/health is the
# cheapest readiness probe.
i=0
while [ $i -lt 30 ]; do
  if wget -q -O- "http://127.0.0.1:${PORT}/api/health" >/dev/null 2>&1; then
    break
  fi
  i=$((i+1))
  sleep 0.5
done

echo "[start] launching fake-esp32-live"
node /app/tools/fake-esp32-live.mjs &
FAKE_PID=$!

wait $BRIDGE_PID
