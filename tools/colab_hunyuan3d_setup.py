"""
Remote Google Colab Standard-T4 (12.7GB RAM / 15.3GB VRAM) Setup Script for Tencent Hunyuan3D-2 + 2mini.
Uses zero-copy .safetensors weights + compiles custom_rasterizer & mesh_painter cleanly on Python 3.13!
"""
import os
import subprocess
import sys
import sysconfig


def run(cmd, cwd=None, allow_fail=False):
    print(f"[Setup] $ {cmd}", flush=True)
    p = subprocess.Popen(cmd, shell=True, cwd=cwd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    lines = []
    for line in p.stdout:
        lines.append(line.rstrip())
        if len(lines) % 15 == 1 or "error" in line.lower() or "built" in line.lower() or "successfully" in line.lower():
            print("  " + line.rstrip(), flush=True)
    rc = p.wait()
    if rc != 0 and not allow_fail:
        print("\n".join(lines[-25:]), flush=True)
        raise RuntimeError(f"Command failed ({rc}): {cmd}")
    return rc


REPO = "/content/Hunyuan3D-2"
os.makedirs("/content/qf_in", exist_ok=True)
os.makedirs("/content/qf_out", exist_ok=True)

run("python3 --version && free -h | head -n 2 && nvidia-smi --query-gpu=name,memory.total --format=csv,noheader")

if not os.path.isdir(REPO):
    run(f"git clone --depth 1 https://github.com/Tencent-Hunyuan/Hunyuan3D-2.git {REPO}")

# Core lightweight packages for Hunyuan3D-2 (Python 3.13 compatible, pin transformers 4.48 for DINOv2 key names!)
core_pkgs = (
    "ninja pybind11 transformers==4.48.3 diffusers==0.32.2 accelerate huggingface-hub safetensors "
    "einops opencv-python-headless imageio scikit-image rembg trimesh pygltflib "
    "xatlas omegaconf pyyaml tqdm timm onnxruntime fast-simplification pymeshlab"
)
run(f"pip install -q {core_pkgs}")
run("pip install -e . --no-deps -q", cwd=REPO)

# Compile custom_rasterizer CUDA extension
try:
    import custom_rasterizer
    print("[Setup] custom_rasterizer already installed!", flush=True)
except Exception:
    run("pip install -e . --no-build-isolation", cwd=f"{REPO}/hy3dgen/texgen/custom_rasterizer")

# Compile mesh_painter C++ extension (without needing python3-config)
diff_dir = f"{REPO}/hy3dgen/texgen/differentiable_renderer"
ext_suffix = sysconfig.get_config_var("EXT_SUFFIX") or ".so"
target_so = os.path.join(diff_dir, f"mesh_processor{ext_suffix}")
if os.path.isfile(f"{diff_dir}/mesh_processor.cpp") and not os.path.isfile(target_so):
    py_inc = sysconfig.get_path("include")
    import pybind11
    pb_inc = pybind11.get_include()
    run(
        f"g++ -O3 -Wall -shared -std=c++17 -fPIC -I'{py_inc}' -I'{pb_inc}' "
        f"mesh_processor.cpp -o '{target_so}'",
        cwd=diff_dir,
    )

# Verify imports cleanly
sys.path.insert(0, REPO)
from hy3dgen.rembg import BackgroundRemover
from hy3dgen.shapegen import Hunyuan3DDiTFlowMatchingPipeline
from hy3dgen.texgen import Hunyuan3DPaintPipeline
print("[Setup] HUNYUAN3D_2_T4_SETUP_OK", flush=True)
