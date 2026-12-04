#!/usr/bin/env bash
set -euo pipefail

# Launch QuankFree Arena directly into the Interactive 3D Asset Sheet & Gore Lab!
# Lets you inspect characters, sliced gibs, weapons, props, and trigger live
# limb severing & rocket gib explosions in real time or 0.25x slow-mo.

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
GODOT_BIN="${GODOT_BIN:-/Applications/Godot.app/Contents/MacOS/Godot}"

if [ ! -x "$GODOT_BIN" ]; then
  GODOT_BIN="$(command -v godot || true)"
fi
if [ -z "$GODOT_BIN" ]; then
  echo "Error: Godot 4 binary not found. Set GODOT_BIN or install Godot.app."
  exit 1
fi

exec "$GODOT_BIN" --path "$PROJECT_DIR" -- --showcase "$@"
