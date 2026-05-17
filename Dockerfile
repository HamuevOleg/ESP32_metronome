# Single-image demo: Node bridge + built Vue UI + live fake ESP32.
# All three pieces run in one container; UI is served from the bridge on :3001.

FROM node:20-alpine AS build

WORKDIR /app

# Install all three sub-projects' deps. Copy package files first so layer
# caching survives source edits.
COPY server/package.json ./server/
COPY client/package.json ./client/
COPY tools/package.json  ./tools/

RUN cd server && npm install --omit=dev \
 && cd ../tools  && npm install --omit=dev \
 && cd ../client && npm install

# Copy sources and build the Vue client into client/dist.
COPY server/ ./server/
COPY client/ ./client/
COPY tools/  ./tools/

RUN cd client && npm run build

# ---------- runtime stage ----------
FROM node:20-alpine

WORKDIR /app
ENV NODE_ENV=production
ENV PORT=3001
ENV CLIENT_DIST=/app/client/dist
ENV MQTT_URL=mqtt://broker.hivemq.com:1883
ENV MQTT_PREFIX=metronome/oleg-kiv-dev/dev01

# Copy only what is needed to run.
COPY --from=build /app/server/node_modules ./server/node_modules
COPY --from=build /app/server/package.json ./server/package.json
COPY --from=build /app/server/src ./server/src

COPY --from=build /app/tools/node_modules ./tools/node_modules
COPY --from=build /app/tools/package.json ./tools/package.json
COPY --from=build /app/tools/fake-esp32-live.mjs ./tools/fake-esp32-live.mjs

COPY --from=build /app/client/dist ./client/dist

COPY start.sh ./start.sh
RUN chmod +x ./start.sh

EXPOSE 3001
CMD ["./start.sh"]
