"""
Remote Google Colab A100/H100 Inference Script for Tencent Hunyuan3D-2.1.
Reads all images in /content/qf_in/, generates sculpted 3D meshes + multi-view PBR textures,
and writes game-ready textured .glb files to /content/qf_out/<stem>.glb.
"""
import glob
import os
import sys
import time
from PIL import Image

REPO = "/content/Hunyuan3D-2.1"
sys.path.insert(0, f"{REPO}/hy3dshape")
sys.path.insert(0, f"{REPO}/hy3dpaint")
os.chdir(REPO)

from hy3dshape.rembg import BackgroundRemover
from hy3dshape.pipelines import Hunyuan3DDiTFlowMatchingPipeline
from hy3dshape.postprocessors import FaceReducer
from textureGenPipeline import Hunyuan3DPaintPipeline, Hunyuan3DPaintConfig

# Keep pipelines warm across colab exec calls in the same kernel!
if "_QF_SHAPE_PIPE" not in globals():
    print("[Infer] Loading Hunyuan3D-2.1 Shape Pipeline (ungated)...", flush=True)
    _QF_SHAPE_PIPE = Hunyuan3DDiTFlowMatchingPipeline.from_pretrained("tencent/Hunyuan3D-2.1")
    _QF_REMBG = BackgroundRemover()
    _QF_REDUCER = FaceReducer()

if "_QF_PAINT_PIPE" not in globals():
    print("[Infer] Loading Hunyuan3D-2.1 PBR Paint Pipeline...", flush=True)
    conf = Hunyuan3DPaintConfig(max_num_view=6, resolution=512)
    conf.realesrgan_ckpt_path = "hy3dpaint/ckpt/RealESRGAN_x4plus.pth"
    conf.multiview_cfg_path = "hy3dpaint/cfgs/hunyuan-paint-pbr.yaml"
    conf.custom_pipeline = "hy3dpaint/hunyuanpaintpbr"
    _QF_PAINT_PIPE = Hunyuan3DPaintPipeline(conf)

in_dir = "/content/qf_in"
out_dir = "/content/qf_out"
os.makedirs(out_dir, exist_ok=True)

images = sorted([
    p for p in glob.glob(f"{in_dir}/*")
    if p.lower().endswith((".png", ".jpg", ".jpeg", ".webp"))
])
if not images:
    raise RuntimeError(f"No input images found in {in_dir}")

for img_path in images:
    stem = os.path.splitext(os.path.basename(img_path))[0]
    white_glb = f"{out_dir}/{stem}_white.glb"
    final_glb = f"{out_dir}/{stem}.glb"
    t0 = time.time()
    print(f"\n[Infer] === Processing {stem} ===", flush=True)

    raw_img = Image.open(img_path).convert("RGB")
    cutout = _QF_REMBG(raw_img)
    cutout_path = f"{out_dir}/{stem}_cutout.png"
    cutout.save(cutout_path)

    print("[Infer] 1/3 Generating 3D shape mesh...", flush=True)
    mesh = _QF_SHAPE_PIPE(image=cutout)[0]

    target_faces = 10000 if "gib" in stem.lower() or "chunk" in stem.lower() else 35000
    print(f"[Infer] 2/3 Decimating to ~{target_faces} faces...", flush=True)
    mesh = _QF_REDUCER(mesh, max_facenum=target_faces)
    mesh.export(white_glb)

    print("[Infer] 3/3 Synthesizing multi-view PBR textures...", flush=True)
    _QF_PAINT_PIPE(
        mesh_path=white_glb,
        image_path=cutout_path,
        output_mesh_path=final_glb,
    )
    size_mb = os.path.getsize(final_glb) / (1024.0 * 1024.0)
    print(f"[Infer] DONE {final_glb} ({size_mb:.1f} MB) in {time.time() - t0:.1f}s!", flush=True)
