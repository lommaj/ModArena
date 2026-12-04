"""
Remote Google Colab Standard-T4 (12.7GB RAM / 15.3GB VRAM) Inference Script for Hunyuan3D-2mini + Paint.
Runs each heavy neural stage in an isolated child Python process so Linux reclaims 100% of CPU RAM
and GPU VRAM between stages — NEVER OOMs on standard 12.7GB T4!

Stages (each skips automatically if its output file already exists on disk):
  Stage 0: Background Removal -> <stem>_cutout.png
  Stage 1: Hunyuan3D-2mini Shape Generation (35K faces) -> <stem>_white.glb
  Stage 2A: Hunyuan3D-2 Delight (albedo de-shadowing) -> <stem>_delight.png
  Stage 2B: Hunyuan3D-2 Multi-View Paint + 2K UV Bake -> <stem>.glb
"""
import glob
import os
import subprocess
import sys

IN_DIR = "/content/qf_in"
OUT_DIR = "/content/qf_out"
REPO_DIR = "/content/Hunyuan3D-2"
os.makedirs(OUT_DIR, exist_ok=True)


def run_stage(stage_name: str, code: str) -> None:
    print(f"[Infer] >>> Starting {stage_name} (isolated process)...", flush=True)
    env = os.environ.copy()
    env["PYTHONPATH"] = REPO_DIR + (":" + env["PYTHONPATH"] if env.get("PYTHONPATH") else "")
    env["PYTHONUNBUFFERED"] = "1"
    proc = subprocess.Popen(
        [sys.executable, "-c", code],
        cwd=REPO_DIR,
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1,
    )
    assert proc.stdout is not None
    for line in proc.stdout:
        print(line, end="", flush=True)
    ret = proc.wait()
    if ret != 0:
        raise RuntimeError(f"{stage_name} failed with exit code {ret}")


images = sorted([
    p for p in glob.glob(f"{IN_DIR}/*")
    if p.lower().endswith((".png", ".jpg", ".jpeg", ".webp"))
])
if not images:
    raise RuntimeError(f"No input images found in {IN_DIR}")

stems = [os.path.splitext(os.path.basename(p))[0] for p in images]

# === STAGE 0: BACKGROUND REMOVAL ===
if any(not os.path.isfile(f"{OUT_DIR}/{s}_cutout.png") for s in stems):
    run_stage("Stage 0: Background Removal", f"""
import glob, os
from PIL import Image
from hy3dgen.rembg import BackgroundRemover

rembg = BackgroundRemover()
for img_path in sorted(glob.glob("{IN_DIR}/*")):
    if not img_path.lower().endswith((".png", ".jpg", ".jpeg", ".webp")):
        continue
    stem = os.path.splitext(os.path.basename(img_path))[0]
    cutout_path = f"{OUT_DIR}/{{stem}}_cutout.png"
    if os.path.isfile(cutout_path):
        continue
    im = Image.open(img_path).convert("RGB")
    cut = rembg(im)
    cut.save(cutout_path)
    print(f"[Infer] Saved cutout -> {{cutout_path}}", flush=True)
""")

# === STAGE 1: HUNYUAN3D-2MINI SHAPE GENERATION ===
if any(not os.path.isfile(f"{OUT_DIR}/{s}_white.glb") for s in stems):
    run_stage("Stage 1: Hunyuan3D-2mini ShapeGen", f"""
import glob, os, time, torch
from PIL import Image
from hy3dgen.shapegen import Hunyuan3DDiTFlowMatchingPipeline
try:
    from hy3dgen.shapegen import FaceReducer, FloaterRemover, DegenerateFaceRemover
    has_post = True
except Exception:
    has_post = False

shape_pipe = Hunyuan3DDiTFlowMatchingPipeline.from_pretrained(
    "tencent/Hunyuan3D-2mini",
    subfolder="hunyuan3d-dit-v2-mini",
    use_safetensors=True,
    device="cuda",
)

for img_path in sorted(glob.glob("{IN_DIR}/*")):
    if not img_path.lower().endswith((".png", ".jpg", ".jpeg", ".webp")):
        continue
    stem = os.path.splitext(os.path.basename(img_path))[0]
    cutout_path = f"{OUT_DIR}/{{stem}}_cutout.png"
    white_glb = f"{OUT_DIR}/{{stem}}_white.glb"
    if os.path.isfile(white_glb):
        continue
    t0 = time.time()
    print(f"[Infer] Shaping '{{stem}}'...", flush=True)
    cut = Image.open(cutout_path).convert("RGBA")
    mesh = shape_pipe(
        image=cut,
        num_inference_steps=35,
        octree_resolution=256,
        num_chunks=20000,
        generator=torch.manual_seed(42),
        output_type="trimesh",
    )[0]
    target_faces = 10000 if ("gib" in stem.lower() or "chunk" in stem.lower()) else 35000
    if has_post:
        mesh = FloaterRemover()(mesh)
        mesh = DegenerateFaceRemover()(mesh)
        mesh = FaceReducer()(mesh, max_facenum=target_faces)
    elif len(mesh.faces) > target_faces:
        mesh = mesh.simplify_quadric_decimation(face_count=target_faces)
    mesh.export(white_glb)
    print(f"[Infer] Shaped '{{stem}}' -> {{white_glb}} ({{len(mesh.faces)}} faces) in {{time.time() - t0:.1f}}s", flush=True)
""")

# === STAGE 2A: ALBEDO DELIGHTING (Isolated Process — ~3.5GB RAM) ===
if any(not os.path.isfile(f"{OUT_DIR}/{s}_delight.png") for s in stems):
    run_stage("Stage 2A: Hunyuan3D-2 Delight", f"""
import glob, os, time
import huggingface_hub
from PIL import Image
from hy3dgen.texgen.pipelines import Hunyuan3DTexGenConfig, Hunyuan3DPaintPipeline
from hy3dgen.texgen.utils.dehighlight_utils import Light_Shadow_Remover

snap = huggingface_hub.snapshot_download(
    repo_id="tencent/Hunyuan3D-2",
    allow_patterns=["hunyuan3d-delight-v2-0/*"],
)
delight_path = os.path.join(snap, "hunyuan3d-delight-v2-0")
cfg = Hunyuan3DTexGenConfig(delight_path, "", "hunyuan3d-paint-v2-0-turbo")
delight_model = Light_Shadow_Remover(cfg)

recenter = Hunyuan3DPaintPipeline.recenter_image
for img_path in sorted(glob.glob("{IN_DIR}/*")):
    if not img_path.lower().endswith((".png", ".jpg", ".jpeg", ".webp")):
        continue
    stem = os.path.splitext(os.path.basename(img_path))[0]
    cutout_path = f"{OUT_DIR}/{{stem}}_cutout.png"
    delight_out = f"{OUT_DIR}/{{stem}}_delight.png"
    if os.path.isfile(delight_out):
        continue
    t0 = time.time()
    cut = Image.open(cutout_path).convert("RGBA")
    centered = recenter(None, cut)
    delighted = delight_model(centered)
    delighted.save(delight_out)
    print(f"[Infer] Delighted '{{stem}}' -> {{delight_out}} in {{time.time() - t0:.1f}}s", flush=True)
""")

# === STAGE 2B: MULTI-VIEW PAINT + 2K UV BAKE (Isolated Process — NO delight model in RAM!) ===
if any(not os.path.isfile(f"{OUT_DIR}/{s}.glb") for s in stems):
    run_stage("Stage 2B: Hunyuan3D-2 Multi-View Paint + UV Bake", f"""
import glob, os, time, torch, trimesh
import huggingface_hub
from PIL import Image
from diffusers import DiffusionPipeline, LCMScheduler
from hy3dgen.texgen.pipelines import Hunyuan3DTexGenConfig, Hunyuan3DPaintPipeline
from hy3dgen.texgen.utils.multiview_utils import Multiview_Diffusion_Net

snap = huggingface_hub.snapshot_download(
    repo_id="tencent/Hunyuan3D-2",
    allow_patterns=["hunyuan3d-paint-v2-0-turbo/*"],
    ignore_patterns=["**/unet/diffusion_pytorch_model.bin"],
)
mv_path = os.path.join(snap, "hunyuan3d-paint-v2-0-turbo")

# Ensure vae & text_encoder have .safetensors siblings so diffusers stays in zero-copy
# use_safetensors=True mode and loads the 3.5GB fp16 UNet safetensors instead of the 7GB fp32 .bin!
from safetensors.torch import save_file
for rel_bin, rel_st in [
    ("vae/diffusion_pytorch_model.bin", "vae/diffusion_pytorch_model.safetensors"),
    ("text_encoder/pytorch_model.bin", "text_encoder/model.safetensors"),
]:
    p_bin = os.path.join(mv_path, rel_bin)
    p_st = os.path.join(mv_path, rel_st)
    if os.path.isfile(p_bin) and not os.path.isfile(p_st):
        print(f"[Infer] Converting {{rel_bin}} -> fp16 safetensors...", flush=True)
        sd = torch.load(p_bin, map_location="cpu", weights_only=True)
        sd_fp16 = {{
            k: (v.half().contiguous() if v.is_floating_point() else v.contiguous())
            for k, v in sd.items()
        }}
        save_file(sd_fp16, p_st)
        del sd, sd_fp16

cfg = Hunyuan3DTexGenConfig("", mv_path, "hunyuan3d-paint-v2-0-turbo")

class LowMemMultiviewNet(Multiview_Diffusion_Net):
    def __init__(self, config):
        self.device = config.device
        self.view_size = 512
        mv_dir = config.multiview_ckpt_path

        # Load every component cleanly in fp16 directly to CUDA (0GB UNet CPU RAM!)
        # and construct HunyuanPaintPipeline directly — bypasses both Tencent's 7GB .bin
        # loader and Diffusers' custom_pipeline validator!
        import json
        from diffusers import AutoencoderKL, DDIMScheduler
        from diffusers.models import UNet2DConditionModel
        from transformers import CLIPImageProcessor, CLIPTextModel, CLIPTokenizer
        from safetensors.torch import load_file
        from hy3dgen.texgen.hunyuanpaint.unet import modules as unet_modules
        from hy3dgen.texgen.hunyuanpaint.pipeline import HunyuanPaintPipeline

        print("[Infer] Loading VAE, CLIP text encoder, tokenizer & scheduler to CUDA...", flush=True)
        vae = AutoencoderKL.from_pretrained(
            os.path.join(mv_dir, "vae"),
            torch_dtype=torch.float16,
            use_safetensors=True,
            low_cpu_mem_usage=True,
        ).to("cuda")
        text_encoder = CLIPTextModel.from_pretrained(
            os.path.join(mv_dir, "text_encoder"),
            torch_dtype=torch.float16,
            use_safetensors=True,
            low_cpu_mem_usage=True,
        ).to("cuda")
        tokenizer = CLIPTokenizer.from_pretrained(os.path.join(mv_dir, "tokenizer"))
        feature_extractor = CLIPImageProcessor.from_pretrained(os.path.join(mv_dir, "feature_extractor"))
        base_sched = DDIMScheduler.from_pretrained(os.path.join(mv_dir, "scheduler"))
        scheduler = LCMScheduler.from_config(base_sched.config, timestep_spacing="trailing")

        unet_dir = os.path.join(mv_dir, "unet")
        with open(os.path.join(unet_dir, "config.json"), "r", encoding="utf-8") as f:
            cfg_json = json.load(f)
        print("[Infer] Streaming 3.5GB fp16 UNet2p5D directly to CUDA (0GB CPU RAM)...", flush=True)
        with torch.device("meta"):
            base_unet = UNet2DConditionModel(**cfg_json)
            unet_model = unet_modules.UNet2p5DConditionModel(base_unet)
        sd = load_file(os.path.join(unet_dir, "diffusion_pytorch_model.safetensors"), device="cuda")
        missing, _ = unet_model.load_state_dict(sd, strict=False, assign=True)
        if missing:
            raise RuntimeError(f"Missing UNet keys: {{missing[:10]}}")
        del sd
        unet_model = unet_model.to(device="cuda", dtype=torch.float16)

        pipeline = HunyuanPaintPipeline(
            vae=vae,
            text_encoder=text_encoder,
            tokenizer=tokenizer,
            unet=unet_model,
            scheduler=scheduler,
            feature_extractor=feature_extractor,
            safety_checker=None,
        )
        pipeline.set_turbo(True)
        pipeline.set_progress_bar_config(disable=True)
        self.pipeline = pipeline

class PaintOnlyPipeline(Hunyuan3DPaintPipeline):
    def load_models(self):
        torch.cuda.empty_cache()
        self.models["delight_model"] = lambda img: img
        self.models["multiview_model"] = LowMemMultiviewNet(self.config)

paint_pipe = PaintOnlyPipeline(cfg)

for img_path in sorted(glob.glob("{IN_DIR}/*")):
    if not img_path.lower().endswith((".png", ".jpg", ".jpeg", ".webp")):
        continue
    stem = os.path.splitext(os.path.basename(img_path))[0]
    white_glb = f"{OUT_DIR}/{{stem}}_white.glb"
    delight_out = f"{OUT_DIR}/{{stem}}_delight.png"
    final_glb = f"{OUT_DIR}/{{stem}}.glb"
    if os.path.isfile(final_glb):
        continue
    t0 = time.time()
    print(f"[Infer] Painting 2K multi-view texture for '{{stem}}'...", flush=True)
    mesh = trimesh.load(white_glb, force="mesh")
    delighted = Image.open(delight_out).convert("RGB")
    tex_mesh = paint_pipe(mesh, image=delighted)
    tex_mesh.export(final_glb)
    size_mb = os.path.getsize(final_glb) / (1024.0 * 1024.0)
    print(f"[Infer] DONE {{final_glb}} ({{size_mb:.1f}} MB) in {{time.time() - t0:.1f}}s!", flush=True)
""")

print("[Infer] ALL_MODELS_COMPLETE", flush=True)
