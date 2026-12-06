#!/usr/bin/env bash
# Rebuilds the simulator and relaunches the window whenever a UI source,
# header, asset or fixture changes. Arguments are passed to lcd-sim.
# Uses watchexec if installed (brew install watchexec), otherwise polls.
set -u
cd "$(dirname "$0")/.."
WATCH_DIRS=(../main ../include ../data src shims fixtures config)

if command -v watchexec >/dev/null 2>&1; then
  args=(); for d in "${WATCH_DIRS[@]}"; do args+=(-w "$d"); done
  exec watchexec -r "${args[@]}" -e c,cpp,h,json,png -- \
    "make -s build && ./build/lcd-sim $*"
fi

echo "[watch] watchexec not found; polling every 0.5 s (brew install watchexec for instant reloads)"
snapshot() { find "${WATCH_DIRS[@]}" -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.json' -o -name '*.png' \) -exec stat -c '%n %Y' {} + 2>/dev/null || \
             find "${WATCH_DIRS[@]}" -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.json' -o -name '*.png' \) -exec stat -f '%N %m' {} +; }
pid=""
launch() {
  [ -n "$pid" ] && kill "$pid" 2>/dev/null && wait "$pid" 2>/dev/null
  if make -s build; then ./build/lcd-sim "$@" & pid=$!; else pid=""; echo "[watch] build failed; waiting for changes"; fi
}
trap '[ -n "$pid" ] && kill "$pid" 2>/dev/null; exit 0' INT TERM
last="$(snapshot | md5sum 2>/dev/null || snapshot | md5)"
launch "$@"
while sleep 0.5; do
  now="$(snapshot | md5sum 2>/dev/null || snapshot | md5)"
  if [ "$now" != "$last" ]; then last="$now"; echo "[watch] change detected; rebuilding"; launch "$@"; fi
done
