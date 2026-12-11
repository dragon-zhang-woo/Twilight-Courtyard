"""Generate the textured PBR Twilight Courtyard (Gate 2) and markers glTF in Blender 4.5."""
from pathlib import Path
import math
from collections import defaultdict
from math import sin, cos, pi
import numpy as np
import bpy
import bmesh
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[1]
TEX_ROOT = ROOT / 'art_src/downloads/textures'
OUT = ROOT / 'code/resources/models/courtyard'
OUT.mkdir(exist_ok=True, parents=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
# Convert engine Y-up coordinates into Blender Z-up before exporting with +Y up.
to_blender = Matrix.Rotation(math.pi / 2, 4, 'X')


def marker(name, point, aim=None, yaw_deg=0.0):
    item = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(item)
    item.location = to_blender @ Vector(point)
    if aim:
        rot = (Vector(aim) - Vector(point)).to_track_quat('-Z', 'Y').to_matrix().to_4x4()
        item.rotation_euler = (to_blender @ rot @ to_blender.inverted()).to_euler()
    elif yaw_deg != 0.0:
        rot = Matrix.Rotation(math.radians(yaw_deg), 4, 'Y')
        item.rotation_euler = (to_blender @ rot @ to_blender.inverted()).to_euler()
    item.empty_display_size = 0.22
    item.select_set(True)


def export_glb(stem, image_fmt='JPEG', jpeg_quality=85):
    result = bpy.ops.export_scene.gltf(
        filepath=str(OUT / (stem + '.glb')),
        export_format='GLB',
        use_selection=True,
        export_yup=True,
        export_apply=True,
        export_tangents=True,
        export_extras=False,
        export_animations=False,
        export_cameras=False,
        export_image_format=image_fmt,
        export_jpeg_quality=jpeg_quality,
    )
    assert 'FINISHED' in result


# ---------------------------------------------------------------------------
# 1. Scene Markers (Cameras, Lamps, Embers, Fox Path/Stops, Props)
# ---------------------------------------------------------------------------
views = [
    ('1_entrance', (0.0, 2.45, -14.5), (0.0, 2.00, 2.0)),
    ('2_fountain', (-3.8, 1.65, -2.5), (0.0, 1.15, 2.0)),
    ('3_arcade',   (7.55, 1.58, -9.3), (6.4, 2.00, 6.0)),
    ('4_lamps',    (-4.7, 2.40, 8.7),  (1.0, 1.85, 0.0)),
    ('5_path',     (3.8, 0.90, 5.9),   (-1.0, 1.25, 1.0)),
]
for name, pos, target in views:
    marker('CAM_' + name, pos, target)

# 14 wall/column sconces: 10 along east & west colonnades + 2 foreground entrance + 2 north end arcade
sconce_coords = [
    ('W1', (-5.42, 2.42, -7.2),  90.0),
    ('W2', (-5.42, 2.42, -3.6),  90.0),
    ('W3', (-5.42, 2.42,  0.0),  90.0),
    ('W4', (-5.42, 2.42,  3.6),  90.0),
    ('W5', (-5.42, 2.42,  7.2),  90.0),
    ('E1', ( 5.42, 2.42, -7.2), -90.0),
    ('E2', ( 5.42, 2.42, -3.6), -90.0),
    ('E3', ( 5.42, 2.42,  0.0), -90.0),
    ('E4', ( 5.42, 2.42,  3.6), -90.0),
    ('E5', ( 5.42, 2.42,  7.2), -90.0),
    ('SW', (-2.42, 2.42, -11.35), 0.0),
    ('SE', ( 2.42, 2.42, -11.35), 0.0),
    ('NW', (-3.60, 2.42,  10.95), 180.0),
    ('NE', ( 3.60, 2.42,  10.95), 180.0),
]
for tag, pos, yaw in sconce_coords:
    marker(f'LIGHT_sconce_{tag}', pos, yaw_deg=yaw)
    marker(f'EMBER_sconce_{tag}', pos, yaw_deg=yaw)

# 2 warm architectural uplights rimming the central fountain (total = 16 dynamic lights)
marker('LIGHT_fountain_W', (-1.58, 0.85, 2.0))
marker('LIGHT_fountain_E', ( 1.58, 0.85, 2.0))

# Fox patrol ring around the central fountain
for i in range(12):
    t = i * math.pi / 6
    p = (3.05 * math.sin(t), 0.0, 2.0 + 3.05 * math.cos(t))
    marker(f'PATH_fox_{i:02}', p)
    if i in (1, 5, 9):
        marker(f'STOP_fox_{i:02}', p)

# Terracotta planter pots (foreground entrance, south wall niches, colonnade rhythm, north steps)
pot_spots = [
    (-2.35, 0.0, -11.05,  15.0),  # Foreground left (inside entrance arch)
    ( 2.35, 0.0, -11.05, -25.0),  # Foreground right (inside entrance arch)
    (-4.55, 0.0, -10.95,  40.0),  # South-west wall alcove
    ( 4.55, 0.0, -10.95, -35.0),  # South-east wall alcove
    (-5.10, 0.0,  -3.60,  75.0),  # West colonnade mid
    ( 5.10, 0.0,  -3.60, -80.0),  # East colonnade mid
    (-5.10, 0.0,   3.60,  20.0),  # West colonnade north
    ( 5.10, 0.0,   3.60, -15.0),  # East colonnade north
    (-2.65, 0.0,   9.65,  30.0),  # North steps left
    ( 2.65, 0.0,   9.65, -45.0),  # North steps right
]
for idx, (x, y, z, yaw) in enumerate(pot_spots, start=1):
    marker(f'PROP_pot_{idx:02}', (x, y, z), yaw_deg=yaw)
    # Seat potted fern right inside the clay rim (pot height = 0.52m, soil ~ 0.36m)
    marker(f'PROP_fern_pot_{idx:02}', (x, y + 0.36, z), yaw_deg=yaw + 47.0)

# Extra ground-level wild fern clumps tucking into mossy corners / benches
ground_ferns = [
    (-5.25, 0.0, -10.20,  10.0),
    ( 5.25, 0.0, -10.20, 165.0),
    (-4.75, 0.0,   9.90,  60.0),
    ( 4.75, 0.0,   9.90, 120.0),
]
for idx, (x, y, z, yaw) in enumerate(ground_ferns, start=1):
    marker(f'PROP_fern_gnd_{idx:02}', (x, y, z), yaw_deg=yaw)

export_glb('courtyard_markers')
bpy.ops.object.select_all(action='DESELECT')


# ---------------------------------------------------------------------------
# 2. Architectural Geometry Builder (Engine Metres, Y-Up -> Blender Z-Up)
# ---------------------------------------------------------------------------
parts = defaultdict(lambda: ([], []))


def solid(points, polys, mat):
    verts, faces = parts[mat]
    n = len(verts)
    verts.extend((x, -z, y) for x, y, z in points)
    faces.extend(tuple(n + i for i in f) for f in polys)


def prism(poly, depth, mat, across=False):
    n = len(poly)
    pts = [(u, y, d) if not across else (d, y, u) for d in depth for u, y in poly]
    fs = [tuple(range(n)), tuple(range(n, 2 * n))]
    fs += [(i, (i + 1) % n, (i + 1) % n + n, i + n) for i in range(n)]
    solid(pts, fs, mat)


def box(x, y, z, w, h, d, mat='ashlar'):
    prism([(x - w / 2, y - h / 2), (x + w / 2, y - h / 2),
           (x + w / 2, y + h / 2), (x - w / 2, y + h / 2)],
          (z - d / 2, z + d / 2), mat)


def lathe(x, z, profile, mat='trim', n=32):
    pts = [(x + r * cos(2 * pi * i / n), y, z + r * sin(2 * pi * i / n))
           for y, r in profile for i in range(n)]
    end = len(pts) - n
    fs = [tuple(range(n)), tuple(range(end, end + n))]
    for j in range(0, end, n):
        for i in range(n):
            a, b = j + i, j + (i + 1) % n
            fs.append((a, b, b + n, a + n))
    solid(pts, fs, mat)


def ring(x, z, ri, ro, y, h, mat='trim', n=48):
    pts = [(x + r * cos(2 * pi * i / n), v, z + r * sin(2 * pi * i / n))
           for r, v in [(ri, y), (ro, y), (ro, y + h), (ri, y + h)] for i in range(n)]
    fs = []
    for k in range(4):
        for i in range(n):
            j = (i + 1) % n
            a, b = k * n, ((k + 1) % 4) * n
            fs.append((a + i, a + j, b + j, b + i))
    solid(pts, fs, mat)


def arch(u, d, span, spring, rise, top, depth, across=False, band=0.21):
    def xy(angle, trim=0):
        return (u + (span / 2 + trim) * cos(angle), spring + (rise + trim) * sin(angle))
    half = depth / 2
    curve = [xy(pi * i / 32) for i in range(33)]
    for a, b in zip(curve, curve[1:]):
        prism([a, b, (b[0], top), (a[0], top)], (d - half, d + half), 'ashlar', across)
    for i in range(17):
        a, b = i * pi / 17 + 0.002, (i + 1) * pi / 17 - 0.002
        w = band * (1.36 if i == 8 else 1.0)
        outer = half + (0.115 if i == 8 else 0.066)
        prism([xy(a, -0.014), xy(b, -0.014), xy(b, w), xy(a, w)], (d - outer, d + outer), 'marble_white', across)


def fluted_shaft(x, z, y0, y1, r0, r1, mat='marble_white', flutes=16, segs_per_flute=3):
    """Build a sculpted fluted classical marble column shaft with crisp concave vertical channels."""
    n = flutes * segs_per_flute
    rings = []
    for k in range(5):
        t = k / 4.0
        y = y0 + (y1 - y0) * t
        # Subtle classical entasis swell
        r_base = r0 * (1.0 - t) + r1 * t + 0.007 * sin(t * pi)
        flute_amp = 0.011 * sin(t * pi) ** 0.45
        ring_pts = []
        for i in range(n):
            ang = 2.0 * pi * i / n
            # Concave flute trough between sharp arrises
            phase = (i % segs_per_flute) / segs_per_flute
            ch = sin(phase * pi)
            r = r_base - flute_amp * ch
            ring_pts.append((x + r * cos(ang), y, z + r * sin(ang)))
        rings.append(ring_pts)
    pts = [p for r in rings for p in r]
    fs = [tuple(range(n)), tuple(range(4 * n, 5 * n))]
    for j in range(0, 4 * n, n):
        for i in range(n):
            a, b = j + i, j + (i + 1) % n
            fs.append((a, b, b + n, a + n))
    solid(pts, fs, mat)


def column(x, z):
    box(x, 0.13, z, 0.90, 0.26, 0.90, 'marble_dark')
    box(x, 0.305, z, 0.80, 0.09, 0.80, 'marble_white')
    # Classical Attic molded base (lower torus, scotia, upper torus)
    lathe(x, z, [(0.35, 0.37), (0.42, 0.38), (0.47, 0.34), (0.52, 0.305),
                 (0.57, 0.315), (0.62, 0.295), (0.67, 0.262)], 'marble_white', 24)
    # 16-flute carved Carrara marble shaft
    fluted_shaft(x, z, 0.67, 3.00, 0.256, 0.218, 'marble_white', flutes=16, segs_per_flute=3)
    # Bronze astragal collar + molded marble echinus capital + dark marble abacus
    lathe(x, z, [(2.99, 0.236), (3.04, 0.242), (3.07, 0.228)], 'bronze', 24)
    lathe(x, z, [(3.06, 0.225), (3.12, 0.258), (3.19, 0.275), (3.30, 0.345), (3.39, 0.355)], 'marble_white', 24)
    box(x, 3.445, z, 0.76, 0.12, 0.76, 'marble_dark')
    box(x, 3.55, z, 0.88, 0.10, 0.88, 'marble_white')


# Continuous 2K PBR cobblestone courtyard floor (extends into outer south vestibule so no void shows)
box(0.0, -0.14, -2.5, 20.0, 0.28, 39.0, 'paver')

# Inlaid Polished Veined Marble Courtyard Medallion & Processional Walkway Slabs
# 1) Concentric marble compass-rose rings & radial marble flagstones around the central fountain (0, 2)
ring(0, 2, 1.79, 2.08, 0.002, 0.024, 'marble_dark', 64)
ring(0, 2, 2.08, 2.22, 0.002, 0.026, 'marble_white', 64)
ring(0, 2, 2.22, 2.26, 0.004, 0.026, 'bronze', 64)
ring(0, 2, 3.46, 3.50, 0.004, 0.026, 'bronze', 64)
ring(0, 2, 3.50, 3.74, 0.002, 0.024, 'marble_dark', 64)
ring(0, 2, 3.74, 3.92, 0.002, 0.022, 'marble_white', 64)
# 16 radial inlaid marble compass rays linking inner & outer fountain rings
for i in range(16):
    ang = 2.0 * pi * i / 16
    ca, sa = cos(ang), sin(ang)
    p0 = (2.25 * ca, 0.015, 2.0 + 2.25 * sa)
    p1 = (3.47 * ca, 0.015, 2.0 + 3.47 * sa)
    mat_ray = 'marble_white' if (i % 2 == 0) else 'marble_dark'
    # Build flat inlaid stone ray slab
    nx, nz = -sa * 0.12, ca * 0.12
    pts = [
        (p0[0] - nx, 0.002, p0[2] - nz), (p0[0] + nx, 0.002, p0[2] + nz),
        (p1[0] + nx * 1.45, 0.002, p1[2] + nz * 1.45), (p1[0] - nx * 1.45, 0.002, p1[2] - nz * 1.45),
        (p0[0] - nx, 0.022, p0[2] - nz), (p0[0] + nx, 0.022, p0[2] + nz),
        (p1[0] + nx * 1.45, 0.022, p1[2] + nz * 1.45), (p1[0] - nx * 1.45, 0.022, p1[2] - nz * 1.45),
    ]
    solid(pts, [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], mat_ray)

# 2) Central entrance-to-fountain & fountain-to-north inlaid veined marble promenade runners
for z_seg, d_seg in ((-6.80, 9.50), (7.80, 3.80)):
    box(0.0, 0.010, z_seg, 2.40, 0.020, d_seg, 'marble_white')
    for side in (-1, 1):
        box(side * 1.38, 0.011, z_seg, 0.34, 0.022, d_seg, 'marble_dark')
        box(side * 1.20, 0.012, z_seg, 0.04, 0.024, d_seg, 'bronze')
# Recessed dark-marble transverse joints & centered diamond medallions along south promenade
for z_tile in (-10.6, -9.2, -7.8, -6.4, -5.0, -3.6, -2.2):
    box(0.0, 0.014, z_tile, 2.38, 0.022, 0.068, 'marble_dark')
    # Centered inlaid dark marble diamond emblem between slabs (cleanly proud of white slab, zero Z-fighting)
    zm = z_tile + 0.70
    if zm < -2.1:
        r_d = 0.34
        pts_d = [
            (0.0, 0.008, zm - r_d), (r_d, 0.008, zm), (0.0, 0.008, zm + r_d), (-r_d, 0.008, zm),
            (0.0, 0.025, zm - r_d), (r_d, 0.025, zm), (0.0, 0.025, zm + r_d), (-r_d, 0.025, zm),
        ]
        solid(pts_d, [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], 'marble_dark')

# East & West 6-bay colonnades
for side in (-1, 1):
    x = side * 6.0
    box(7.67 * side, 0.005, 0.0, 3.35, 0.08, 24.0, 'border')
    box(5.77 * side, 0.015, 0.0, 0.24, 0.035, 24.0, 'trim')
    for i in range(7):
        z = (i - 3) * 3.6
        column(x, z)
        box(side * 9.18, 2.83, z, 0.50, 5.66, 0.65)
        box(side * 9.18, 0.32, z, 0.66, 0.64, 0.82, 'trim')
        box(side * 9.18, 3.5, z, 0.68, 0.2, 0.79, 'trim')
    for i in range(6):
        z = (i - 2.5) * 3.6
        arch(z, x, 3.6, 3.6, 1.2, 5.55, 0.48, True)
        # Open western sunset clerestory, recessed stone panels on the eastern wall
        arch(z, side * 9.18, 3.6, 3.6, 1.24, 5.65, 0.35, True)
        box(side * 9.18, 0.5, z, 0.38, 1.0, 3.6)
        box(side * 9.18, 1.045, z, 0.51, 0.09, 3.6, 'trim')
        if side > 0:
            box(9.38, 2.95, z, 0.22, 4.1, 3.6, 'border')
        box(side * 7.6, 5.5, z, 3.15, 0.2, 0.14, 'trim')
    for y, w, h, mat in [(5.34, 0.56, 0.11, 'trim'), (5.54, 0.69, 0.14, 'border'),
                         (5.73, 0.82, 0.24, 'trim'), (5.925, 0.97, 0.15, 'trim')]:
        box(x, y, 0.0, w, h, 22.1, mat)
    box(side * 7.62, 5.77, 0.0, 3.56, 0.34, 23.9)
    for i in range(13):
        z = (i - 6) * 1.8
        box(x, 6.24, z, 0.32, 0.53, 0.32, 'trim')
    box(x, 6.54, 0.0, 0.34, 0.11, 21.96, 'trim')
    box(x, 6.2, 0.0, 0.17, 0.42, 21.9, 'border')

# Southern entrance facade + interior decorative blind niches + outer vestibule enclosure (eliminates void!)
arch(0.0, -12.0, 3.0, 2.7, 1.5, 6.0, 0.64, band=0.31)
for side in (-1, 1):
    box(side * 5.5, 3.0, -12.0, 8.0, 6.0, 0.64)
    box(side * 1.82, 1.35, -12.0, 0.63, 2.7, 1.02, 'trim')
    box(side * 1.86, 2.61, -12.0, 0.82, 0.18, 1.21, 'border')
    box(side * 1.86, 0.28, -12.0, 0.77, 0.56, 1.16, 'border')
    box(side * 6.0, 2.88, -11.44, 0.5, 5.76, 1.16)
    box(side * 6.0, 2.88, 11.44, 0.5, 5.76, 1.16)
    # Interior south wall recessed blind arch + stone pilasters + bench (breaks up plain south wall in cam4!)
    for u in (3.05, 5.55):
        box(side * u, 2.65, -11.62, 0.38, 5.3, 0.34, 'trim')
        box(side * u, 0.30, -11.58, 0.52, 0.60, 0.44, 'border')
    box(side * 4.30, 2.25, -11.66, 2.10, 3.10, 0.14, 'inset')
    box(side * 4.30, 3.85, -11.58, 2.32, 0.16, 0.30, 'trim')
    box(side * 4.30, 0.65, -11.58, 2.32, 0.14, 0.32, 'trim')
    # Outer south vestibule side walls & pilasters (behind entrance arch, z = -12..-18.5)
    box(side * 4.2, 2.85, -15.3, 0.60, 5.7, 6.8, 'ashlar')
    box(side * 4.2, 5.80, -15.3, 0.82, 0.24, 7.0, 'trim')
    column(side * 3.1, -15.6)
    # Raised stone benches along north end wall
    for i in (3.35, 6.85):
        box(side * i, 0.29, 10.35, 2.5, 0.55, 0.65, 'ashlar')
        box(side * i, 0.60, 10.35, 2.7, 0.12, 0.79, 'trim')

# Outer south perimeter garden wall (blocks empty horizon through entrance arch in cam4/cam5)
box(0.0, 2.60, -18.8, 11.0, 5.2, 0.65, 'ashlar')
box(0.0, 5.30, -18.8, 11.4, 0.24, 0.86, 'trim')
arch(0.0, -18.55, 2.8, 2.2, 1.2, 5.2, 0.35, band=0.22)
box(0.0, 1.75, -18.42, 2.6, 3.5, 0.12, 'inset')
box(0.0, 5.9, -12.0, 19.0, 0.28, 1.04, 'trim')

# Northern end facade (tiered 5-bay arcade with bronze grilles & central steps)
box(0.0, 3.50, 12.23, 19.4, 7.0, 0.46, 'ashlar')
for u in (-7.2, -3.6, 0.0, 3.6, 7.2):
    arch(u, 11.55, 3.6, 3.6, 1.36, 5.65, 0.48)
    box(u, 1.7, 11.958, 2.52, 3.4, 0.1, 'border')
    box(u, 1.56, 11.882, 2.15, 3.12, 0.1, 'inset')
    for i in range(-3, 4):
        box(u + i * 0.26, 1.48, 11.801, 0.048, 2.96, 0.08, 'bronze')
    box(u, 3.13, 11.823, 2.3, 0.09, 0.18, 'trim')
for i in range(6):
    column(i * 3.6 - 9.0, 11.53)
box(0.0, 5.74, 11.7, 19.55, 0.22, 0.98, 'trim')
box(0.0, 6.31, 11.84, 19.4, 0.93, 0.55, 'border')
box(0.0, 6.93, 11.77, 19.65, 0.20, 0.84, 'trim')
for i in range(-10, 11):
    box(i * 0.91, 6.28, 11.49, 0.58, 0.56, 0.19, 'ashlar')
for j in range(3):
    box(0.0, 0.075 + j * 0.15, 10.7 + j * 0.27, 4.4 - j * 0.28, 0.15, 2.5 - j * 0.54, 'marble_white')

# Central carved veined-marble fountain at (0, 0, 2) with stepped marble plinth, fluted basin wall & sculpted tiers
lathe(0, 2, [(0.0, 1.78), (0.12, 1.78), (0.15, 1.61), (0.24, 1.61)], 'marble_dark', 64)
ring(0, 2, 1.32, 1.50, 0.24, 0.36, 'marble_white', 64)
ring(0, 2, 1.28, 1.58, 0.58, 0.10, 'marble_white', 64)
ring(0, 2, 1.51, 1.57, 0.65, 0.04, 'marble_dark', 64)
ring(0, 2, 1.49, 1.54, 0.30, 0.09, 'marble_dark', 64)
# 24 carved vertical marble basin pilasters + 8 bronze water-spout medallions around the outer fountain rim
for i in range(24):
    ang = 2.0 * pi * i / 24
    ca, sa = cos(ang), sin(ang)
    px, pz = 1.525 * ca, 2.0 + 1.525 * sa
    nx, nz = -sa * 0.045, ca * 0.045
    tx, tz = ca * 0.032, sa * 0.032
    pts_p = [
        (px - nx - tx, 0.24, pz - nz - tz), (px + nx - tx, 0.24, pz + nz - tz),
        (px + nx + tx, 0.24, pz + nz + tz), (px - nx + tx, 0.24, pz - nz + tz),
        (px - nx - tx, 0.59, pz - nz - tz), (px + nx - tx, 0.59, pz + nz - tz),
        (px + nx + tx, 0.59, pz + nz + tz), (px - nx + tx, 0.59, pz - nz + tz),
    ]
    solid(pts_p, [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], 'marble_white')
    if i % 3 == 0:
        box(1.56 * ca, 0.44, 2.0 + 1.56 * sa, 0.075, 0.095, 0.075, 'bronze')
lathe(0, 2, [(0.25, 1.33), (0.56, 1.33)], 'pool', 48)
lathe(0, 2, [(0.52, 0.50), (0.64, 0.50), (0.72, 0.35), (0.92, 0.23), (1.07, 0.26), (1.14, 0.43),
             (1.27, 0.80), (1.34, 0.89), (1.42, 0.89), (1.45, 0.81)], 'marble_white', 64)
lathe(0, 2, [(1.34, 0.90), (1.39, 0.91), (1.42, 0.90)], 'bronze', 48)
lathe(0, 2, [(1.45, 0.23), (1.52, 0.26), (1.59, 0.16), (1.86, 0.13), (1.93, 0.24),
             (2.06, 0.50), (2.12, 0.54), (2.18, 0.54), (2.21, 0.46)], 'marble_white', 48)
lathe(0, 2, [(2.21, 0.10), (2.28, 0.14), (2.39, 0.18), (2.52, 0.12), (2.58, 0.03)], 'bronze', 24)

# Wrought-iron sconce wall brackets aligned with LIGHT_sconce_* (Lantern_01 instances hang right under them!)
for tag, (lx, ly, lz), yaw in sconce_coords:
    if tag.startswith('W'):
        box(-5.68, ly + 0.36, lz, 0.58, 0.055, 0.065, 'bronze')  # Horizontal bracket arm into west column
        box(-5.92, ly + 0.24, lz, 0.07, 0.32, 0.12, 'bronze')    # Column backplate
        box(-5.42, ly + 0.32, lz, 0.04, 0.10, 0.04, 'bronze')    # Hook stem
    elif tag.startswith('E'):
        box( 5.68, ly + 0.36, lz, 0.58, 0.055, 0.065, 'bronze')
        box( 5.92, ly + 0.24, lz, 0.07, 0.32, 0.12, 'bronze')
        box( 5.42, ly + 0.32, lz, 0.04, 0.10, 0.04, 'bronze')
    elif tag.startswith('N'):
        # North arcade column brackets (columns sit at z = 11.53)
        box(lx, ly + 0.36, 11.24, 0.065, 0.055, 0.58, 'bronze')
        box(lx, ly + 0.24, 11.48, 0.12, 0.32, 0.07, 'bronze')
        box(lx, ly + 0.32, lz, 0.04, 0.10, 0.04, 'bronze')
    else:
        # South entrance wall brackets (mounted on z = -11.68 inner face)
        box(lx, ly + 0.36, -11.52, 0.065, 0.055, 0.42, 'bronze')
        box(lx, ly + 0.24, -11.68, 0.12, 0.32, 0.07, 'bronze')
        box(lx, ly + 0.32, lz, 0.04, 0.10, 0.04, 'bronze')


# ---------------------------------------------------------------------------
# 2b. Exquisite Open-Ribbed Stone & Bronze Courtyard Dome (Centered over Fountain Bay)
# ---------------------------------------------------------------------------
def beam_3d(p0, p1, width, height, mat='trim', up_hint=(0.0, 1.0, 0.0)):
    """Add an oriented rectangular structural prism from p0 to p1 in engine Y-up metres."""
    a = Vector(p0)
    b = Vector(p1)
    d = b - a
    if d.length < 1e-5:
        return
    fwd = d.normalized()
    up = Vector(up_hint)
    if abs(fwd.dot(up)) > 0.95:
        up = Vector((1.0, 0.0, 0.0))
    right = fwd.cross(up).normalized()
    real_up = right.cross(fwd).normalized()
    hw, hh = width * 0.5, height * 0.5
    c0 = [
        a - right * hw - real_up * hh,
        a + right * hw - real_up * hh,
        a + right * hw + real_up * hh,
        a - right * hw + real_up * hh,
    ]
    c1 = [p + d for p in c0]
    pts = [(p.x, p.y, p.z) for p in (c0 + c1)]
    faces = [
        (0, 3, 2, 1), (4, 5, 6, 7),
        (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7),
    ]
    solid(pts, faces, mat)


def build_courtyard_dome(cx=0.0, cz=1.80):
    """Sculpt an open-ribbed Renaissance stone & forged-bronze pavilion dome directly above the
    central courtyard bay (X in [-6, 6], Z in [-3.6, 7.2]), structurally borne by two monumental
    transverse stone arches + 4 corner pendentive ribs, keeping sunlight shafts & starry night sky visible!"""
    r_drum = 5.42
    y_spring = 5.88
    y_drum_base = 7.18
    y_drum_top = 8.12
    y_oculus = 11.45
    r_oculus = 2.10

    # 1) Two monumental transverse diaphragm stone arches at Z = -3.6 and Z = +7.2 (aligned with colonnade columns!)
    for z_arch in (-3.6, 7.2):
        # Projecting carved stone corbels on East/West colonnade walls
        for side in (-1, 1):
            box(side * 5.86, 5.74, z_arch, 0.62, 0.42, 0.66, 'trim')
            box(side * 5.95, 5.45, z_arch, 0.50, 0.28, 0.58, 'border')
        n_seg = 24
        arch_pts = []
        for i in range(n_seg + 1):
            t = i / n_seg
            ang = pi * t
            x = -6.0 * cos(ang)
            y = y_spring + (y_drum_base - y_spring + 0.14) * (sin(ang) ** 0.85)
            arch_pts.append((x, y, z_arch))
        for i in range(n_seg):
            p0, p1 = arch_pts[i], arch_pts[i + 1]
            # Primary stone arch rib + slightly wider decorative trim archivolt + bronze soffit inlay
            beam_3d(p0, p1, 0.48, 0.44, 'ashlar')
            beam_3d((p0[0], p0[1] - 0.18, p0[2]), (p1[0], p1[1] - 0.18, p1[2]), 0.56, 0.14, 'trim')
            beam_3d((p0[0], p0[1] + 0.19, p0[2]), (p1[0], p1[1] + 0.19, p1[2]), 0.56, 0.12, 'trim')
            # Vertical open spandrel colonnettes near springings transferring drum load cleanly
            if i in (2, 4, 6, n_seg - 6, n_seg - 4, n_seg - 2):
                xm = 0.5 * (p0[0] + p1[0])
                ym = 0.5 * (p0[1] + p1[1])
                if ym < y_drum_base - 0.10:
                    beam_3d((xm, ym, z_arch), (xm, y_drum_base + 0.04, z_arch), 0.18, 0.28, 'trim', up_hint=(1, 0, 0))
        # Sculpted central keystone at arch crown
        box(0.0, y_drum_base + 0.12, z_arch, 0.42, 0.62, 0.64, 'trim')

    # 2) East & West drum-support stone cornice piers + 4 diagonal pendentive ribs from colonnade corners to drum
    for side in (-1, 1):
        # Longitudinal cornice saddle beam tying Z = -3.6..+7.2 along X = ±6.0
        box(side * 5.82, y_drum_base - 0.34, cz, 0.68, 0.58, 11.2, 'ashlar')
        box(side * 5.75, y_drum_base - 0.02, cz, 0.84, 0.18, 11.4, 'trim')
        # Bridging stone corbel from X = ±6.0 wall to drum ring at X = ±5.42
        for dz_b in (-1.4, 0.0, 1.4):
            box(side * 5.58, y_drum_base + 0.10, cz + dz_b, 0.72, 0.36, 0.42, 'trim')
    for sx in (-1, 1):
        for sz in (-1, 1):
            p_corner = (sx * 5.85, y_spring + 0.15, cz + sz * 5.40)
            p_drum = (cx + sx * r_drum * 0.7071, y_drum_base + 0.06, cz + sz * r_drum * 0.7071)
            p_mid = (0.5 * (p_corner[0] + p_drum[0]), 0.5 * (p_corner[1] + p_drum[1]) + 0.28, 0.5 * (p_corner[2] + p_drum[2]))
            beam_3d(p_corner, p_mid, 0.42, 0.40, 'trim')
            beam_3d(p_mid, p_drum, 0.42, 0.40, 'trim')

    # 3) Carved Marble Clerestory Drum (Lower cornice, 16 open-arched pilasters, upper dentil cornice)
    ring(cx, cz, r_drum - 0.28, r_drum + 0.28, y_drum_base - 0.08, 0.20, 'marble_white', 64)
    ring(cx, cz, r_drum - 0.22, r_drum + 0.22, y_drum_base + 0.12, 0.16, 'marble_dark', 64)
    ring(cx, cz, r_drum - 0.22, r_drum + 0.22, y_drum_top - 0.12, 0.14, 'marble_dark', 64)
    ring(cx, cz, r_drum - 0.34, r_drum + 0.34, y_drum_top + 0.02, 0.22, 'marble_white', 64)

    n_ribs = 16
    for i in range(n_ribs):
        ang = 2.0 * pi * i / n_ribs
        ang_next = 2.0 * pi * (i + 1) / n_ribs
        px = cx + r_drum * cos(ang)
        pz = cz + r_drum * sin(ang)
        # Drum pilaster pier + base + capital
        beam_3d((px, y_drum_base + 0.22, pz), (px, y_drum_top - 0.08, pz), 0.32, 0.36, 'trim', up_hint=(cos(ang), 0, sin(ang)))
        # Delicate bronze clerestory mullion & arched window bar between adjacent drum pilasters
        ang_m = 0.5 * (ang + ang_next)
        mx = cx + r_drum * cos(ang_m)
        mz = cz + r_drum * sin(ang_m)
        beam_3d((mx, y_drum_base + 0.26, mz), (mx, y_drum_top - 0.10, mz), 0.045, 0.045, 'bronze', up_hint=(cos(ang_m), 0, sin(ang_m)))
        # Twin curved bronze clerestory archlets
        for sub_a, sub_b in ((ang + 0.04, ang_m), (ang_m, ang_next - 0.04)):
            pA = (cx + r_drum * cos(sub_a), y_drum_top - 0.30, cz + r_drum * sin(sub_a))
            pB = (cx + r_drum * cos(sub_b), y_drum_top - 0.30, cz + r_drum * sin(sub_b))
            mid_a = 0.5 * (sub_a + sub_b)
            pC = (cx + r_drum * cos(mid_a), y_drum_top - 0.10, cz + r_drum * sin(mid_a))
            beam_3d(pA, pC, 0.045, 0.050, 'bronze')
            beam_3d(pC, pB, 0.045, 0.050, 'bronze')

    # Rhythmic carved dentil blocks under upper drum cornice (32 modillions)
    for i in range(32):
        ang = 2.0 * pi * i / 32
        dx, dz = cx + (r_drum - 0.28) * cos(ang), cz + (r_drum - 0.28) * sin(ang)
        beam_3d((dx, y_drum_top - 0.08, dz), (dx, y_drum_top + 0.03, dz), 0.14, 0.16, 'trim', up_hint=(cos(ang), 0, sin(ang)))

    # 4) 16 Sweeping Pointed-Ogive Stone & Bronze Dome Ribs (Y = 8.24 -> 11.45, R = 5.42 -> 2.10)
    def dome_profile(t):
        r = r_oculus + (r_drum - r_oculus) * (cos(t * pi * 0.5) ** 0.88)
        y = (y_drum_top + 0.14) + (y_oculus - (y_drum_top + 0.14)) * (sin(t * pi * 0.5) ** 0.92)
        return r, y

    n_steps = 12
    for i in range(n_ribs):
        ang = 2.0 * pi * i / n_ribs
        ca, sa = cos(ang), sin(ang)
        rib_pts = []
        for s in range(n_steps + 1):
            r, y = dome_profile(s / n_steps)
            rib_pts.append((cx + r * ca, y, cz + r * sa))
        for s in range(n_steps):
            t_mid = (s + 0.5) / n_steps
            # Gracefully tapers from robust base rib to slender crown rib (carved Carrara marble!)
            w_stone = 0.24 - 0.08 * t_mid
            h_stone = 0.30 - 0.09 * t_mid
            beam_3d(rib_pts[s], rib_pts[s + 1], w_stone, h_stone, 'marble_white')
            # Outer bronze spine crest + inner bronze filigree molding along every rib!
            p0_in = (rib_pts[s][0] - 0.15 * ca, rib_pts[s][1] - 0.08, rib_pts[s][2] - 0.15 * sa)
            p1_in = (rib_pts[s + 1][0] - 0.15 * ca, rib_pts[s + 1][1] - 0.08, rib_pts[s + 1][2] - 0.15 * sa)
            beam_3d(p0_in, p1_in, 0.055, 0.055, 'bronze')

    # 5) 3 Concentric Molded Purlin Rings + Openwork Gothic Bronze Lancet Tracery Between Ribs
    ring_ts = (0.28, 0.58, 0.84)
    for idx_r, rt in enumerate(ring_ts):
        rr, ry = dome_profile(rt)
        thick = 0.14 - 0.025 * idx_r
        ring(cx, cz, rr - thick, rr + thick, ry - 0.07, 0.14, 'trim' if idx_r != 1 else 'border', 64)
        ring(cx, cz, rr - thick - 0.03, rr - thick + 0.03, ry - 0.04, 0.08, 'bronze', 64)

    # Pointed bronze Gothic tracery arches & diamond rosettes spanning between adjacent ribs (keeps >75% sky open!)
    for tier_t0, tier_t1 in ((0.04, 0.27), (0.29, 0.57), (0.59, 0.83)):
        r0, y0 = dome_profile(tier_t0)
        r1, y1 = dome_profile(tier_t1)
        rm, ym = dome_profile(0.5 * (tier_t0 + tier_t1))
        for i in range(n_ribs):
            a0 = 2.0 * pi * i / n_ribs
            a1 = 2.0 * pi * (i + 1) / n_ribs
            am = 0.5 * (a0 + a1)
            p_bl = (cx + r0 * cos(a0), y0, cz + r0 * sin(a0))
            p_br = (cx + r0 * cos(a1), y0, cz + r0 * sin(a1))
            p_top = (cx + r1 * cos(am), y1, cz + r1 * sin(am))
            p_ml = (cx + rm * cos(a0 + 0.26 * (a1 - a0)), ym, cz + rm * sin(a0 + 0.26 * (a1 - a0)))
            p_mr = (cx + rm * cos(a1 - 0.26 * (a1 - a0)), ym, cz + rm * sin(a1 - 0.26 * (a1 - a0)))
            # Pointed ogive bronze tracery arch
            beam_3d(p_bl, p_ml, 0.042, 0.048, 'bronze')
            beam_3d(p_ml, p_top, 0.042, 0.048, 'bronze')
            beam_3d(p_br, p_mr, 0.042, 0.048, 'bronze')
            beam_3d(p_mr, p_top, 0.042, 0.048, 'bronze')
            # Delicate bronze mullion diamond tie inside arch
            p_bm = (cx + r0 * cos(am), y0, cz + r0 * sin(am))
            beam_3d(p_bm, p_ml, 0.032, 0.036, 'bronze')
            beam_3d(p_bm, p_mr, 0.032, 0.036, 'bronze')

    # 6) Grand Central Oculus Compression Ring & Ornate Open Bronze Crown Lantern (Framing the Stars & Moon!)
    ring(cx, cz, r_oculus - 0.24, r_oculus + 0.26, y_oculus - 0.14, 0.24, 'trim', 64)
    ring(cx, cz, r_oculus - 0.18, r_oculus + 0.18, y_oculus + 0.10, 0.16, 'border', 64)
    ring(cx, cz, r_oculus - 0.26, r_oculus - 0.18, y_oculus - 0.06, 0.12, 'bronze', 64)

    # 8 delicate open bronze lantern crown ribs rising above the oculus to a soaring finial ring (keeps center open!)
    y_crown = y_oculus + 1.28
    r_crown = 0.42
    ring(cx, cz, r_crown - 0.06, r_crown + 0.06, y_crown - 0.05, 0.10, 'bronze', 32)
    for i in range(8):
        ang = 2.0 * pi * i / 8
        ca, sa = cos(ang), sin(ang)
        pts_c = []
        for s in range(7):
            u = s / 6.0
            rc = r_crown + (r_oculus - r_crown) * (cos(u * pi * 0.5) ** 0.75)
            yc = (y_oculus + 0.22) + (y_crown - (y_oculus + 0.22)) * (sin(u * pi * 0.5) ** 1.15)
            pts_c.append((cx + rc * ca, yc, cz + rc * sa))
        for s in range(6):
            beam_3d(pts_c[s], pts_c[s + 1], 0.055, 0.065, 'bronze')
    # Slender bronze celestial finial spire crowning the open lantern ring
    lathe(cx, cz, [(y_crown + 0.02, 0.12), (y_crown + 0.24, 0.08), (y_crown + 0.45, 0.14),
                   (y_crown + 0.62, 0.05), (y_crown + 1.05, 0.015)], 'bronze', 16)


build_courtyard_dome(cx=0.0, cz=1.80)


# ---------------------------------------------------------------------------
# 3. Poly Haven CC0 2K PBR Material Library (Diff + OpenGL Normal + ARM)
# ---------------------------------------------------------------------------
def get_gltf_ao_group():
    name = 'glTF Material Output'
    if name in bpy.data.node_groups:
        return bpy.data.node_groups[name]
    ng = bpy.data.node_groups.new(name, 'ShaderNodeTree')
    ng.interface.new_socket(name='Occlusion', in_out='INPUT', socket_type='NodeSocketFloat')
    return ng


img_cache = {}
def load_tex(path, non_color=False, max_size=1024):
    key = (str(path), non_color, max_size)
    if key in img_cache:
        return img_cache[key]
    img = bpy.data.images.load(str(path), check_existing=False)
    if max_size and (img.size[0] > max_size or img.size[1] > max_size):
        img.scale(max_size, max_size)
        img.pack()
    img.colorspace_settings.name = 'Non-Color' if non_color else 'sRGB'
    img_cache[key] = img
    return img


def make_pbr_stone_mat(mat_name, tex_id, tint=(1.0, 1.0, 1.0), normal_str=0.85, max_size=1024):
    tdir = TEX_ROOT / tex_id
    diff_path = tdir / f'{tex_id}_diff_2k.jpg'
    nor_path  = tdir / f'{tex_id}_nor_gl_2k.jpg'
    arm_path  = tdir / f'{tex_id}_arm_2k.jpg'

    mat = bpy.data.materials.new(mat_name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Metallic'].default_value = 0.0
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

    # Base Color (sRGB texture * stone tint)
    tex_diff = nt.nodes.new('ShaderNodeTexImage')
    tex_diff.image = load_tex(diff_path, non_color=False, max_size=max_size)
    if tint != (1.0, 1.0, 1.0):
        mix = nt.nodes.new('ShaderNodeMix')
        mix.data_type = 'RGBA'
        mix.blend_type = 'MULTIPLY'
        mix.inputs['Factor'].default_value = 1.0
        mix.inputs['B'].default_value = (*tint, 1.0)
        nt.links.new(tex_diff.outputs['Color'], mix.inputs['A'])
        nt.links.new(mix.outputs['Result'], bsdf.inputs['Base Color'])
    else:
        nt.links.new(tex_diff.outputs['Color'], bsdf.inputs['Base Color'])

    # ARM (R=AO -> glTF Occlusion, G=Roughness -> Roughness; Metallic stays 0.0 for stone!)
    tex_arm = nt.nodes.new('ShaderNodeTexImage')
    tex_arm.image = load_tex(arm_path, non_color=True, max_size=max_size)
    sep = nt.nodes.new('ShaderNodeSeparateColor')
    nt.links.new(tex_arm.outputs['Color'], sep.inputs['Color'])
    nt.links.new(sep.outputs['Green'], bsdf.inputs['Roughness'])
    ao_node = nt.nodes.new('ShaderNodeGroup')
    ao_node.node_tree = get_gltf_ao_group()
    nt.links.new(sep.outputs['Red'], ao_node.inputs['Occlusion'])

    # OpenGL Normal map
    tex_nor = nt.nodes.new('ShaderNodeTexImage')
    tex_nor.image = load_tex(nor_path, non_color=True, max_size=max_size)
    nmap = nt.nodes.new('ShaderNodeNormalMap')
    nmap.inputs['Strength'].default_value = normal_str
    nt.links.new(tex_nor.outputs['Color'], nmap.inputs['Color'])
    nt.links.new(nmap.outputs['Normal'], bsdf.inputs['Normal'])
    return mat


def make_bronze_mat():
    mat = bpy.data.materials.new('bronze')
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (0.14, 0.115, 0.095, 1.0)
    bsdf.inputs['Metallic'].default_value = 0.85
    bsdf.inputs['Roughness'].default_value = 0.36
    return mat


def make_pool_mat():
    mat = bpy.data.materials.new('pool')
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (0.045, 0.105, 0.135, 1.0)
    bsdf.inputs['Metallic'].default_value = 0.05
    bsdf.inputs['Roughness'].default_value = 0.08
    return mat


def make_procedural_marble_mat(mat_name, light=True, size=1024, seed=42):
    """Synthesize a crisp seamless carved veined marble ashlar PBR set (BaseColor, Tangent Normal, ARM).
    Features multi-octave domain-warped mineral veining, subtle per-slab color variation, beveled
    masonry joints with deep AO, and polished marble faces (roughness ~0.18..0.28) vs matte grout."""
    rng = np.random.default_rng(seed)
    g = 32
    lut = rng.random((g, g), dtype=np.float32)

    def noise2d(x, y, freq):
        px = (x * freq) % g
        py = (y * freq) % g
        x0 = np.floor(px).astype(np.int32); y0 = np.floor(py).astype(np.int32)
        fx = px - x0; fy = py - y0
        fx = fx * fx * (3.0 - 2.0 * fx); fy = fy * fy * (3.0 - 2.0 * fy)
        x1 = (x0 + 1) % g; y1 = (y0 + 1) % g
        c00 = lut[y0, x0]; c10 = lut[y0, x1]; c01 = lut[y1, x0]; c11 = lut[y1, x1]
        return (c00 * (1 - fx) + c10 * fx) * (1 - fy) + (c01 * (1 - fx) + c11 * fx) * fy

    def fbm2d(x, y, f0=3.0, octs=5):
        v = np.zeros_like(x, dtype=np.float32)
        a, f, s = 0.5, f0, 0.0
        for k in range(octs):
            v += a * noise2d(x + k * 3.17, y + k * 7.41, f)
            s += a; a *= 0.52; f *= 2.0
        return v / s

    t = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    uu, vv = np.meshgrid(t, t)

    # Staggered dressed marble ashlar blocks (4 courses x 2 wide slabs)
    rows, cols = 4, 2
    row_id = np.floor(vv * rows).astype(np.int32)
    u_shift = (uu * cols + (row_id % 2) * 0.5) % cols
    col_id = np.floor(u_shift).astype(np.int32)
    bu = u_shift - col_id
    bv = (vv * rows) - row_id

    # Deterministic per-block veining offset & slight quarry tone shift
    blk_hash = ((row_id * 37 + col_id * 91 + seed) % 97) / 97.0
    u_blk = (uu + blk_hash * 0.37) % 1.0
    v_blk = (vv + blk_hash * 0.61) % 1.0

    # Domain-warped organic Carrara / Calacatta marble veins
    w1 = fbm2d(u_blk, v_blk, f0=4.0, octs=5)
    w2 = fbm2d(u_blk + w1 * 0.25, v_blk - w1 * 0.22, f0=8.0, octs=4)
    vein_primary = np.abs(np.sin((u_blk * 3.0 + v_blk * 2.0 + w1 * 2.6 + w2 * 0.9) * math.pi))
    vein_primary = np.power(1.0 - vein_primary, 7.5)
    vein_fine = np.abs(np.sin((u_blk * 5.0 - v_blk * 4.0 + w2 * 3.4) * math.pi))
    vein_fine = np.power(1.0 - vein_fine, 12.0)
    mineral_cloud = fbm2d(u_blk + 2.3, v_blk + 5.1, f0=6.0, octs=4)

    # Crisp beveled ashlar stone block edges + chiseled mortar crevices
    du = np.minimum(bu, 1.0 - bu) * (rows / cols)
    dv = np.minimum(bv, 1.0 - bv)
    edge_d = np.minimum(du, dv)
    grout_w = 0.014
    bevel_w = 0.048
    bevel_h = np.clip((edge_d - grout_w) / (bevel_w - grout_w), 0.0, 1.0)
    bevel_h = bevel_h * bevel_h * (3.0 - 2.0 * bevel_h)
    is_grout = 1.0 - np.clip((edge_d - grout_w * 0.6) / (grout_w * 0.7), 0.0, 1.0)

    # Height field for crisp tangent-space normal map (beveled stone slabs + subtle crystal grain + vein relief)
    micro_grain = fbm2d(uu, vv, f0=32.0, octs=3)
    height = bevel_h * 0.82 + (micro_grain - 0.5) * 0.045 - vein_primary * 0.032 - vein_fine * 0.020
    dh_dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 4.2
    dh_dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 4.2
    # OpenGL tangent normal (+Y up -> flip dy sign because row 0 is top of image)
    nx = -dh_dx; ny = dh_dy; nz = np.ones_like(nx)
    nlen = np.sqrt(nx * nx + ny * ny + nz * nz)
    nor_rgb = np.stack([(nx / nlen) * 0.5 + 0.5, (ny / nlen) * 0.5 + 0.5, (nz / nlen) * 0.5 + 0.5], axis=-1)

    if light:
        # Warm Italian Calacatta / Carrara ivory marble with slate-grey & subtle honey-gold veins
        base_col = np.array([0.86, 0.83, 0.78], dtype=np.float32) * (0.93 + 0.12 * blk_hash[..., None])
        cloud_col = np.array([0.74, 0.71, 0.67], dtype=np.float32)
        vein_col  = np.array([0.44, 0.43, 0.45], dtype=np.float32)
        gold_col  = np.array([0.66, 0.54, 0.36], dtype=np.float32)
        grout_col = np.array([0.36, 0.33, 0.29], dtype=np.float32)
        col = base_col * (1.0 - 0.22 * mineral_cloud[..., None]) + cloud_col * (0.22 * mineral_cloud[..., None])
        col = col * (1.0 - 0.62 * vein_primary[..., None]) + vein_col * (0.62 * vein_primary[..., None])
        col = col * (1.0 - 0.45 * vein_fine[..., None]) + gold_col * (0.45 * vein_fine[..., None])
        col = col * (1.0 - is_grout[..., None]) + grout_col * is_grout[..., None]
        rough = np.clip(0.30 + 0.10 * mineral_cloud + 0.14 * vein_primary + 0.50 * is_grout, 0.25, 0.90)
    else:
        # Polished Nero Marquina / Dark Emperador marble with warm ivory-gold calcite veining
        base_col = np.array([0.20, 0.19, 0.20], dtype=np.float32) * (0.88 + 0.22 * blk_hash[..., None])
        cloud_col = np.array([0.28, 0.25, 0.23], dtype=np.float32)
        vein_col  = np.array([0.82, 0.76, 0.64], dtype=np.float32)
        gold_col  = np.array([0.76, 0.58, 0.34], dtype=np.float32)
        grout_col = np.array([0.11, 0.10, 0.095], dtype=np.float32)
        col = base_col * (1.0 - 0.28 * mineral_cloud[..., None]) + cloud_col * (0.28 * mineral_cloud[..., None])
        col = col * (1.0 - 0.62 * vein_primary[..., None]) + vein_col * (0.62 * vein_primary[..., None])
        col = col * (1.0 - 0.48 * vein_fine[..., None]) + gold_col * (0.48 * vein_fine[..., None])
        col = col * (1.0 - is_grout[..., None]) + grout_col * is_grout[..., None]
        rough = np.clip(0.26 + 0.10 * mineral_cloud + 0.12 * vein_primary + 0.56 * is_grout, 0.22, 0.90)

    ao = np.clip(0.45 + 0.55 * bevel_h - 0.10 * is_grout, 0.32, 1.0)
    arm_rgb = np.stack([ao, rough, np.zeros_like(ao)], axis=-1)

    marble_dir = ROOT / 'art_src/marble_tex'
    marble_dir.mkdir(parents=True, exist_ok=True)

    def make_bpy_img(name, arr_rgb, non_color=False):
        img = bpy.data.images.new(name, width=size, height=size, alpha=False)
        img.colorspace_settings.name = 'Non-Color' if non_color else 'sRGB'
        rgba = np.ones((size, size, 4), dtype=np.float32)
        rgba[:, :, :3] = np.clip(arr_rgb[::-1, :, :], 0.0, 1.0)
        img.pixels.foreach_set(rgba.ravel())
        img.update()
        img.filepath_raw = str(marble_dir / f'{name}.png')
        img.file_format = 'PNG'
        img.save()
        img.pack()
        return img

    img_d = make_bpy_img(f'{mat_name}_diff', col, non_color=False)
    img_n = make_bpy_img(f'{mat_name}_nor',  nor_rgb, non_color=True)
    img_a = make_bpy_img(f'{mat_name}_arm',  arm_rgb, non_color=True)

    mat = bpy.data.materials.new(mat_name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Metallic'].default_value = 0.0
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

    td = nt.nodes.new('ShaderNodeTexImage'); td.image = img_d
    nt.links.new(td.outputs['Color'], bsdf.inputs['Base Color'])

    ta = nt.nodes.new('ShaderNodeTexImage'); ta.image = img_a
    sep = nt.nodes.new('ShaderNodeSeparateColor')
    nt.links.new(ta.outputs['Color'], sep.inputs['Color'])
    nt.links.new(sep.outputs['Green'], bsdf.inputs['Roughness'])
    ao_node = nt.nodes.new('ShaderNodeGroup'); ao_node.node_tree = get_gltf_ao_group()
    nt.links.new(sep.outputs['Red'], ao_node.inputs['Occlusion'])

    tn = nt.nodes.new('ShaderNodeTexImage'); tn.image = img_n
    nmap = nt.nodes.new('ShaderNodeNormalMap'); nmap.inputs['Strength'].default_value = 0.92
    nt.links.new(tn.outputs['Color'], nmap.inputs['Color'])
    nt.links.new(nmap.outputs['Normal'], bsdf.inputs['Normal'])
    return mat


materials = {
    'paver':        make_pbr_stone_mat('paver',  'cobblestone_floor_001', tint=(0.94, 0.91, 0.88), normal_str=0.95, max_size=1536),
    'ashlar':       make_pbr_stone_mat('ashlar', 'medieval_blocks_03',    tint=(0.96, 0.91, 0.84), normal_str=0.92, max_size=1536),
    'trim':         make_pbr_stone_mat('trim',   'stone_wall',            tint=(1.00, 0.96, 0.90), normal_str=0.78, max_size=1024),
    'border':       make_pbr_stone_mat('border', 'castle_wall_slates',    tint=(0.78, 0.76, 0.74), normal_str=0.86, max_size=1024),
    'inset':        make_pbr_stone_mat('inset',  'castle_wall_slates',    tint=(0.45, 0.43, 0.42), normal_str=0.75, max_size=512),
    'marble_white': make_procedural_marble_mat('marble_white', light=True,  size=1024, seed=101),
    'marble_dark':  make_procedural_marble_mat('marble_dark',  light=False, size=1024, seed=202),
    'bronze':       make_bronze_mat(),
    'pool':         make_pool_mat(),
}

# Physical UV tile size (in metres per repeat) per material
tile_meters = {
    'paver': 2.0, 'ashlar': 2.3, 'trim': 1.85, 'border': 2.2,
    'inset': 2.4, 'marble_white': 1.6, 'marble_dark': 1.6,
    'bronze': 1.0, 'pool': 2.0,
}


def apply_box_uvs(bm, scale_m):
    uv_layer = bm.loops.layers.uv.verify()
    inv = 1.0 / scale_m
    for f in bm.faces:
        nx, ny, nz = abs(f.normal.x), abs(f.normal.y), abs(f.normal.z)
        for loop in f.loops:
            co = loop.vert.co
            # Blender Z-up: X=engine X, Y=-engine Z, Z=engine Y
            if nz >= nx and nz >= ny:
                u, v = co.x * inv, co.y * inv
            elif nx >= ny and nx >= nz:
                u, v = co.y * inv, co.z * inv
            else:
                u, v = co.x * inv, co.z * inv
            loop[uv_layer].uv = (u, v)


for name, (verts, faces) in parts.items():
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    apply_box_uvs(bm, tile_meters[name])
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    mesh.materials.append(materials[name])
    if name in ('trim', 'border', 'marble_white', 'marble_dark', 'bronze'):
        bevel = obj.modifiers.new('Edge highlights', 'BEVEL')
        bevel.width = 0.008 if name in ('marble_white', 'marble_dark') else (0.012 if name != 'bronze' else 0.003)
        bevel.segments = 2
        bevel.limit_method = 'ANGLE'
        bevel.angle_limit = 0.65
        bevel.harden_normals = True
    # Triangulate after bevel so glTF exporter computes clean MikkTSpace tangents on every mesh (incl. n-gon caps)
    obj.modifiers.new('Triangulate', 'TRIANGULATE')
    obj.select_set(True)

export_glb('courtyard_static', image_fmt='JPEG', jpeg_quality=84)
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / 'art_src/courtyard.blend'))
print("[Courtyard] Exported textured PBR courtyard_static.glb + courtyard_markers.glb + courtyard.blend")
