"""
Generates cohesive Cozy Kitchen PBR textures, 3 atmospheric skybox cubemaps
(morning / sunset / night), and clean UV-mapped .obj/.mtl kitchen meshes
to be loaded through Assimp at runtime.
"""
import math
import os
import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "code", "resources"))
TEX_DIR = os.path.join(ROOT, "textures")
SKY_DIR = os.path.join(ROOT, "skybox")
MOD_DIR = os.path.join(ROOT, "models", "kitchen")
for d in (TEX_DIR, SKY_DIR, MOD_DIR):
    os.makedirs(d, exist_ok=True)


# ---------------------------------------------------------------------------
# Noise & normal-map helpers (tileable)
# ---------------------------------------------------------------------------
def value_noise_2d(h, w, gh, gw, seed=0):
    rng = np.random.default_rng(seed)
    grid = rng.random((gh, gw), dtype=np.float32)
    y = np.linspace(0, gh, h, endpoint=False, dtype=np.float32)
    x = np.linspace(0, gw, w, endpoint=False, dtype=np.float32)
    yi = np.floor(y).astype(np.int32) % gh
    xi = np.floor(x).astype(np.int32) % gw
    yf = y - np.floor(y)
    xf = x - np.floor(x)
    u = xf * xf * (3.0 - 2.0 * xf)
    v = yf * yf * (3.0 - 2.0 * yf)
    y1 = (yi + 1) % gh
    x1 = (xi + 1) % gw
    c00 = grid[np.ix_(yi, xi)]
    c10 = grid[np.ix_(yi, x1)]
    c01 = grid[np.ix_(y1, xi)]
    c11 = grid[np.ix_(y1, x1)]
    top = c00 * (1.0 - u)[None, :] + c10 * u[None, :]
    bot = c01 * (1.0 - u)[None, :] + c11 * u[None, :]
    return top * (1.0 - v)[:, None] + bot * v[:, None]


def fbm_2d(size, base_grid=8, octaves=4, seed=0):
    acc = np.zeros((size, size), dtype=np.float32)
    amp = 0.5
    norm = 0.0
    for i in range(octaves):
        g = base_grid * (2 ** i)
        acc += amp * value_noise_2d(size, size, g, g, seed=seed + i * 31)
        norm += amp
        amp *= 0.5
    return acc / norm


def height_to_normal(height, strength=3.0):
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5 * strength
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5 * strength
    nx = -dx
    ny = -dy
    nz = np.ones_like(height)
    length = np.sqrt(nx * nx + ny * ny + nz * nz) + 1e-6
    r = ((nx / length) * 0.5 + 0.5) * 255.0
    g = ((ny / length) * 0.5 + 0.5) * 255.0
    b = ((nz / length) * 0.5 + 0.5) * 255.0
    return np.stack([r, g, b], axis=-1).clip(0, 255).astype(np.uint8)


def save_rgb(arr, path):
    Image.fromarray(arr.clip(0, 255).astype(np.uint8), mode="RGB").save(path)


def save_pbr_set(name, albedo, height, roughness, metallic, ao=None, normal_strength=3.0):
    if ao is None:
        ao = np.ones_like(roughness)
    save_rgb(albedo, os.path.join(TEX_DIR, f"{name}_albedo.png"))
    save_rgb(height_to_normal(height, normal_strength), os.path.join(TEX_DIR, f"{name}_normal.png"))
    # glTF ORM convention: R=AO, G=Roughness, B=Metallic
    orm = np.stack([ao * 255.0, roughness * 255.0, metallic * 255.0], axis=-1)
    save_rgb(orm, os.path.join(TEX_DIR, f"{name}_orm.png"))


# ---------------------------------------------------------------------------
# 1. Procedural PBR textures (512x512)
# ---------------------------------------------------------------------------
def generate_textures():
    S = 1024
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S

    # --- Warm Oak Floor Planks ---
    num_rows = 8
    row = np.floor(yy * num_rows).astype(np.int32)
    row_f = (yy * num_rows) % 1.0
    rng = np.random.default_rng(42)
    row_offsets = rng.random(num_rows)
    col_x = (xx * 2.0 + row_offsets[row]) % 1.0
    plank_id = row * 7 + np.floor(xx * 2.0 + row_offsets[row]).astype(np.int32)
    plank_tint = 0.88 + 0.24 * (((plank_id * 37) % 19) / 18.0)

    grain = value_noise_2d(S, S, 64, 8, seed=11) * 0.6 + value_noise_2d(S, S, 128, 16, seed=12) * 0.4
    rings = 0.5 + 0.5 * np.sin((yy * 48.0 + grain * 4.5 + plank_id * 1.7) * math.pi)
    wood_var = (0.72 + 0.28 * rings) * plank_tint

    seam_y = np.minimum(row_f, 1.0 - row_f)
    seam_x = np.minimum(col_x, 1.0 - col_x)
    seam_mask = np.clip(np.minimum(seam_y * 45.0, seam_x * 90.0), 0.0, 1.0)

    base_oak = np.array([186.0, 134.0, 86.0], dtype=np.float32)
    albedo = base_oak[None, None, :] * wood_var[:, :, None] * (0.42 + 0.58 * seam_mask[:, :, None])
    height = 0.18 * rings + 0.82 * seam_mask
    rough = np.clip(0.36 + 0.14 * (1.0 - rings) + 0.35 * (1.0 - seam_mask), 0.2, 0.9)
    metal = np.zeros((S, S), dtype=np.float32)
    ao = 0.55 + 0.45 * seam_mask
    save_pbr_set("oak_floor", albedo, height, rough, metal, ao, normal_strength=4.5)

    # --- Walnut Butcher-Block Tabletop ---
    strips = 14
    s_row = np.floor(yy * strips).astype(np.int32)
    s_f = (yy * strips) % 1.0
    s_tint = 0.82 + 0.30 * (((s_row * 29 + 5) % 17) / 16.0)
    w_grain = value_noise_2d(S, S, 96, 12, seed=21) * 0.7 + fbm_2d(S, 16, 3, seed=22) * 0.3
    w_rings = 0.5 + 0.5 * np.sin((yy * 70.0 + w_grain * 5.0 + s_row * 2.1) * math.pi)
    s_seam = np.clip(np.minimum(s_f, 1.0 - s_f) * 35.0, 0.0, 1.0)
    walnut = np.array([138.0, 88.0, 54.0], dtype=np.float32)
    w_albedo = walnut[None, None, :] * ((0.76 + 0.24 * w_rings) * s_tint)[:, :, None] * (0.65 + 0.35 * s_seam[:, :, None])
    w_height = 0.2 * w_rings + 0.8 * s_seam
    w_rough = np.clip(0.28 + 0.14 * (1.0 - w_rings) + 0.25 * (1.0 - s_seam), 0.18, 0.75)
    save_pbr_set("walnut_top", w_albedo, w_height, w_rough, metal, 0.75 + 0.25 * s_seam, normal_strength=3.0)

    # --- Ceramic Subway Tile Backsplash ---
    ty, tx = 10, 5
    t_row = np.floor(yy * ty).astype(np.int32)
    t_yf = (yy * ty) % 1.0
    t_xf = (xx * tx + 0.5 * (t_row % 2)) % 1.0
    grout_y = np.minimum(t_yf, 1.0 - t_yf)
    grout_x = np.minimum(t_xf, 1.0 - t_xf)
    bevel_y = np.clip((grout_y - 0.045) / 0.06, 0.0, 1.0)
    bevel_x = np.clip((grout_x - 0.025) / 0.04, 0.0, 1.0)
    tile_h = np.minimum(bevel_y, bevel_x)
    glaze_n = fbm_2d(S, 12, 3, seed=31)
    tile_col = np.array([244.0, 239.0, 230.0], dtype=np.float32) * (0.96 + 0.06 * glaze_n)[:, :, None]
    grout_col = np.array([186.0, 179.0, 169.0], dtype=np.float32)
    mask = np.clip(tile_h * 1.4, 0.0, 1.0)[:, :, None]
    t_albedo = tile_col * mask + grout_col[None, None, :] * (1.0 - mask)
    t_rough = 0.14 * tile_h + 0.85 * (1.0 - tile_h)
    save_pbr_set("subway_tile", t_albedo, tile_h + 0.04 * glaze_n, t_rough, metal, 0.65 + 0.35 * tile_h, normal_strength=5.5)

    # --- Warm Veined Marble Countertop ---
    m_n = fbm_2d(S, 6, 5, seed=41)
    m_n2 = fbm_2d(S, 12, 4, seed=42)
    vein = np.abs(np.sin((xx * 3.5 + yy * 2.2 + m_n * 2.8) * math.pi))
    vein = np.power(vein, 0.22)
    vein2 = np.power(np.abs(np.sin((xx * 6.0 - yy * 4.5 + m_n2 * 3.2) * math.pi)), 0.14)
    m_mix = np.clip(0.65 * vein + 0.35 * vein2, 0.0, 1.0)
    marble_light = np.array([242.0, 237.0, 229.0], dtype=np.float32)
    marble_vein = np.array([178.0, 169.0, 158.0], dtype=np.float32)
    m_albedo = marble_vein[None, None, :] * (1.0 - m_mix[:, :, None]) + marble_light[None, None, :] * m_mix[:, :, None]
    m_rough = np.clip(0.14 + 0.12 * (1.0 - m_mix) + 0.05 * m_n2, 0.10, 0.35)
    save_pbr_set("marble", m_albedo, 0.5 + 0.15 * m_mix, m_rough, metal, normal_strength=1.4)

    # --- Warm Cream Plaster Wall ---
    p_n = fbm_2d(S, 8, 5, seed=51)
    p_fine = fbm_2d(S, 32, 3, seed=52)
    p_albedo = np.array([242.0, 232.0, 217.0], dtype=np.float32)[None, None, :] * (0.94 + 0.09 * p_n)[:, :, None]
    p_rough = np.clip(0.76 + 0.14 * p_fine, 0.65, 0.95)
    save_pbr_set("plaster", p_albedo, 0.5 * p_n + 0.5 * p_fine, p_rough, metal, normal_strength=1.5)

    # --- Sage-Green Painted Cabinet Wood ---
    sg_n = value_noise_2d(S, S, 16, 128, seed=61) * 0.6 + fbm_2d(S, 16, 3, seed=62) * 0.4
    sg_albedo = np.array([124.0, 149.0, 134.0], dtype=np.float32)[None, None, :] * (0.93 + 0.12 * sg_n)[:, :, None]
    sg_rough = np.clip(0.38 + 0.12 * sg_n, 0.25, 0.60)
    save_pbr_set("sage_wood", sg_albedo, sg_n, sg_rough, metal, normal_strength=1.3)

    # --- Hammered Copper & Brushed Brass ---
    c_n = fbm_2d(S, 24, 4, seed=71)
    c_albedo = np.array([216.0, 122.0, 82.0], dtype=np.float32)[None, None, :] * (0.90 + 0.16 * c_n)[:, :, None]
    c_rough = np.clip(0.20 + 0.14 * c_n, 0.12, 0.42)
    save_pbr_set("copper", c_albedo, c_n, c_rough, np.full((S, S), 0.95, dtype=np.float32), normal_strength=2.2)

    b_n = value_noise_2d(S, S, 128, 16, seed=72)
    b_albedo = np.array([222.0, 178.0, 98.0], dtype=np.float32)[None, None, :] * (0.92 + 0.12 * b_n)[:, :, None]
    b_rough = np.clip(0.22 + 0.10 * b_n, 0.15, 0.38)
    save_pbr_set("brass", b_albedo, b_n, b_rough, np.full((S, S), 0.94, dtype=np.float32), normal_strength=1.2)

    # --- Cozy Woven Kitchen Rug ---
    weave = 0.5 + 0.5 * np.sin(xx * 260.0) * np.sin(yy * 260.0)
    r_n = fbm_2d(S, 16, 3, seed=81)
    border = (xx < 0.08) | (xx > 0.92) | (yy < 0.08) | (yy > 0.92)
    stripe = ((xx > 0.12) & (xx < 0.15)) | ((xx > 0.85) & (xx < 0.88)) | ((yy > 0.12) & (yy < 0.15)) | ((yy > 0.85) & (yy < 0.88))
    diamond = np.abs(((xx * 6.0) % 1.0) - 0.5) + np.abs(((yy * 6.0) % 1.0) - 0.5)
    dia_line = (diamond > 0.34) & (diamond < 0.42) & (~border)
    rug_col = np.full((S, S, 3), [232.0, 218.0, 198.0], dtype=np.float32)
    rug_col[dia_line] = [192.0, 108.0, 74.0]
    rug_col[stripe] = [122.0, 144.0, 128.0]
    rug_col[border] = [176.0, 94.0, 64.0]
    rug_col *= (0.86 + 0.18 * weave + 0.08 * r_n)[:, :, None]
    save_pbr_set("rug", rug_col, 0.65 * weave + 0.35 * r_n, np.full((S, S), 0.88, dtype=np.float32), metal, normal_strength=2.8)

    # --- Framed Warm Sunset Botanical Painting ---
    img = Image.new("RGB", (S, S), (242, 224, 194))
    draw = ImageDraw.Draw(img)
    sc = S / 512.0
    for y_i in range(S):
        t = y_i / float(S)
        r = int(244 - 55 * t)
        g = int(196 - 65 * t)
        b = int(146 - 40 * t)
        draw.line([(0, y_i), (S, y_i)], fill=(r, g, b))
    draw.ellipse([int(190*sc), int(90*sc), int(322*sc), int(222*sc)], fill=(255, 224, 152))
    # Rolling hills
    draw.polygon([(0, int(340*sc)), (int(140*sc), int(270*sc)), (int(310*sc), int(330*sc)), (S, int(260*sc)), (S, S), (0, S)], fill=(122, 142, 108))
    draw.polygon([(0, int(410*sc)), (int(200*sc), int(335*sc)), (int(410*sc), int(390*sc)), (S, int(355*sc)), (S, S), (0, S)], fill=(86, 108, 82))
    # Matte inner cream border
    draw.rectangle([0, 0, S - 1, S - 1], outline=(245, 238, 226), width=int(32*sc))
    p_arr = np.asarray(img, dtype=np.float32)
    canvas_h = 0.5 + 0.5 * np.sin(xx * 220.0) * np.sin(yy * 220.0)
    save_pbr_set("painting", p_arr, canvas_h, np.full((S, S), 0.72, dtype=np.float32), metal, normal_strength=1.0)


# ---------------------------------------------------------------------------
# 2. Procedural 6-face Atmospheric Skybox Cubemaps (Morning / Sunset / Night)
# ---------------------------------------------------------------------------
def render_skybox_preset(name, sun_dir, zenith, horizon, ground, sun_color, cloud_tint, stars=False):
    out_dir = os.path.join(SKY_DIR, name)
    os.makedirs(out_dir, exist_ok=True)
    N = 512
    sun_dir = np.array(sun_dir, dtype=np.float32)
    sun_dir /= np.linalg.norm(sun_dir)
    zenith = np.array(zenith, dtype=np.float32)
    horizon = np.array(horizon, dtype=np.float32)
    ground = np.array(ground, dtype=np.float32)
    sun_color = np.array(sun_color, dtype=np.float32)
    cloud_tint = np.array(cloud_tint, dtype=np.float32)

    u = np.linspace(-1.0, 1.0, N, dtype=np.float32)
    v = np.linspace(-1.0, 1.0, N, dtype=np.float32)
    uu, vv = np.meshgrid(u, v)

    # OpenGL cubemap face directions (image row 0 = top -> -v in standard OpenGL skybox)
    faces = {
        "px": (np.ones_like(uu), -vv, -uu),
        "nx": (-np.ones_like(uu), -vv, uu),
        "py": (uu, np.ones_like(uu), vv),
        "ny": (uu, -np.ones_like(uu), -vv),
        "pz": (uu, -vv, np.ones_like(uu)),
        "nz": (-uu, -vv, -np.ones_like(uu)),
    }

    rng = np.random.default_rng(1234)
    star_dirs = rng.normal(size=(450, 3)).astype(np.float32)
    star_dirs /= np.linalg.norm(star_dirs, axis=1, keepdims=True)
    star_dirs = star_dirs[star_dirs[:, 1] > 0.04]

    for fname, (dx, dy, dz) in faces.items():
        inv_l = 1.0 / np.sqrt(dx * dx + dy * dy + dz * dz)
        dx, dy, dz = dx * inv_l, dy * inv_l, dz * inv_l

        up = np.clip(dy, 0.0, 1.0)
        sky_t = np.power(up, 0.55)[:, :, None]
        col = horizon[None, None, :] * (1.0 - sky_t) + zenith[None, None, :] * sky_t

        below = np.clip(-dy * 4.0, 0.0, 1.0)[:, :, None]
        col = col * (1.0 - below) + ground[None, None, :] * below

        # Soft atmospheric clouds above horizon
        sky_mask = np.clip(dy * 5.0, 0.0, 1.0)
        cu = (dx / (np.abs(dy) + 0.28)) * 0.45
        cv = (dz / (np.abs(dy) + 0.28)) * 0.45
        c1 = 0.5 + 0.5 * np.sin(cu * 3.1 + np.cos(cv * 2.7)) * np.cos(cv * 3.4 - np.sin(cu * 2.1))
        c2 = 0.5 + 0.5 * np.sin(cu * 6.7 - cv * 5.3 + 1.3)
        clouds = np.clip((0.65 * c1 + 0.35 * c2 - 0.52) * 2.4, 0.0, 1.0) * sky_mask * (1.0 - 0.45 * up)
        col = col * (1.0 - 0.55 * clouds[:, :, None]) + cloud_tint[None, None, :] * (0.55 * clouds[:, :, None])

        # Sun / Moon glow & disk
        sdot = np.clip(dx * sun_dir[0] + dy * sun_dir[1] + dz * sun_dir[2], 0.0, 1.0)
        halo = np.power(sdot, 10.0) * 0.42 + np.power(sdot, 96.0) * 0.75
        disk = np.clip((sdot - 0.9982) / 0.0012, 0.0, 1.0) * 1.6
        col = col + sun_color[None, None, :] * (halo + disk)[:, :, None]

        # Stars for night sky
        if stars:
            pts = np.stack([dx, dy, dz], axis=-1)
            for sd in star_dirs:
                d = pts[:, :, 0] * sd[0] + pts[:, :, 1] * sd[1] + pts[:, :, 2] * sd[2]
                if d.max() > 0.9994:
                    st = np.clip((d - 0.9994) / 0.0005, 0.0, 1.0)
                    col += (st * 0.95)[:, :, None] * np.array([1.0, 0.97, 0.90])[None, None, :]

        # Subtle warm horizon mist band
        mist = np.exp(-np.abs(dy) * 9.0)[:, :, None]
        col = col + horizon[None, None, :] * 0.16 * mist

        save_rgb(np.clip(col, 0.0, 1.0) * 255.0, os.path.join(out_dir, f"{fname}.png"))


def generate_skyboxes():
    render_skybox_preset(
        "sunset",
        sun_dir=(-0.78, 0.34, -0.52),
        zenith=(0.20, 0.28, 0.52),
        horizon=(0.98, 0.62, 0.36),
        ground=(0.24, 0.18, 0.15),
        sun_color=(1.0, 0.78, 0.45),
        cloud_tint=(0.98, 0.76, 0.58),
        stars=False,
    )
    render_skybox_preset(
        "morning",
        sun_dir=(-0.72, 0.58, -0.38),
        zenith=(0.30, 0.58, 0.90),
        horizon=(0.94, 0.90, 0.82),
        ground=(0.40, 0.46, 0.36),
        sun_color=(1.0, 0.96, 0.84),
        cloud_tint=(0.98, 0.98, 0.99),
        stars=False,
    )
    render_skybox_preset(
        "night",
        sun_dir=(-0.65, 0.48, -0.58),
        zenith=(0.03, 0.05, 0.12),
        horizon=(0.09, 0.13, 0.24),
        ground=(0.04, 0.04, 0.06),
        sun_color=(0.76, 0.84, 1.0),
        cloud_tint=(0.14, 0.18, 0.30),
        stars=True,
    )


# ---------------------------------------------------------------------------
# 3. Clean OBJ/MTL Mesh Builder (loaded by Assimp at runtime)
# ---------------------------------------------------------------------------
class ObjBuilder:
    def __init__(self, name):
        self.name = name
        self.v = []
        self.vt = []
        self.vn = []
        self.groups = {}  # mat_name -> list of (v,vt,vn) triangles
        self.materials = {}

    def define_material(self, name, kd=(0.8, 0.8, 0.8), ke=(0.0, 0.0, 0.0),
                        rough=0.5, metal=0.0, tex_set=None):
        self.materials[name] = {
            "kd": kd, "ke": ke, "rough": rough, "metal": metal, "tex_set": tex_set
        }

    def _add_tri(self, mat, p0, p1, p2, uv0, uv1, uv2, n0, n1, n2):
        i0 = len(self.v) + 1
        self.v.extend([p0, p1, p2])
        t0 = len(self.vt) + 1
        self.vt.extend([uv0, uv1, uv2])
        k0 = len(self.vn) + 1
        self.vn.extend([n0, n1, n2])
        self.groups.setdefault(mat, []).append(((i0, t0, k0), (i0 + 1, t0 + 1, k0 + 1), (i0 + 2, t0 + 2, k0 + 2)))

    def add_box(self, mat, x0, y0, z0, x1, y1, z1, uv_scale=1.0):
        # 6 faces with outward CCW winding and world-scaled UVs
        sx, sy, sz = (x1 - x0) * uv_scale, (y1 - y0) * uv_scale, (z1 - z0) * uv_scale
        faces = [
            # +Z
            ((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), (0, 0, 1), (sx, sy)),
            # -Z
            ((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), (0, 0, -1), (sx, sy)),
            # +X
            ((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (1, 0, 0), (sz, sy)),
            # -X
            ((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), (-1, 0, 0), (sz, sy)),
            # +Y
            ((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0), (0, 1, 0), (sx, sz)),
            # -Y
            ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), (0, -1, 0), (sx, sz)),
        ]
        for a, b, c, d, n, (su, sv) in faces:
            self._add_tri(mat, a, b, c, (0, 0), (su, 0), (su, sv), n, n, n)
            self._add_tri(mat, a, c, d, (0, 0), (su, sv), (0, sv), n, n, n)

    def add_cylinder(self, mat, cx, y0, cz, r_bot, r_top, height, segs=24, cap_top=True, cap_bot=True):
        y1 = y0 + height
        for i in range(segs):
            a0 = 2.0 * math.pi * i / segs
            a1 = 2.0 * math.pi * (i + 1) / segs
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            p00 = (cx + r_bot * c0, y0, cz + r_bot * s0)
            p10 = (cx + r_bot * c1, y0, cz + r_bot * s1)
            p11 = (cx + r_top * c1, y1, cz + r_top * s1)
            p01 = (cx + r_top * c0, y1, cz + r_top * s0)
            slope = (r_bot - r_top) / max(height, 1e-4)
            n0 = (c0, slope, s0)
            n1 = (c1, slope, s1)
            l0 = math.sqrt(n0[0] ** 2 + n0[1] ** 2 + n0[2] ** 2)
            l1 = math.sqrt(n1[0] ** 2 + n1[1] ** 2 + n1[2] ** 2)
            n0 = (n0[0] / l0, n0[1] / l0, n0[2] / l0)
            n1 = (n1[0] / l1, n1[1] / l1, n1[2] / l1)
            u0, u1 = i / segs, (i + 1) / segs
            # Outward winding (counter-clockwise looking from outside)
            self._add_tri(mat, p00, p01, p11, (u0, 0), (u0, 1), (u1, 1), n0, n0, n1)
            self._add_tri(mat, p00, p11, p10, (u0, 0), (u1, 1), (u1, 0), n0, n1, n1)
            if cap_top and r_top > 1e-4:
                self._add_tri(mat, (cx, y1, cz), p11, p01, (0.5, 0.5), (0.5 + 0.5 * c1, 0.5 + 0.5 * s1),
                              (0.5 + 0.5 * c0, 0.5 + 0.5 * s0), (0, 1, 0), (0, 1, 0), (0, 1, 0))
            if cap_bot and r_bot > 1e-4:
                self._add_tri(mat, (cx, y0, cz), p00, p10, (0.5, 0.5), (0.5 + 0.5 * c0, 0.5 + 0.5 * s0),
                              (0.5 + 0.5 * c1, 0.5 + 0.5 * s1), (0, -1, 0), (0, -1, 0), (0, -1, 0))

    def add_sphere(self, mat, cx, cy, cz, rx, ry=None, rz=None, rings=12, segs=20):
        if ry is None:
            ry = rx
        if rz is None:
            rz = rx
        for i in range(rings):
            t0 = math.pi * i / rings
            t1 = math.pi * (i + 1) / rings
            for j in range(segs):
                p0 = 2.0 * math.pi * j / segs
                p1 = 2.0 * math.pi * (j + 1) / segs

                def pt(th, ph):
                    nx = math.sin(th) * math.cos(ph)
                    ny = math.cos(th)
                    nz = math.sin(th) * math.sin(ph)
                    return (cx + rx * nx, cy + ry * ny, cz + rz * nz), (nx, ny, nz), (ph / (2 * math.pi), th / math.pi)

                a, na, ua = pt(t0, p0)
                b, nb, ub = pt(t1, p0)
                c, nc, uc = pt(t1, p1)
                d, nd, ud = pt(t0, p1)
                if i > 0:
                    self._add_tri(mat, a, c, b, ua, uc, ub, na, nc, nb)
                if i < rings - 1:
                    self._add_tri(mat, a, d, c, ua, ud, uc, na, nd, nc)

    def add_lathe(self, mat, cx, y0, cz, profile, segs=24):
        """Revolves a 2D (radius, y) profile around Y axis."""
        for k in range(len(profile) - 1):
            r0, h0 = profile[k]
            r1, h1 = profile[k + 1]
            dr, dh = r1 - r0, h1 - h0
            nl = math.hypot(dh, -dr) + 1e-6
            nr, ny = dh / nl, -dr / nl
            v0, v1 = k / max(len(profile) - 1, 1), (k + 1) / max(len(profile) - 1, 1)
            for i in range(segs):
                a0 = 2.0 * math.pi * i / segs
                a1 = 2.0 * math.pi * (i + 1) / segs
                c0, s0 = math.cos(a0), math.sin(a0)
                c1, s1 = math.cos(a1), math.sin(a1)
                p00 = (cx + r0 * c0, y0 + h0, cz + r0 * s0)
                p10 = (cx + r0 * c1, y0 + h0, cz + r0 * s1)
                p11 = (cx + r1 * c1, y0 + h1, cz + r1 * s1)
                p01 = (cx + r1 * c0, y0 + h1, cz + r1 * s0)
                n0 = (c0 * nr, ny, s0 * nr)
                n1 = (c1 * nr, ny, s1 * nr)
                u0, u1 = i / segs, (i + 1) / segs
                if r0 > 1e-4 or r1 > 1e-4:
                    self._add_tri(mat, p00, p01, p11, (u0, v0), (u0, v1), (u1, v1), n0, n0, n1)
                    self._add_tri(mat, p00, p11, p10, (u0, v0), (u1, v1), (u1, v0), n0, n1, n1)

    def write(self, directory):
        mtl_name = f"{self.name}.mtl"
        obj_path = os.path.join(directory, f"{self.name}.obj")
        mtl_path = os.path.join(directory, mtl_name)
        with open(mtl_path, "w", encoding="utf-8") as mf:
            for mname, m in self.materials.items():
                kd = m["kd"]
                ke = m["ke"]
                mf.write(f"newmtl {mname}\n")
                mf.write(f"Kd {kd[0]:.4f} {kd[1]:.4f} {kd[2]:.4f}\n")
                mf.write(f"Ke {ke[0]:.4f} {ke[1]:.4f} {ke[2]:.4f}\n")
                mf.write(f"Pr {m['rough']:.4f}\n")
                mf.write(f"Pm {m['metal']:.4f}\n")
                mf.write(f"Ns {max(4.0, (1.0 - m['rough']) * 200.0):.2f}\n")
                if m["tex_set"]:
                    rel = f"../../textures/{m['tex_set']}"
                    mf.write(f"map_Kd {rel}_albedo.png\n")
                    mf.write(f"map_Bump {rel}_normal.png\n")
                    mf.write(f"map_Pr {rel}_orm.png\n")
                mf.write("\n")

        with open(obj_path, "w", encoding="utf-8") as of:
            of.write(f"mtllib {mtl_name}\n")
            for p in self.v:
                of.write(f"v {p[0]:.5f} {p[1]:.5f} {p[2]:.5f}\n")
            for t in self.vt:
                of.write(f"vt {t[0]:.5f} {t[1]:.5f}\n")
            for n in self.vn:
                of.write(f"vn {n[0]:.5f} {n[1]:.5f} {n[2]:.5f}\n")
            for mname, tris in self.groups.items():
                of.write(f"g {mname}\nusemtl {mname}\n")
                for a, b, c in tris:
                    of.write(f"f {a[0]}/{a[1]}/{a[2]} {b[0]}/{b[1]}/{b[2]} {c[0]}/{c[1]}/{c[2]}\n")


def build_cozy_kitchen_room():
    b = ObjBuilder("cozy_kitchen")

    # Materials
    b.define_material("oak_floor", kd=(1, 1, 1), rough=0.42, metal=0.0, tex_set="oak_floor")
    b.define_material("walnut_top", kd=(1, 1, 1), rough=0.34, metal=0.0, tex_set="walnut_top")
    b.define_material("subway_tile", kd=(1, 1, 1), rough=0.18, metal=0.0, tex_set="subway_tile")
    b.define_material("marble", kd=(1, 1, 1), rough=0.16, metal=0.0, tex_set="marble")
    b.define_material("plaster", kd=(1, 1, 1), rough=0.82, metal=0.0, tex_set="plaster")
    b.define_material("sage_wood", kd=(1, 1, 1), rough=0.40, metal=0.0, tex_set="sage_wood")
    b.define_material("copper", kd=(1, 1, 1), rough=0.22, metal=0.95, tex_set="copper")
    b.define_material("brass", kd=(1, 1, 1), rough=0.22, metal=0.94, tex_set="brass")
    b.define_material("rug", kd=(1, 1, 1), rough=0.90, metal=0.0, tex_set="rug")
    b.define_material("painting", kd=(1, 1, 1), rough=0.72, metal=0.0, tex_set="painting")

    b.define_material("cream_cabinet", kd=(0.92, 0.89, 0.83), rough=0.38, metal=0.0)
    b.define_material("cream_enamel", kd=(0.95, 0.92, 0.86), rough=0.20, metal=0.05)
    b.define_material("dark_steel", kd=(0.16, 0.17, 0.19), rough=0.32, metal=0.85)
    b.define_material("cast_iron", kd=(0.10, 0.10, 0.11), rough=0.62, metal=0.65)
    b.define_material("ceramic_white", kd=(0.96, 0.95, 0.92), rough=0.16, metal=0.0)
    b.define_material("ceramic_terracotta", kd=(0.76, 0.36, 0.24), rough=0.32, metal=0.0)
    b.define_material("ceramic_blue", kd=(0.42, 0.58, 0.68), rough=0.24, metal=0.0)
    b.define_material("bread_crust", kd=(0.74, 0.48, 0.22), rough=0.76, metal=0.0)
    b.define_material("leaf_green", kd=(0.24, 0.48, 0.22), rough=0.58, metal=0.0)
    b.define_material("soil", kd=(0.22, 0.15, 0.10), rough=0.92, metal=0.0)
    b.define_material("apple_red", kd=(0.78, 0.14, 0.12), rough=0.24, metal=0.0)
    b.define_material("orange_fruit", kd=(0.92, 0.48, 0.10), rough=0.42, metal=0.0)
    b.define_material("soup_gold", kd=(0.90, 0.64, 0.22), rough=0.18, metal=0.0)
    b.define_material("wax_cream", kd=(0.95, 0.90, 0.78), rough=0.45, metal=0.0)

    # Emissive materials (glow brightly under HDR + Bloom!)
    b.define_material("warm_bulb", kd=(1.0, 0.92, 0.72), ke=(4.2, 3.0, 1.5), rough=0.15, metal=0.0)
    b.define_material("led_strip", kd=(1.0, 0.90, 0.70), ke=(2.8, 2.0, 1.0), rough=0.2, metal=0.0)
    b.define_material("stove_glow", kd=(1.0, 0.45, 0.12), ke=(4.8, 1.7, 0.35), rough=0.2, metal=0.0)
    b.define_material("oven_glow", kd=(0.95, 0.52, 0.18), ke=(2.2, 1.0, 0.28), rough=0.12, metal=0.0)
    b.define_material("candle_flame", kd=(1.0, 0.80, 0.30), ke=(6.0, 3.4, 0.85), rough=0.1, metal=0.0)

    # =========================================================================
    # 1. FLOOR, BASEBOARDS, WALLS & SUNNY WINDOW WITH MULLIONS
    # =========================================================================
    # Oak floor slab (top at Y=0.0)
    b.add_box("oak_floor", -3.20, -0.18, -2.80, 3.20, 0.00, 2.80, uv_scale=0.55)
    # Trim plinth around diorama outer edge
    b.add_box("walnut_top", -3.24, -0.20, -2.84, 3.24, -0.02, -2.80, uv_scale=0.5)
    b.add_box("walnut_top", -3.24, -0.20, 2.80, 3.24, -0.02, 2.84, uv_scale=0.5)
    b.add_box("walnut_top", -3.24, -0.20, -2.80, -3.20, -0.02, 2.80, uv_scale=0.5)
    b.add_box("walnut_top", 3.20, -0.20, -2.80, 3.24, -0.02, 2.80, uv_scale=0.5)

    # Cozy woven rug on floor
    b.add_box("rug", -1.45, 0.000, -1.25, 1.75, 0.008, 2.15, uv_scale=0.31)

    # Back Wall (Z in [-2.98, -2.80], Y in [0.0, 3.15])
    b.add_box("plaster", -3.20, 0.00, -2.98, 3.20, 3.15, -2.80, uv_scale=0.45)
    # Subway tile backsplash along back wall
    b.add_box("subway_tile", -3.18, 0.88, -2.80, 2.34, 1.78, -2.785, uv_scale=0.85)
    # Baseboard along back wall
    b.add_box("cream_cabinet", -3.20, 0.00, -2.80, 3.20, 0.12, -2.77)

    # Left Wall (X in [-3.38, -3.20]) WITH LARGE WINDOW CUTOUT: Z in [-1.25, 1.15], Y in [1.05, 2.52]
    b.add_box("plaster", -3.38, 0.00, -2.98, -3.20, 3.15, -1.25, uv_scale=0.45)  # Back pier
    b.add_box("plaster", -3.38, 0.00, 1.15, -3.20, 3.15, 2.80, uv_scale=0.45)    # Front pier
    b.add_box("plaster", -3.38, 0.00, -1.25, -3.20, 1.05, 1.15, uv_scale=0.45)   # Under window
    b.add_box("plaster", -3.38, 2.52, -1.25, -3.20, 3.15, 1.15, uv_scale=0.45)   # Above window
    # Subway tile backsplash on left wall below window
    b.add_box("subway_tile", -3.20, 0.88, -2.78, -3.185, 1.06, 1.70, uv_scale=0.85)
    b.add_box("cream_cabinet", -3.20, 0.00, -2.80, -3.17, 0.12, 2.80)

    # Window Frame, Deep Oak Sill & 2x2 Mullions (casts gorgeous sunbeam grid!)
    b.add_box("walnut_top", -3.40, 1.02, -1.30, -3.08, 1.07, 1.20, uv_scale=0.8)   # Deep window sill
    b.add_box("walnut_top", -3.40, 2.50, -1.30, -3.16, 2.56, 1.20, uv_scale=0.8)   # Top lintel
    b.add_box("walnut_top", -3.40, 1.05, -1.30, -3.16, 2.52, -1.23, uv_scale=0.8)  # Left jamb
    b.add_box("walnut_top", -3.40, 1.05, 1.13, -3.16, 2.52, 1.20, uv_scale=0.8)    # Right jamb
    # Mullions (crossbars)
    b.add_box("walnut_top", -3.32, 1.05, -0.075, -3.24, 2.52, -0.025, uv_scale=1.0)
    b.add_box("walnut_top", -3.32, 1.76, -1.25, -3.24, 1.81, 1.15, uv_scale=1.0)

    # Ceiling cornice beams + Pendant support beam over island
    b.add_box("walnut_top", -3.38, 3.04, -2.98, 3.20, 3.18, -2.72, uv_scale=0.5)
    b.add_box("walnut_top", -3.38, 3.04, -2.72, -3.12, 3.18, 2.80, uv_scale=0.5)
    # Cross rafter holding the 3 hanging pendant lights at Z=0.85
    b.add_box("walnut_top", -3.18, 2.98, 0.77, 1.95, 3.14, 0.93, uv_scale=0.5)

    # =========================================================================
    # 2. L-SHAPED BASE CABINETS, MARBLE COUNTERTOP, SINK, STOVE & FRIDGE
    # =========================================================================
    # Back counter carcass (split left and right of stove at X in [-0.15, 0.65])
    b.add_box("sage_wood", -3.18, 0.06, -2.78, -0.15, 0.86, -2.02, uv_scale=0.7)
    b.add_box("sage_wood", 0.65, 0.06, -2.78, 2.30, 0.86, -2.02, uv_scale=0.7)
    # Toe kick recessed
    b.add_box("dark_steel", -3.18, 0.00, -2.78, 2.30, 0.06, -2.08)

    # Back cabinet shaker doors & brass handles
    for x0, x1 in [(-2.32, -1.62), (-1.58, -0.88), (-0.84, -0.18), (0.68, 1.46), (1.50, 2.26)]:
        b.add_box("sage_wood", x0, 0.10, -2.02, x1, 0.82, -1.99, uv_scale=1.0)
        b.add_box("cream_cabinet", x0 + 0.05, 0.16, -1.99, x1 - 0.05, 0.76, -1.98)
        cx = 0.5 * (x0 + x1)
        b.add_box("brass", cx - 0.06, 0.70, -1.98, cx + 0.06, 0.72, -1.945)

    # Back Marble Countertops (left and right of stove)
    b.add_box("marble", -3.18, 0.86, -2.78, -0.15, 0.905, -1.96, uv_scale=0.65)
    b.add_box("marble", 0.65, 0.86, -2.78, 2.32, 0.905, -1.96, uv_scale=0.65)

    # Left Window Counter (X in [-3.18, -2.38], Z in [-1.96, 1.65])
    b.add_box("sage_wood", -3.18, 0.06, -1.96, -2.42, 0.86, 1.62, uv_scale=0.7)
    b.add_box("dark_steel", -3.18, 0.00, -1.96, -2.48, 0.06, 1.60)
    for z0, z1 in [(-1.90, -1.10), (-1.06, -0.38), (-0.34, 0.34), (0.38, 1.00), (1.04, 1.58)]:
        b.add_box("sage_wood", -2.42, 0.10, z0, -2.39, 0.82, z1, uv_scale=1.0)
        b.add_box("cream_cabinet", -2.39, 0.16, z0 + 0.05, -2.38, 0.76, z1 - 0.05)
        cz = 0.5 * (z0 + z1)
        b.add_box("brass", -2.38, 0.70, cz - 0.055, -2.345, 0.72, cz + 0.055)

    # Left Marble Countertop with Farmhouse Sink Basin cutout at Z in [-0.42, 0.34]
    b.add_box("marble", -3.18, 0.86, -1.96, -2.35, 0.905, -0.42, uv_scale=0.65)
    b.add_box("marble", -3.18, 0.86, 0.34, -2.35, 0.905, 1.66, uv_scale=0.65)
    b.add_box("marble", -3.18, 0.86, -0.42, -3.02, 0.905, 0.34, uv_scale=0.65)  # behind sink
    # Farmhouse porcelain sink apron + basin walls
    b.add_box("ceramic_white", -3.02, 0.70, -0.42, -2.36, 0.73, 0.34)   # basin floor
    b.add_box("ceramic_white", -2.42, 0.68, -0.42, -2.34, 0.90, 0.34)   # front apron
    b.add_box("ceramic_white", -3.02, 0.70, -0.42, -2.36, 0.90, -0.37)  # back side
    b.add_box("ceramic_white", -3.02, 0.70, 0.29, -2.36, 0.90, 0.34)    # front side
    # Brushed brass gooseneck faucet
    b.add_cylinder("brass", -3.08, 0.905, -0.04, 0.022, 0.018, 0.26, segs=16)
    b.add_box("brass", -3.09, 1.15, -0.055, -2.86, 1.185, -0.025)
    b.add_cylinder("brass", -2.88, 1.07, -0.04, 0.015, 0.018, 0.09, segs=14)
    b.add_cylinder("brass", -3.08, 0.905, -0.15, 0.014, 0.014, 0.05, segs=12)
    b.add_cylinder("brass", -3.08, 0.905, 0.07, 0.014, 0.014, 0.05, segs=12)

    # =========================================================================
    # 3. STOVE, GLOWING OVEN, RANGE HOOD, COPPER SOUP POT & CAST-IRON SKILLET
    # =========================================================================
    b.add_box("dark_steel", -0.15, 0.00, -2.76, 0.65, 0.89, -1.98)
    b.add_box("cast_iron", -0.14, 0.89, -2.74, 0.64, 0.91, -2.00)
    # Glowing oven window + brass handle + control knobs
    b.add_box("cream_enamel", -0.12, 0.10, -1.98, 0.62, 0.72, -1.96)
    b.add_box("oven_glow", -0.02, 0.22, -1.96, 0.52, 0.58, -1.945)
    b.add_box("brass", 0.04, 0.64, -1.955, 0.46, 0.67, -1.915)
    for kx in (-0.04, 0.12, 0.28, 0.44, 0.56):
        b.add_cylinder("brass", kx, 0.78, -1.96, 0.024, 0.020, 0.03, segs=14)

    # 4 Stove Burners (front-left & back-right actively glowing!)
    burners = [(0.05, -2.22, True), (0.45, -2.22, False), (0.05, -2.54, False), (0.45, -2.54, True)]
    for bx, bz, lit in burners:
        b.add_cylinder("cast_iron", bx, 0.91, bz, 0.11, 0.11, 0.015, segs=20)
        if lit:
            b.add_cylinder("stove_glow", bx, 0.922, bz, 0.085, 0.080, 0.014, segs=20)

    # Hammered Copper Soup Pot on front-left glowing burner (X=0.05, Z=-2.22)
    b.add_lathe("copper", 0.05, 0.925, -2.22, [
        (0.00, 0.00), (0.11, 0.00), (0.125, 0.02), (0.128, 0.14), (0.136, 0.155), (0.122, 0.155), (0.115, 0.02)
    ], segs=28)
    b.add_cylinder("soup_gold", 0.05, 0.925, -2.22, 0.114, 0.114, 0.125, segs=24)
    # Brass side handles on pot
    b.add_box("brass", -0.115, 1.03, -2.235, -0.07, 1.055, -2.205)
    b.add_box("brass", 0.17, 1.03, -2.235, 0.215, 1.055, -2.205)

    # Cast-iron Skillet on back-right burner (X=0.45, Z=-2.54) — sits cleanly above burner glow
    b.add_lathe("cast_iron", 0.45, 0.940, -2.54, [
        (0.00, 0.00), (0.11, 0.00), (0.135, 0.045), (0.125, 0.048), (0.10, 0.012)
    ], segs=24)
    b.add_box("cast_iron", 0.435, 0.975, -2.42, 0.465, 0.995, -2.18)

    # Range Hood above stove
    b.add_box("cream_enamel", -0.18, 1.80, -2.78, 0.68, 1.98, -2.06)
    b.add_box("brass", -0.19, 1.79, -2.08, 0.69, 1.83, -2.04)  # brass trim band
    b.add_box("cream_enamel", 0.06, 1.98, -2.78, 0.44, 3.04, -2.38)  # chimney
    # Hood under-lights (emissive!)
    b.add_box("led_strip", -0.08, 1.79, -2.46, 0.58, 1.802, -2.36)

    # =========================================================================
    # 4. RETRO CREAM FRIDGE (X in [2.36, 3.12], Z in [-2.76, -1.96])
    # =========================================================================
    b.add_box("cream_enamel", 2.36, 0.02, -2.76, 3.12, 2.08, -1.98)
    b.add_box("cream_cabinet", 2.38, 0.06, -1.98, 3.10, 0.72, -1.94)  # lower freezer door
    b.add_box("cream_cabinet", 2.38, 0.76, -1.98, 3.10, 2.04, -1.94)  # upper fridge door
    b.add_box("brass", 2.43, 1.15, -1.94, 2.465, 1.56, -1.895)        # fridge handle
    b.add_box("brass", 2.43, 0.48, -1.94, 2.465, 0.66, -1.895)        # freezer handle
    # Little colorful fridge notes
    b.add_box("ceramic_terracotta", 2.74, 1.50, -1.94, 2.86, 1.62, -1.932)
    b.add_box("ceramic_blue", 2.88, 1.42, -1.94, 2.99, 1.53, -1.932)

    # =========================================================================
    # 5. UPPER WALL CABINETS, FLOATING SHELVES, DISHWARE & UNDER-CABINET LEDS
    # =========================================================================
    # Left upper cabinet on back wall
    b.add_box("sage_wood", -2.30, 1.72, -2.78, -0.58, 2.66, -2.34, uv_scale=0.8)
    for x0, x1 in [(-2.26, -1.46), (-1.42, -0.62)]:
        b.add_box("sage_wood", x0, 1.75, -2.34, x1, 2.63, -2.31, uv_scale=1.0)
        b.add_box("cream_cabinet", x0 + 0.05, 1.81, -2.31, x1 - 0.05, 2.57, -2.30)
    b.add_box("brass", -1.52, 1.84, -2.30, -1.49, 1.98, -2.265)
    b.add_box("brass", -1.39, 1.84, -2.30, -1.36, 1.98, -2.265)
    # Under-cabinet warm LED strip
    b.add_box("led_strip", -2.22, 1.705, -2.56, -0.66, 1.72, -2.48)

    # Right open walnut floating shelves (X in [0.95, 2.22])
    for sy in (1.66, 2.12):
        b.add_box("walnut_top", 0.96, sy, -2.78, 2.22, sy + 0.045, -2.42, uv_scale=0.9)
        b.add_box("brass", 1.12, sy - 0.10, -2.78, 1.15, sy, -2.54)
        b.add_box("brass", 2.04, sy - 0.10, -2.78, 2.07, sy, -2.54)
    b.add_box("led_strip", 1.04, 1.648, -2.62, 2.14, 1.66, -2.56)

    # Dishes & Mugs on lower shelf (Y=1.705)
    for k in range(4):
        b.add_cylinder("ceramic_white", 1.24, 1.705 + k * 0.022, -2.58, 0.11, 0.125, 0.018, segs=22)
    b.add_cylinder("ceramic_terracotta", 1.56, 1.705, -2.56, 0.045, 0.048, 0.10, segs=18)
    b.add_cylinder("ceramic_blue", 1.70, 1.705, -2.58, 0.045, 0.048, 0.10, segs=18)
    b.add_cylinder("ceramic_white", 1.84, 1.705, -2.55, 0.045, 0.048, 0.10, segs=18)
    # Spice jars on upper shelf (Y=2.165)
    for jx, jm in [(1.18, "copper"), (1.36, "ceramic_terracotta"), (1.54, "ceramic_blue")]:
        b.add_cylinder(jm, jx, 2.165, -2.58, 0.052, 0.052, 0.15, segs=18)
        b.add_cylinder("walnut_top", jx, 2.315, -2.58, 0.056, 0.056, 0.025, segs=18)
    # Trailing herb plant on upper right shelf
    b.add_cylinder("ceramic_terracotta", 1.98, 2.165, -2.58, 0.065, 0.085, 0.13, segs=18)
    b.add_cylinder("soil", 1.98, 2.28, -2.58, 0.075, 0.075, 0.018, segs=16)
    for ox, oy, oz, rad in [(0, 0.05, 0, 0.08), (-0.06, 0.03, 0.04, 0.065), (0.06, 0.04, 0.03, 0.065),
                            (0.02, 0.00, 0.09, 0.055), (-0.04, -0.05, 0.11, 0.05)]:
        b.add_sphere("leaf_green", 1.98 + ox, 2.32 + oy, -2.58 + oz, rad, rad * 0.8, rad)

    # Potted herb plant on Sunny Window Sill (X=-3.20, Y=1.07, Z=-0.78)
    b.add_cylinder("ceramic_terracotta", -3.20, 1.07, -0.78, 0.065, 0.082, 0.12, segs=18)
    b.add_cylinder("soil", -3.20, 1.18, -0.78, 0.072, 0.072, 0.015, segs=16)
    for ox, oy, oz, rad in [(0, 0.06, 0, 0.075), (0.05, 0.04, 0.04, 0.055), (-0.04, 0.05, -0.04, 0.06),
                            (0.03, 0.09, -0.02, 0.05)]:
        b.add_sphere("leaf_green", -3.20 + ox, 1.22 + oy, -0.78 + oz, rad)

    # Ceramic teapot on left counter corner (X=-2.74, Y=0.905, Z=-1.45)
    b.add_sphere("ceramic_blue", -2.74, 0.995, -1.45, 0.11, 0.09, 0.11, rings=12, segs=20)
    b.add_cylinder("ceramic_blue", -2.74, 1.07, -1.45, 0.045, 0.04, 0.025, segs=16)
    b.add_sphere("brass", -2.74, 1.11, -1.45, 0.02)
    b.add_box("ceramic_blue", -2.65, 0.99, -1.465, -2.57, 1.04, -1.435)

    # Framed Botanical Painting on left wall (front pier, Z in [1.45, 2.35], Y in [1.35, 2.25])
    b.add_box("walnut_top", -3.20, 1.35, 1.45, -3.155, 2.25, 2.35)
    # Front face of painting slightly proud of frame (standard OBJ V=0 bottom, V=1 top)
    p_x = -3.152
    b._add_tri("painting", (p_x, 1.40, 1.50), (p_x, 1.40, 2.30), (p_x, 2.20, 2.30),
               (0, 0), (1, 0), (1, 1), (1, 0, 0), (1, 0, 0), (1, 0, 0))
    b._add_tri("painting", (p_x, 1.40, 1.50), (p_x, 2.20, 2.30), (p_x, 2.20, 1.50),
               (0, 0), (1, 1), (0, 1), (1, 0, 0), (1, 0, 0), (1, 0, 0))

    # Wooden cutting board on left counter (Z=0.95, X=-2.72, top at Y=0.935)
    b.add_box("walnut_top", -2.96, 0.905, 0.68, -2.48, 0.935, 1.24, uv_scale=1.2)

    # =========================================================================
    # 6. CENTER KITCHEN ISLAND / DINING TABLE + PROPS + PENDANT LAMPS
    # =========================================================================
    # Island butcher-block top (X in [-0.75, 1.25], Z in [0.25, 1.35], top at Y=0.86)
    b.add_box("walnut_top", -0.78, 0.80, 0.22, 1.28, 0.86, 1.38, uv_scale=0.65)
    # Island legs & shaker lower body (leave overhang on +Z side for chairs!)
    b.add_box("cream_cabinet", -0.66, 0.14, 0.30, 1.16, 0.80, 0.98)
    for lx in (-0.70, 1.14):
        for lz in (0.28, 1.26):
            b.add_box("walnut_top", lx, 0.00, lz, lx + 0.07, 0.80, lz + 0.07)
    # Brass handles on island drawers (back side facing stove)
    for dx in (-0.30, 0.25, 0.80):
        b.add_box("sage_wood", dx - 0.24, 0.56, 0.285, dx + 0.24, 0.76, 0.30)
        b.add_box("brass", dx - 0.06, 0.65, 0.26, dx + 0.06, 0.67, 0.285)

    # --- Props on Island Top (Y = 0.86) ---
    # 1. Breadboard + Artisan Bread Loaf (X=-0.38, Z=0.78)
    b.add_box("oak_floor", -0.60, 0.86, 0.58, -0.14, 0.885, 0.98, uv_scale=1.2)
    b.add_sphere("bread_crust", -0.37, 0.945, 0.78, 0.16, 0.085, 0.105, rings=12, segs=22)

    # 2. Ceramic Fruit Bowl with Apples & Oranges (X=0.22, Z=0.58)
    b.add_lathe("ceramic_white", 0.22, 0.86, 0.58, [
        (0.00, 0.00), (0.09, 0.00), (0.17, 0.06), (0.19, 0.10), (0.175, 0.10), (0.15, 0.06), (0.08, 0.015), (0.00, 0.015)
    ], segs=24)
    b.add_sphere("apple_red", 0.16, 0.935, 0.55, 0.048, 0.045, 0.048)
    b.add_sphere("apple_red", 0.27, 0.935, 0.61, 0.046, 0.044, 0.046)
    b.add_sphere("orange_fruit", 0.22, 0.955, 0.52, 0.048)
    b.add_sphere("orange_fruit", 0.18, 0.94, 0.63, 0.045)
    b.add_sphere("apple_red", 0.24, 0.99, 0.58, 0.044)

    # 3. Cozy Glowing Pillar Candle in Brass Holder (X=0.35, Z=1.02)
    b.add_cylinder("brass", 0.35, 0.86, 1.02, 0.075, 0.065, 0.018, segs=20)
    b.add_cylinder("wax_cream", 0.35, 0.878, 1.02, 0.040, 0.038, 0.13, segs=20)
    b.add_sphere("candle_flame", 0.35, 1.032, 1.02, 0.013, 0.028, 0.013, rings=8, segs=12)

    # 4. Two Cozy Ceramic Coffee Mugs (X=-0.10, Z=1.12 and X=0.92, Z=1.06)
    for mx, mz, mm in [(-0.10, 1.12, "ceramic_terracotta"), (0.92, 1.06, "ceramic_blue")]:
        b.add_cylinder(mm, mx, 0.86, mz, 0.044, 0.048, 0.095, segs=18)
        b.add_box(mm, mx + 0.042, 0.885, mz - 0.01, mx + 0.072, 0.935, mz + 0.01)

    # 5. Small wooden plate ready for Avocado.glb (X=0.72, Z=0.66)
    b.add_cylinder("ceramic_white", 0.72, 0.86, 0.66, 0.11, 0.135, 0.018, segs=24)

    # =========================================================================
    # 7. THREE HANGING BRASS & WARM-GLASS PENDANT LAMPS OVER ISLAND
    # =========================================================================
    for lx in (-0.38, 0.25, 0.88):
        lz = 0.85
        # Ceiling canopy + cord from beam (Y=2.98 down to Y=2.34)
        b.add_cylinder("brass", lx, 2.94, lz, 0.06, 0.06, 0.04, segs=16)
        b.add_cylinder("dark_steel", lx, 2.34, lz, 0.008, 0.008, 0.60, segs=10)
        # Flared brass dome shade
        b.add_lathe("brass", lx, 2.18, lz, [
            (0.035, 0.18), (0.045, 0.14), (0.14, 0.06), (0.18, 0.00), (0.165, 0.00), (0.125, 0.055), (0.035, 0.13)
        ], segs=24)
        # Glowing warm filament bulb inside shade
        b.add_sphere("warm_bulb", lx, 2.195, lz, 0.048, 0.058, 0.048, rings=10, segs=16)

    # =========================================================================
    # 8. TWO COZY WOODEN BAR STOOLS ON RIGHT END / SIDE
    # =========================================================================
    for sx, sz in [(1.58, 0.65), (1.58, 1.12)]:
        b.add_cylinder("walnut_top", sx, 0.58, sz, 0.17, 0.175, 0.04, segs=20)
        for ox, oz in [(-0.11, -0.11), (0.11, -0.11), (-0.11, 0.11), (0.11, 0.11)]:
            b.add_cylinder("cream_cabinet", sx + ox, 0.00, sz + oz, 0.018, 0.022, 0.58, segs=10)
        b.add_box("brass", sx - 0.11, 0.20, sz - 0.11, sx + 0.11, 0.22, sz - 0.09)
        b.add_box("brass", sx - 0.11, 0.20, sz + 0.09, sx + 0.11, 0.22, sz + 0.11)

    b.write(MOD_DIR)
    print(f"Wrote {b.name}.obj: {len(b.v)} verts, {sum(len(t) for t in b.groups.values())} tris, {len(b.materials)} mats")


if __name__ == "__main__":
    print("Generating PBR textures...")
    generate_textures()
    print("Generating 3 skybox cubemaps...")
    generate_skyboxes()
    print("Generating Cozy Kitchen OBJ/MTL...")
    build_cozy_kitchen_room()
    print("All assets generated successfully.")
