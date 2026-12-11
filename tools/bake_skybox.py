"""Convert a Poly Haven equirectangular .hdr into 6 OpenGL cubemap PNG faces using Blender + NumPy."""
from pathlib import Path
import sys
import math
import numpy as np
import bpy

ROOT = Path(__file__).resolve().parents[1]
HDR_PATH = ROOT / 'art_src/downloads/hdri/satara_night_no_lamps_2k.hdr'
OUT_DIR = ROOT / 'code/resources/skybox/night'
FACE_SIZE = 1024
EXPOSURE = 0.42      # Keep sky deep midnight indigo while stars sparkle cleanly
YAW_DEG = 120.0      # Aim cleanest Milky Way patch above the courtyard north wall

OUT_DIR.mkdir(parents=True, exist_ok=True)
img = bpy.data.images.load(str(HDR_PATH))
W, H = img.size[0], img.size[1]
# Blender stores image pixels bottom-to-top (row 0 = nadir), flip vertically so row 0 = zenith (+Y)
pix = np.array(img.pixels[:], dtype=np.float32).reshape(H, W, 4)[::-1, :, :3]
bpy.data.images.remove(img)

# Standard OpenGL cubemap face directions (top-down row 0 -> v = -1)
u = (np.arange(FACE_SIZE, dtype=np.float32) + 0.5) / FACE_SIZE * 2.0 - 1.0
v = (np.arange(FACE_SIZE, dtype=np.float32) + 0.5) / FACE_SIZE * 2.0 - 1.0
uu, vv = np.meshgrid(u, v)
ones = np.ones_like(uu)

faces = {
    'px': (ones, -vv, -uu),
    'nx': (-ones, -vv, uu),
    'py': (uu, ones, vv),
    'ny': (uu, -ones, -vv),
    'pz': (uu, -vv, ones),
    'nz': (-uu, -vv, -ones),
}

yaw_rad = math.radians(YAW_DEG)

for name, (dx, dy, dz) in faces.items():
    norm = np.sqrt(dx * dx + dy * dy + dz * dz)
    dx, dy, dz = dx / norm, dy / norm, dz / norm

    phi = np.arctan2(dz, dx) + yaw_rad
    theta = np.arccos(np.clip(dy, -1.0, 1.0))

    # Sample strictly above the HDRI horizon tree line (theta in [0, 0.36*pi]) so no giant blurred trees loom above the courtyard
    theta_clean = np.minimum(theta, math.pi * 0.5) * 0.68
    fx = (phi / (2.0 * math.pi) % 1.0) * (W - 1)
    fy = (theta_clean / math.pi) * (H - 1)

    x0 = np.floor(fx).astype(np.int32)
    y0 = np.floor(fy).astype(np.int32)
    x1 = (x0 + 1) % W
    y1 = np.minimum(y0 + 1, H - 1)
    wx = (fx - x0)[..., None]
    wy = (fy - y0)[..., None]

    c00 = pix[y0, x0]
    c10 = pix[y0, x1]
    c01 = pix[y1, x0]
    c11 = pix[y1, x1]
    lin = (c00 * (1 - wx) + c10 * wx) * (1 - wy) + (c01 * (1 - wx) + c11 * wx) * wy

    # Deep midnight-blue grade: crisp pinpoint stars over clean indigo gradient
    horizon_mask = np.clip((dy + 0.05) / 0.25, 0.0, 1.0)[..., None]
    cool_grade = np.array([0.52, 0.70, 1.40], dtype=np.float32)
    star_signal = np.maximum(lin - 0.012, 0.0) * 1.45
    sky_grad = (
        np.array([0.005, 0.011, 0.032], dtype=np.float32) * (1.0 - np.clip(dy, 0.0, 1.0)[..., None])
        + np.array([0.0015, 0.004, 0.014], dtype=np.float32) * np.clip(dy, 0.0, 1.0)[..., None]
    )
    graded = (lin * EXPOSURE * 0.30 + star_signal * 1.15) * cool_grade * horizon_mask + sky_grad
    mapped = graded / (1.0 + graded)
    srgb = np.power(np.clip(mapped, 0.0, 1.0), 1.0 / 2.2)

    # Save via Blender (expects bottom-to-top RGBA float)
    out_img = bpy.data.images.new(name, width=FACE_SIZE, height=FACE_SIZE, alpha=False)
    rgba = np.ones((FACE_SIZE, FACE_SIZE, 4), dtype=np.float32)
    rgba[:, :, :3] = srgb[::-1, :, :]
    out_img.pixels.foreach_set(rgba.ravel())
    out_img.filepath_raw = str(OUT_DIR / f'{name}.png')
    out_img.file_format = 'PNG'
    out_img.save()
    bpy.data.images.remove(out_img)
    print(f"[Skybox] Saved {OUT_DIR / (name + '.png')}")
