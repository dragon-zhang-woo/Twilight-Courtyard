"""Generate an ultra-crisp 2048x2048/face astrophotography starry night cubemap
(deep midnight sky gradient, tilted seamless 3D Milky Way with dark dust lanes & subtle nebula,
~20,000 sub-pixel pinpoint stars with realistic blackbody colors, and moon aligned to night sunDir).
Outputs to code/resources/skybox/night/{px,nx,py,ny,pz,nz}.png."""
from pathlib import Path
import math
import numpy as np
import bpy

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT / 'code/resources/skybox/night'
OUT_DIR.mkdir(parents=True, exist_ok=True)

FACE_SIZE = 2048
RNG = np.random.default_rng(20261211)

# ---------------------------------------------------------------------------
# 1. 3D Seamless Value Noise / FBM on the Unit Sphere (Zero Cubemap Seams!)
# ---------------------------------------------------------------------------
GRID = 32
NOISE_LUT = RNG.random((GRID, GRID, GRID), dtype=np.float32)


def sample_noise3d(x, y, z, freq):
    px = (x * freq) % GRID
    py = (y * freq) % GRID
    pz = (z * freq) % GRID
    x0 = np.floor(px).astype(np.int32)
    y0 = np.floor(py).astype(np.int32)
    z0 = np.floor(pz).astype(np.int32)
    fx = px - x0; fy = py - y0; fz = pz - z0
    fx = fx * fx * (3.0 - 2.0 * fx)
    fy = fy * fy * (3.0 - 2.0 * fy)
    fz = fz * fz * (3.0 - 2.0 * fz)
    x1 = (x0 + 1) % GRID; y1 = (y0 + 1) % GRID; z1 = (z0 + 1) % GRID

    c000 = NOISE_LUT[x0, y0, z0]; c100 = NOISE_LUT[x1, y0, z0]
    c010 = NOISE_LUT[x0, y1, z0]; c110 = NOISE_LUT[x1, y1, z0]
    c001 = NOISE_LUT[x0, y0, z1]; c101 = NOISE_LUT[x1, y0, z1]
    c011 = NOISE_LUT[x0, y1, z1]; c111 = NOISE_LUT[x1, y1, z1]

    c00 = c000 * (1 - fx) + c100 * fx
    c10 = c010 * (1 - fx) + c110 * fx
    c01 = c001 * (1 - fx) + c101 * fx
    c11 = c011 * (1 - fx) + c111 * fx
    c0 = c00 * (1 - fy) + c10 * fy
    c1 = c01 * (1 - fy) + c11 * fy
    return c0 * (1 - fz) + c1 * fz


def fbm3d(x, y, z, base_freq=2.8, octaves=5):
    val = np.zeros_like(x, dtype=np.float32)
    amp = 0.5
    freq = base_freq
    norm = 0.0
    for _ in range(octaves):
        val += amp * sample_noise3d(x + 7.13, y + 13.71, z + 3.91, freq)
        norm += amp
        amp *= 0.52
        freq *= 2.07
    return val / norm


# Galactic plane basis: sweeps diagonally across zenith AND low enough on both N/S skies to shine behind the dome & walls!
GAL_N = np.array([0.74, 0.44, -0.51], dtype=np.float32)
GAL_N /= np.linalg.norm(GAL_N)
GAL_U = np.cross(np.array([0.0, 1.0, 0.0], dtype=np.float32), GAL_N)
GAL_U /= np.linalg.norm(GAL_U)
GAL_V = np.cross(GAL_N, GAL_U)

# Moon aligned cleanly with Courtyard Night moonlight sunDir = normalize(-0.22, 0.78, 0.53)
MOON_DIR = np.array([-0.22, 0.78, 0.53], dtype=np.float32)
MOON_DIR /= np.linalg.norm(MOON_DIR)
MOON_U = np.cross(np.array([0.0, 1.0, 0.0], dtype=np.float32), MOON_DIR)
MOON_U /= np.linalg.norm(MOON_U)
MOON_V = np.cross(MOON_DIR, MOON_U)


# ---------------------------------------------------------------------------
# 2. Generate 20,000+ 3D Unit-Sphere Stars with Realistic Spectral Colors
# ---------------------------------------------------------------------------
def sample_star_colors(n):
    """Realistic blackbody stellar palette: O/B ice-blue, A/F crisp white, G warm cream, K/M amber."""
    palette = np.array([
        [0.64, 0.80, 1.00],  # B blue-white
        [0.82, 0.90, 1.00],  # A crisp blue-white
        [1.00, 0.99, 0.97],  # F pure white
        [1.00, 0.93, 0.80],  # G soft warm gold
        [1.00, 0.80, 0.58],  # K warm amber
        [1.00, 0.65, 0.44],  # M pale ruby-orange
    ], dtype=np.float32)
    probs = [0.16, 0.28, 0.26, 0.16, 0.10, 0.04]
    idx = RNG.choice(len(palette), size=n, p=probs)
    jitter = RNG.uniform(0.92, 1.08, size=(n, 3)).astype(np.float32)
    return np.clip(palette[idx] * jitter, 0.0, 1.2)


def random_unit_dirs(n):
    z = RNG.uniform(-0.15, 1.0, size=n).astype(np.float32)  # Focus on upper hemisphere + horizon
    phi = RNG.uniform(0.0, 2.0 * math.pi, size=n).astype(np.float32)
    r = np.sqrt(np.maximum(1.0 - z * z, 0.0))
    return np.stack([r * np.cos(phi), z, r * np.sin(phi)], axis=-1)


def milky_way_dirs(n):
    lon = RNG.uniform(0.0, 2.0 * math.pi, size=n).astype(np.float32)
    lat = RNG.normal(0.0, 0.155, size=n).astype(np.float32)
    cl = np.cos(lat)
    dirs = (np.cos(lon) * cl)[:, None] * GAL_U + (np.sin(lon) * cl)[:, None] * GAL_V + np.sin(lat)[:, None] * GAL_N
    dirs /= np.linalg.norm(dirs, axis=-1, keepdims=True)
    return dirs


# Build 4 realistic magnitude tiers (all pinpoint sharp!)
n_faint = 11000
n_mw    = 9000
n_med   = 2600
n_bright = 360
n_hero   = 48

dirs_all = np.concatenate([
    random_unit_dirs(n_faint),
    milky_way_dirs(n_mw),
    random_unit_dirs(n_med),
    random_unit_dirs(n_bright),
    random_unit_dirs(n_hero),
], axis=0)

n_tot = len(dirs_all)
cols_all = sample_star_colors(n_tot)

# Brightness (linear HDR) and Moffat core alpha in pixels (at 2048x2048 — crisp pinpoint diamond stars, zero blocky squares!)
b_faint  = RNG.uniform(0.08, 0.34, size=n_faint).astype(np.float32)
b_mw     = RNG.uniform(0.08, 0.38, size=n_mw).astype(np.float32)
b_med    = RNG.uniform(0.45, 1.30, size=n_med).astype(np.float32)
b_bright = RNG.uniform(1.60, 3.20, size=n_bright).astype(np.float32)
b_hero   = RNG.uniform(3.40, 5.80, size=n_hero).astype(np.float32)
bright_all = np.concatenate([b_faint, b_mw, b_med, b_bright, b_hero])

s_faint  = RNG.uniform(0.42, 0.62, size=n_faint).astype(np.float32)
s_mw     = RNG.uniform(0.40, 0.58, size=n_mw).astype(np.float32)
s_med    = RNG.uniform(0.55, 0.78, size=n_med).astype(np.float32)
s_bright = RNG.uniform(0.75, 1.00, size=n_bright).astype(np.float32)
s_hero   = RNG.uniform(0.95, 1.22, size=n_hero).astype(np.float32)
sigma_all = np.concatenate([s_faint, s_mw, s_med, s_bright, s_hero])

is_hero_all = np.zeros(n_tot, dtype=bool)
is_hero_all[n_tot - n_hero:] = True


def project_to_face(face, d):
    """Return (u, v) in [-1, 1] and mask of stars landing near this OpenGL cubemap face."""
    x, y, z = d[:, 0], d[:, 1], d[:, 2]
    margin = 1.03  # Slight overlap across face seams so bright star halos stay seamless
    if face == 'px':
        m = x > 0.25; u = -z / np.maximum(x, 1e-5); v = -y / np.maximum(x, 1e-5)
    elif face == 'nx':
        m = x < -0.25; u = z / np.maximum(-x, 1e-5); v = -y / np.maximum(-x, 1e-5)
    elif face == 'py':
        m = y > 0.25; u = x / np.maximum(y, 1e-5); v = z / np.maximum(y, 1e-5)
    elif face == 'ny':
        m = y < -0.25; u = x / np.maximum(-y, 1e-5); v = -z / np.maximum(-y, 1e-5)
    elif face == 'pz':
        m = z > 0.25; u = x / np.maximum(z, 1e-5); v = -y / np.maximum(z, 1e-5)
    else:  # 'nz'
        m = z < -0.25; u = -x / np.maximum(-z, 1e-5); v = -y / np.maximum(-z, 1e-5)
    m = m & (np.abs(u) <= margin) & (np.abs(v) <= margin)
    return u[m], v[m], np.where(m)[0]


# ---------------------------------------------------------------------------
# 3. Render & Save All 6 Faces at 2048x2048
# ---------------------------------------------------------------------------
u1 = (np.arange(FACE_SIZE, dtype=np.float32) + 0.5) / FACE_SIZE * 2.0 - 1.0
v1 = (np.arange(FACE_SIZE, dtype=np.float32) + 0.5) / FACE_SIZE * 2.0 - 1.0
uu, vv = np.meshgrid(u1, v1)
ones = np.ones_like(uu)

face_dirs = {
    'px': ( ones, -vv, -uu),
    'nx': (-ones, -vv,  uu),
    'py': ( uu,  ones,  vv),
    'ny': ( uu, -ones, -vv),
    'pz': ( uu, -vv,  ones),
    'nz': (-uu, -vv, -ones),
}

for fname, (dx, dy, dz) in face_dirs.items():
    inv_len = 1.0 / np.sqrt(dx * dx + dy * dy + dz * dz)
    dx = dx * inv_len; dy = dy * inv_len; dz = dz * inv_len

    # 3a. Deep realistic midnight sky gradient + subtle horizon airglow
    elev = np.clip(dy, 0.0, 1.0)
    zenith_col  = np.array([0.0022, 0.0048, 0.0155], dtype=np.float32)
    mid_col     = np.array([0.0065, 0.0145, 0.0420], dtype=np.float32)
    horizon_col = np.array([0.0180, 0.0320, 0.0720], dtype=np.float32)
    t_low = np.power(1.0 - elev, 3.6)[..., None]
    t_mid = np.power(1.0 - elev, 1.35)[..., None]
    img = zenith_col * (1.0 - t_mid) + mid_col * (t_mid - t_low * 0.65) + horizon_col * (t_low * 0.65)

    # Below horizon gently darkens
    below = np.clip(-dy * 4.0, 0.0, 1.0)[..., None]
    img = img * (1.0 - 0.72 * below)

    # 3b. Seamless 3D Milky Way band with dark interstellar dust lanes & delicate nebula glow
    gal_lat = dx * GAL_N[0] + dy * GAL_N[1] + dz * GAL_N[2]
    gal_lon = np.arctan2(dx * GAL_V[0] + dy * GAL_V[1] + dz * GAL_V[2],
                         dx * GAL_U[0] + dy * GAL_U[1] + dz * GAL_U[2])
    band_wide = np.exp(-(gal_lat / 0.24) ** 2)
    band_core = np.exp(-(gal_lat / 0.11) ** 2)
    horizon_fade = np.clip((dy + 0.04) / 0.24, 0.0, 1.0)

    n_cloud = fbm3d(dx, dy, dz, base_freq=2.6, octaves=5)
    n_dust  = fbm3d(dx + 4.2, dy - 2.7, dz + 8.1, base_freq=4.4, octaves=4)
    n_neb   = fbm3d(dx - 6.1, dy + 3.3, dz - 1.9, base_freq=3.4, octaves=4)

    # Dark dust rift carving realistically down the Milky Way centerline
    rift_mask = np.exp(-(gal_lat / 0.068) ** 2) * np.clip((n_dust - 0.42) * 2.8, 0.0, 1.0)
    dust_atten = 1.0 - 0.78 * rift_mask

    mw_intensity = (band_wide * np.clip(n_cloud - 0.20, 0.0, 1.0) * 0.135
                    + band_core * np.clip(n_cloud - 0.30, 0.0, 1.0) * 0.175) * dust_atten * horizon_fade

    # Rich realistic astrophotography Milky Way palette (silver-sapphire star clouds + warm golden galactic dust + subtle violet-teal nebula)
    core_warm = (0.5 + 0.5 * np.cos(gal_lon - 0.6)) * band_core
    neb_patch = band_wide * np.clip(n_neb - 0.52, 0.0, 1.0) * 0.135 * dust_atten * horizon_fade

    mw_col = (
        mw_intensity[..., None] * np.array([0.46, 0.65, 1.05], dtype=np.float32)
        + (mw_intensity * core_warm * 0.52)[..., None] * np.array([1.00, 0.74, 0.44], dtype=np.float32)
        + neb_patch[..., None] * np.array([0.46, 0.32, 0.85], dtype=np.float32)
    )
    img += mw_col

    # 3c. Luminous Crisp Moon + Soft Atmospheric Halo (aligned with Courtyard night moonlight!)
    dot_m = dx * MOON_DIR[0] + dy * MOON_DIR[1] + dz * MOON_DIR[2]
    ang_m = np.arccos(np.clip(dot_m, -1.0, 1.0))
    moon_r = math.radians(1.55)
    # Soft multi-scale silver-blue atmospheric moon corona
    halo = (0.14 * np.exp(-ang_m / 0.055) + 0.042 * np.exp(-ang_m / 0.22)) * horizon_fade
    img += halo[..., None] * np.array([0.55, 0.72, 1.00], dtype=np.float32)

    if np.any(ang_m < moon_r * 1.35):
        disk_mask = np.clip((moon_r - ang_m) / (moon_r * 0.055), 0.0, 1.0)
        # Local tangent coordinates on lunar disc for realistic dark basaltic maria + gibbous limb shading
        mx = (dx * MOON_U[0] + dy * MOON_U[1] + dz * MOON_U[2]) / moon_r
        my = (dx * MOON_V[0] + dy * MOON_V[1] + dz * MOON_V[2]) / moon_r
        mz = np.sqrt(np.clip(1.0 - mx * mx - my * my, 0.0, 1.0))
        maria = fbm3d(mx * 0.45 + 1.2, my * 0.45 - 0.8, mz * 0.45, base_freq=3.8, octaves=4)
        albedo = 0.62 + 0.38 * np.clip((maria - 0.32) * 2.2, 0.0, 1.0)
        # Waxing gibbous illumination (gentle crescent terminator for sculptural realism)
        sun_l = np.clip(mx * 0.55 + my * 0.25 + mz * 0.80, 0.0, 1.0)
        phase_lit = 0.06 + 0.94 * np.power(sun_l, 0.55)
        moon_rgb = (albedo * phase_lit * 3.8)[..., None] * np.array([0.92, 0.95, 1.00], dtype=np.float32)
        img = img * (1.0 - disk_mask[..., None]) + moon_rgb * disk_mask[..., None]

    # 3d. Splat 20,000+ Razor-Sharp Sub-Pixel Pinpoint Stars!
    su, sv, idxs = project_to_face(fname, dirs_all)
    px_f = (su * 0.5 + 0.5) * FACE_SIZE - 0.5
    py_f = (sv * 0.5 + 0.5) * FACE_SIZE - 0.5

    for k in range(len(idxs)):
        idx = idxs[k]
        # Atmospheric horizon extinction near dy <= 0
        sy_dir = dirs_all[idx, 1]
        if sy_dir < -0.02:
            continue
        ext = min(1.0, max(0.0, (sy_dir + 0.02) / 0.16))
        cx, cy = float(px_f[k]), float(py_f[k])
        sig = float(sigma_all[idx])
        br = float(bright_all[idx]) * ext
        col = cols_all[idx]
        hero = bool(is_hero_all[idx])

        rad = int(math.ceil(sig * (5.5 if hero else (4.0 if br > 1.5 else 3.0))))
        x0 = max(0, int(math.floor(cx)) - rad)
        x1 = min(FACE_SIZE, int(math.floor(cx)) + rad + 2)
        y0 = max(0, int(math.floor(cy)) - rad)
        y1 = min(FACE_SIZE, int(math.floor(cy)) + rad + 2)
        if x0 >= x1 or y0 >= y1:
            continue

        gx = np.arange(x0, x1, dtype=np.float32) - cx
        gy = np.arange(y0, y1, dtype=np.float32) - cy
        d2 = gy[:, None] ** 2 + gx[None, :] ** 2
        # Telescope Moffat PSF: sharp sub-pixel core + silky circular wings (eliminates boxy white plateaus!)
        psf = np.power(1.0 + d2 / (sig * sig * 1.15), -2.45)
        if br > 1.5:
            psf = psf + 0.10 * np.exp(-0.5 * d2 / ((sig * 2.6) ** 2))
        if hero:
            # Fine 4-point diffraction needles
            spike = 0.26 * np.exp(-np.abs(gy[:, None]) / 0.55 - np.abs(gx[None, :]) / 5.5) \
                  + 0.26 * np.exp(-np.abs(gx[None, :]) / 0.55 - np.abs(gy[:, None]) / 5.5)
            psf = psf + spike
        img[y0:y1, x0:x1] += (psf * br)[..., None] * col

    # 3e. Filmic soft-shoulder rolloff -> sRGB PNG (preserves bright white star cores + colorful halos!)
    # Mild ACES-like shoulder so bright star cores stay luminous while subtle nebula stays rich
    mapped = img / (1.0 + 0.55 * img)
    srgb = np.power(np.clip(mapped, 0.0, 1.0), 1.0 / 2.2)

    out_img = bpy.data.images.new(f'sky_{fname}', width=FACE_SIZE, height=FACE_SIZE, alpha=False)
    rgba = np.ones((FACE_SIZE, FACE_SIZE, 4), dtype=np.float32)
    rgba[:, :, :3] = srgb[::-1, :, :]
    out_img.pixels.foreach_set(rgba.ravel())
    out_img.filepath_raw = str(OUT_DIR / f'{fname}.png')
    out_img.file_format = 'PNG'
    out_img.save()
    bpy.data.images.remove(out_img)
    print(f"[NightSky] Saved 2048x2048 {fname}.png ({len(idxs)} stars)")
