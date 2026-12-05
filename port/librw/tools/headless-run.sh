#!/bin/bash
# A headless run of the librw port: with SDL's offscreen driver, a fixed number of frames, and
# the stream trace on, the game must reach its front end and open the front-end TXDs.
#
# usage: headless-run.sh EXECUTABLE GAME_DIR [FRAMES]
set -u
executable=$(realpath "$1")
game=$(realpath "$2")
frames=${3:-40000}
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir -p "$scratch/user"
failed=0

(
  cd "$scratch" &&
    timeout -s KILL 240 env -i PATH=/usr/bin:/bin \
      SDL_VIDEODRIVER=offscreen GTASA_HEADLESS_FRAMES="$frames" GTASA_PORT_TRACE=1 \
      RESLOPSA_TRACE_STREAMS=1 GTASA_USER_DIR="$scratch/user" \
      "$executable" --data "$game"
) > "$scratch/out" 2>&1
status=$?
echo "--- exit status $status"
grep -E "game state|headless|librw stream" "$scratch/out" | tail -20

if [ "$status" != 0 ]; then
  echo "::error::exit status $status, not 0"
  failed=1
elif ! grep -q "game state 7" "$scratch/out"; then
  echo "::error::never reached the front end (game state 7)"
  failed=1
elif ! grep -qi "librw stream: .*[\\/]fronten.*\.txd" "$scratch/out"; then
  echo "::error::no front-end TXD was opened"
  failed=1
elif ! grep -q "headless: 0 frames to go" "$scratch/out"; then
  echo "::error::the frame limit was never reached"
  failed=1
fi
exit $failed
