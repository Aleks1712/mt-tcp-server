#!/usr/bin/env sh
set -eu

PORT="${1:-12345}"

cleanup() {
  if [ -n "${SERVER_PID:-}" ]; then
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
  fi
}
trap cleanup INT TERM EXIT

echo "[demo] building..."
make -s clean
make -s

echo "[demo] starting server on port $PORT..."
./server "$PORT" &
SERVER_PID="$!"

# give the server a moment to start
sleep 0.2

echo "[demo] running clients (parallel)..."
seq 1 20 | xargs -n1 -P5 sh -c './client 127.0.0.1 "$0" "$1" >/dev/null' "$PORT"

echo "[demo] done"

