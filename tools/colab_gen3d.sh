#!/usr/bin/env bash
set -euo pipefail

# One-command Cloud Image-to-3D PBR .GLB Generator powered by Google Colab A100 + Hunyuan3D-2.1!
# Automatically provisions a Colab A100 GPU, installs Hunyuan3D-2.1, uploads your image,
# generates a sculpted 35K-poly PBR .glb, downloads it locally, and stops the VM to save units!
#
# Usage:
#   ./tools/colab_gen3d.sh <input_image.png> <output.glb> [--keep] [--gpu A100]

if [ "$#" -lt 2 ]; then
  echo "Usage: $0 <input_image.png> <output.glb> [--keep] [--gpu A100]"
  exit 1
fi

INPUT_IMG="$1"
OUTPUT_GLB="$2"
shift 2

KEEP_VM=0
GPU_TYPE="A100"
SESSION="qf3d"
while [ "$#" -gt 0 ]; do
  case "$1" in
    --keep) KEEP_VM=1 ;;
    --gpu) GPU_TYPE="$2"; shift ;;
    --session) SESSION="$2"; shift ;;
  esac
  shift
done

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BASENAME="$(basename "$INPUT_IMG")"
STEM="${BASENAME%.*}"

cleanup() {
  if [ "$KEEP_VM" -eq 0 ]; then
    echo "[colab_gen3d] Stopping Colab VM '$SESSION' to save compute units..."
    colab stop -s "$SESSION" >/dev/null 2>&1 || true
  else
    echo "[colab_gen3d] Keeping Colab VM '$SESSION' warm (--keep). Remember to run: colab stop -s $SESSION"
  fi
}
trap cleanup EXIT

if ! colab status -s "$SESSION" >/dev/null 2>&1; then
  echo "[colab_gen3d] Provisioning Colab $GPU_TYPE GPU session '$SESSION'..."
  colab new -s "$SESSION" --gpu "$GPU_TYPE"
  colab exec -s "$SESSION" -f "$SCRIPT_DIR/colab_hunyuan3d_setup.py"
fi

echo "[colab_gen3d] Uploading '$INPUT_IMG' -> /content/qf_in/$BASENAME"
colab exec -s "$SESSION" "import glob, os; [os.remove(p) for p in glob.glob('/content/qf_in/*') if os.path.isfile(p)]"
colab upload -s "$SESSION" "$INPUT_IMG" "/content/qf_in/$BASENAME"

echo "[colab_gen3d] Running Hunyuan3D-2.1 on Colab $GPU_TYPE..."
colab exec -s "$SESSION" -f "$SCRIPT_DIR/colab_hunyuan3d_infer.py"

mkdir -p "$(dirname "$OUTPUT_GLB")"
echo "[colab_gen3d] Downloading /content/qf_out/${STEM}.glb -> $OUTPUT_GLB"
colab download -s "$SESSION" "/content/qf_out/${STEM}.glb" "$OUTPUT_GLB"
echo "[colab_gen3d] SUCCESS! Saved $OUTPUT_GLB"
