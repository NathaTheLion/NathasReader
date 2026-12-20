#!/usr/bin/env bash
# AUDIT21 real-behavior host suite against a local HTTPS fixture server.
# This is a PC/glibc simulation of the ARM code paths, not a console run.
set -euo pipefail
ROOT="$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

HOST_CURL="${HOST_CURL:-$HOME/3ds-tools/host-curl}"
CXX_BIN="${CXX:-g++}"
OUT="$(mktemp -d)"
SERVER_PID=""
cleanup() {
  if [ -n "$SERVER_PID" ]; then kill "$SERVER_PID" 2>/dev/null || true; wait "$SERVER_PID" 2>/dev/null || true; fi
  rm -rf "$OUT"
}
trap cleanup EXIT

mkdir -p "$OUT/certs"
openssl req -x509 -newkey rsa:2048 -nodes -days 2 \
  -keyout "$OUT/certs/key.pem" -out "$OUT/certs/cert.pem" \
  -subj "/CN=127.0.0.1" \
  -addext "subjectAltName=IP:127.0.0.1" >/dev/null 2>&1

: > "$OUT/stats"
python3 "$ROOT/tests/audit21/server.py" \
  "$OUT/certs/cert.pem" "$OUT/certs/key.pem" "$OUT/stats" "$OUT/port" \
  "$ROOT/tests/audit10/bands.jpg" &
SERVER_PID=$!
for _ in $(seq 1 200); do
  [ -s "$OUT/port" ] && break
  sleep 0.02
done
[ -s "$OUT/port" ] || { echo "server did not start" >&2; exit 1; }
BASE="https://127.0.0.1:$(cat "$OUT/port")"
JPEG="$ROOT/tests/audit10/bands.jpg"

# shellcheck disable=SC2086
"$CXX_BIN" -D__3DS__ -std=c++17 -O1 -g -ffunction-sections -fdata-sections \
  -Wl,--gc-sections -Wno-deprecated-declarations \
  ${AUDIT21_EXTRA_FLAGS:-} \
  -Itests/audit21 -Iinclude -Ithird_party/minizip/include -Ithird_party/stb \
  tests/audit21/flow.cpp source/shared/manga_online.cpp tests/audit03/stb.cpp \
  -I"$HOST_CURL/usr/include/x86_64-linux-gnu" -L"$HOST_CURL/lib" \
  -pthread -lcurl -o "$OUT/flow"

# shellcheck disable=SC2086
"$CXX_BIN" -D__3DS__ -std=c++17 -O1 -g -ffunction-sections -fdata-sections \
  -Wl,--gc-sections -Wno-deprecated-declarations \
  ${AUDIT21_EXTRA_FLAGS:-} \
  -Itests/audit21 -Iinclude -Isource -Ithird_party/minizip/include -Ithird_party/stb \
  tests/audit21/worker.cpp source/shared/manga_online.cpp tests/audit03/stb.cpp \
  -I"$HOST_CURL/usr/include/x86_64-linux-gnu" -L"$HOST_CURL/lib" \
  -pthread -lcurl -o "$OUT/worker"

run_scenario() {
  local name="$1" dir="$2"
  mkdir -p "$dir/sdmc:/3ds/manga3ds/cache" "$dir/sdmc:/3ds/manga3ds/book" \
           "$dir/romfs:"
  cp "$OUT/certs/cert.pem" "$dir/romfs:/ca.pem"
  : > "$OUT/stats"
  echo "=== AUDIT21 scenario: $name ==="
  (
    cd "$dir"
    AUDIT21_BASE="$BASE" AUDIT21_JPEG="$JPEG" AUDIT21_STATS="$OUT/stats" \
      timeout 90 "$OUT/flow" "$name"
  )
}

if [ -n "${AUDIT21_ONLY:-}" ]; then
  run_scenario "$AUDIT21_ONLY" "$OUT/$AUDIT21_ONLY"
  echo "PASS audit21 host suite: $AUDIT21_ONLY"
  exit 0
fi
for name in repair21 restart21 menu_fast menu_idle menu_limits deadline stall20 three_changed partialindex-trickle abandoned retryonce; do
  run_scenario "$name" "$OUT/$name"
done
run_scenario saved_reused_index "$OUT/saved_reused_index"
run_scenario prediction_finished "$OUT/prediction_finished"
run_scenario prediction_inflight "$OUT/prediction_inflight"
run_scenario index_inflight "$OUT/index_inflight"
run_scenario cancel_index_wait "$OUT/cancel_index_wait"
run_scenario late_timeout "$OUT/late_timeout"
run_scenario errors_malformed "$OUT/errors_malformed"
run_scenario slow_interrupt_cancel "$OUT/slow_interrupt_cancel"
run_scenario rapid_pages_selection "$OUT/rapid_pages_selection"
run_scenario chapters_local "$OUT/chapters_local"
run_scenario memory_covers "$OUT/memory_covers"

mkdir -p "$OUT/reopen/sdmc:/3ds/manga3ds/cache" \
         "$OUT/reopen/sdmc:/3ds/manga3ds/book" "$OUT/reopen/romfs:"
cp "$OUT/certs/cert.pem" "$OUT/reopen/romfs:/ca.pem"
: > "$OUT/stats"
echo "=== AUDIT21 scenario: reopen_write ==="
(cd "$OUT/reopen" && AUDIT21_BASE="$BASE" AUDIT21_JPEG="$JPEG" \
  AUDIT21_STATS="$OUT/stats" timeout 90 "$OUT/flow" reopen_write)
echo "=== AUDIT21 scenario: reopen_read (fresh process, same SD data) ==="
(cd "$OUT/reopen" && AUDIT21_BASE="$BASE" AUDIT21_JPEG="$JPEG" \
  AUDIT21_STATS="$OUT/stats" timeout 90 "$OUT/flow" reopen_read)

echo "=== AUDIT21 scenario: worker_release ==="
(
  cd "$OUT/reopen"
  AUDIT21_BASE="$BASE" AUDIT21_STATS="$OUT/stats" \
    timeout 60 "$OUT/worker"
)

echo "PASS audit21 host suite: all scenarios"
