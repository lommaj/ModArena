#!/usr/bin/env bash
set -euo pipefail

# Slice any humanoid character .glb into individual capped dismemberment gibs
# using Blender headless CLI (bmesh.ops.bisect_plane + wet-crimson gore caps).
#
# Usage:
#   ./tools/slice_gibs.sh <input_character.glb> <variant_name>
# Example:
#   ./tools/slice_gibs.sh ~/Downloads/zombie.glb zombie
#   -> exports to ~/Library/Application Support/Godot/app_userdata/QuankFree Arena/mods/gibs/zombie/

if [ "$#" -lt 2 ]; then
  echo "Usage: $0 <input_character.glb> <variant_name> [output_dir]"
  echo "Example: $0 mods/core/models/humanoid_commando.glb commando"
  exit 1
fi

INPUT_GLB="$1"
VARIANT="$2"
DEFAULT_OUT="$HOME/Library/Application Support/Godot/app_userdata/QuankFree Arena/mods/gibs/$VARIANT"
OUT_DIR="${3:-$DEFAULT_OUT}"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BLENDER_BIN="${BLENDER_BIN:-/Applications/Blender.app/Contents/MacOS/Blender}"

if [ ! -x "$BLENDER_BIN" ]; then
  BLENDER_BIN="$(command -v blender || true)"
fi
if [ -z "$BLENDER_BIN" ]; then
  echo "Error: Blender not found. Set BLENDER_BIN or install Blender.app."
  exit 1
fi

exec "$BLENDER_BIN" --background --factory-startup --python "$SCRIPT_DIR/slice_character_gibs.py" -- "$INPUT_GLB" "$OUT_DIR"
