#!/usr/bin/env bash
set -euo pipefail

# One-command Character Import Pipeline:
#   1. Auto-rigs any static A-pose .glb (from TRELLIS.2, Meshy, Tripo, Hunyuan3D)
#      onto QuankFree's exact 12-bone Skeleton3D -> user://mods/characters/<variant>/character.glb
#   2. Auto-slices that rigged character into all 11 wet-crimson gore-capped limb .glbs
#      -> user://mods/gibs/<variant>/gib_*.glb
#
# Usage:
#   ./tools/prepare_character.sh <input.glb> <variant_name> [--rotate-z 180]
# Example:
#   ./tools/prepare_character.sh ~/Downloads/commando_front_apose.glb commando

if [ "$#" -lt 2 ]; then
  echo "Usage: $0 <input.glb> <variant_name> [--rotate-z <deg>]"
  echo "Example: $0 ~/Downloads/commando_front_apose.glb commando"
  exit 1
fi

INPUT_GLB="$1"
VARIANT="$2"
shift 2

USER_MODS="$HOME/Library/Application Support/Godot/app_userdata/QuankFree Arena/mods"
CHAR_OUT="$USER_MODS/characters/$VARIANT/character.glb"
GIBS_OUT="$USER_MODS/gibs/$VARIANT"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BLENDER_BIN="${BLENDER_BIN:-/Applications/Blender.app/Contents/MacOS/Blender}"

if [ ! -x "$BLENDER_BIN" ]; then
  BLENDER_BIN="$(command -v blender || true)"
fi
if [ -z "$BLENDER_BIN" ]; then
  echo "Error: Blender not found. Set BLENDER_BIN or install Blender.app."
  exit 1
fi

echo "=== [1/2] Auto-rigging '$INPUT_GLB' -> '$CHAR_OUT' ==="
"$BLENDER_BIN" --background --factory-startup --python "$SCRIPT_DIR/rig_character.py" -- "$INPUT_GLB" "$CHAR_OUT" "$@"

echo "=== [2/2] Auto-slicing 11 gore-capped limb gibs -> '$GIBS_OUT' ==="
"$BLENDER_BIN" --background --factory-startup --python "$SCRIPT_DIR/slice_character_gibs.py" -- "$CHAR_OUT" "$GIBS_OUT"

echo ""
echo "DONE! Run './tools/asset_sheet.sh' to inspect your rigged character & sliced gibs live in Godot!"
