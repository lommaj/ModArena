"""
Remote Google Colab A100/H100 Setup Script for Tencent Hunyuan3D-2.1 (Ungated PBR Image-to-3D).
Executed on the remote Colab VM via:
  colab exec -s <session> -f tools/colab_hunyuan3d_setup.py
"""
import os
import subprocess
import sys


def run(cmd, cwd=None):
    print(f"[Setup] $ {cmd}", flush=True)
    subprocess.run(cmd, shell=True, check=True, cwd=cwd)


REPO = "/content/Hunyuan3D-2.1"
os.makedirs("/content/qf_in", exist_ok=True)
os.makedirs("/content/qf_out", exist_ok=True)

run("nvidia-smi --query-gpu=name,memory.total --format=csv,noheader")

if not os.path.isdir(REPO):
    run(f"git clone --depth 1 https://github.com/Tencent-Hunyuan/Hunyuan3D-2.1.git {REPO}")

# Curated dependencies compatible with Colab's pre-installed CUDA PyTorch
pkgs = (
    "ninja pybind11 transformers==4.46.0 diffusers==0.30.0 accelerate "
    "huggingface-hub safetensors einops opencv-python-headless imageio "
    "scikit-image rembg trimesh pygltflib xatlas omegaconf pyyaml tqdm "
    "pytorch-lightning torchmetrics timm onnxruntime torchdiffeq pydantic "
    "pymeshlab realesrgan basicsr"
)
run(f"pip install -q {pkgs}")

# Patch basicsr torchvision compat if needed (functional_tensor removed in torchvision >= 0.18)
run(
    "python3 -c \""
    "import glob, site; "
    "files = glob.glob(site.getsitepackages()[0] + '/basicsr/data/degradations.py'); "
    "[open(f, 'w').write(open(f).read().replace('torchvision.transforms.functional_tensor', 'torchvision.transforms.functional')) for f in files]"
    "\""
)

# Build custom CUDA rasterizer extension
run("pip install -e . --no-build-isolation -q", cwd=f"{REPO}/hy3dpaint/custom_rasterizer")

# Compile DifferentiableRenderer mesh_inpaint_processor extension
diff_dir = f"{REPO}/hy3dpaint/DifferentiableRenderer"
if os.path.isfile(f"{diff_dir}/compile_mesh_painter.sh"):
    run("bash compile_mesh_painter.sh", cwd=diff_dir)
else:
    run(
        "python3 -c \"import torch; from torch.utils.cpp_extension import load; "
        "load(name='mesh_inpaint_processor', sources=['mesh_inpaint_processor.cpp'], verbose=False)\"",
        cwd=diff_dir,
    )

# Download RealESRGAN_x4plus checkpoint for crisp PBR texture upscaling
ckpt_dir = f"{REPO}/hy3dpaint/ckpt"
os.makedirs(ckpt_dir, exist_ok=True)
esrgan_p = f"{ckpt_dir}/RealESRGAN_x4plus.pth"
if not os.path.isfile(esrgan_p):
    run(
        f"wget -q -O {esrgan_p} "
        "https://github.com/xinntao/Real-ESRGAN/releases/download/v0.1.0/RealESRGAN_x4plus.pth"
    )

print("[Setup] HUNYUAN3D_2_1_SETUP_OK", flush=True)
