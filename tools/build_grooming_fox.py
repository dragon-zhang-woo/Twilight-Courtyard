"""Build an anatomically sculpted, refined seated Red Fox (fox_groom.glb) in Blender 4.5
with graceful canine seated posture, clean symmetry with both front paws planted in rest pose,
plush smooth sweeping bushy tail (zero spiky artifacts), hollow sculpted ears fused into skull,
recessed glossy amber fox eyes, wet nose, fine whiskers, Cycles-baked 1K seamless 3D fur PBR maps,
18-bone rig with clean chest/limb weight isolation, and fluid Groom + IdleAlert animations."""
from pathlib import Path
import math
import numpy as np
import bpy
import bmesh
from mathutils import Vector, Matrix, Euler

ROOT = Path(__file__).resolve().parents[1]
OUT_GLB = ROOT / 'code/resources/models/courtyard/fox_groom.glb'
ART_DIR = ROOT / 'art_src/fox_groom'
ART_DIR.mkdir(parents=True, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


# ===========================================================================
# 1. Exact Millimetre Sculpt Volumes -> Voxel Remesh Fusion
# ===========================================================================
sculpt_bm = bmesh.new()


def add_ellipsoid(pos, rx, ry, rz, rot_deg=(0, 0, 0), segs=16, rings=10):
    mat = (Matrix.Translation(Vector(pos))
           @ Euler([math.radians(a) for a in rot_deg]).to_matrix().to_4x4()
           @ Matrix.Diagonal((rx, ry, rz, 1.0)))
    bmesh.ops.create_uvsphere(sculpt_bm, u_segments=segs, v_segments=rings, radius=1.0, matrix=mat)


def add_capsule(p0, p1, r0, r1, steps=8, scale_xyz=(1.0, 1.0, 1.0)):
    p0, p1 = Vector(p0), Vector(p1)
    for i in range(steps + 1):
        t = i / max(steps, 1)
        pos = p0.lerp(p1, t)
        r = r0 * (1.0 - t) + r1 * t
        add_ellipsoid(pos, r * scale_xyz[0], r * scale_xyz[1], r * scale_xyz[2], segs=14, rings=8)


def add_ear_volume(side):
    """Smooth triangular concave red-fox ear shell fused directly into cranium."""
    nu, nv = 12, 18
    inner_grid, outer_grid = [], []
    xf = (Matrix.Translation(Vector((side * 0.034, -0.114, 0.502)))
          @ Euler((math.radians(5), math.radians(side * 13), math.radians(-side * 15))).to_matrix().to_4x4())
    for iv in range(nv + 1):
        v = iv / nv
        # Smooth pointed teardrop ear profile
        half_w = 0.032 * math.pow(max(0.001, 1.0 - v), 0.78) * (0.76 + 0.30 * math.sin(v * math.pi))
        z = v * 0.106
        y_sweep = 0.009 * (v ** 1.5)
        row_in, row_out = [], []
        for iu in range(nu + 1):
            u = (iu / nu) * 2.0 - 1.0
            x = u * half_w
            cup = (1.0 - u * u) * 0.013 * math.sin(v * math.pi * 0.92)
            thick = (0.0110 + 0.0060 * (1.0 - v)) * (0.62 + 0.38 * (1.0 - u * u))
            p_in  = xf @ Vector((x, y_sweep + cup, z))
            p_out = xf @ Vector((x, y_sweep + cup + thick, z))
            row_in.append(sculpt_bm.verts.new(p_in))
            row_out.append(sculpt_bm.verts.new(p_out))
        inner_grid.append(row_in)
        outer_grid.append(row_out)

    for iv in range(nv):
        for iu in range(nu):
            sculpt_bm.faces.new((inner_grid[iv][iu], inner_grid[iv][iu + 1], inner_grid[iv + 1][iu + 1], inner_grid[iv + 1][iu]))
            sculpt_bm.faces.new((outer_grid[iv][iu], outer_grid[iv + 1][iu], outer_grid[iv + 1][iu + 1], outer_grid[iv][iu + 1]))
    for iv in range(nv):
        sculpt_bm.faces.new((inner_grid[iv][0], inner_grid[iv + 1][0], outer_grid[iv + 1][0], outer_grid[iv][0]))
        sculpt_bm.faces.new((inner_grid[iv][nu], outer_grid[iv][nu], outer_grid[iv + 1][nu], inner_grid[iv + 1][nu]))
    for iu in range(nu):
        sculpt_bm.faces.new((inner_grid[nv][iu], outer_grid[nv][iu], outer_grid[nv][iu + 1], inner_grid[nv][iu + 1]))
        sculpt_bm.faces.new((inner_grid[0][iu], inner_grid[0][iu + 1], outer_grid[0][iu + 1], outer_grid[0][iu]))


# ===========================================================================
# 2. Graceful Seated Red Fox Anatomy (Facing -Y, Grounded at Z=0, Height ~0.61m)
# ===========================================================================
# --- Seated Pelvis, Gently Inclined Canine Spine & Plush Chest Bib ---
# Wider, fuller seated haunches & gracefully sloped back (true canine seated profile!)
add_ellipsoid((0.0, 0.112, 0.104), 0.106, 0.116, 0.096)
add_capsule((0.0, 0.105, 0.118), (0.0, -0.056, 0.304), 0.098, 0.076, steps=12, scale_xyz=(0.94, 1.05, 1.0))
# Gentle lower belly tuck (smooth continuous curve from chest into belly, zero hard shelf!)
add_ellipsoid((0.0, 0.012, 0.125), 0.078, 0.092, 0.076)
add_capsule((0.0, -0.032, 0.175), (0.0, -0.078, 0.255), 0.068, 0.064, steps=6, scale_xyz=(0.94, 0.96, 1.0))
# Proud plush cream chest bib tapering smoothly into front ribcage
add_capsule((0.0, -0.100, 0.348), (0.0, -0.082, 0.220), 0.052, 0.060, steps=7, scale_xyz=(0.96, 0.86, 1.0))
add_capsule((0.0, -0.118, 0.320), (0.0, -0.106, 0.236), 0.034, 0.022, steps=5, scale_xyz=(1.12, 0.72, 1.0))

# --- Graceful S-Curved Neck ---
add_capsule((0.0, -0.064, 0.312), (0.0, -0.118, 0.448), 0.060, 0.046, steps=8, scale_xyz=(0.92, 1.04, 1.0))

# --- Sleek Triangular Red-Fox Head, Plush Soft Cheek Ruffs & Tapered Muzzle ---
add_ellipsoid((0.0, -0.130, 0.474), 0.054, 0.064, 0.050)  # Cranium
add_ellipsoid((0.0, -0.158, 0.484), 0.040, 0.042, 0.030, rot_deg=(-12, 0, 0))  # Forehead/brow
# Soft plush triangular cheek ruffs (tucked naturally into jaw & neck — no protruding fins!)
for s in (-1, 1):
    add_capsule((s * 0.028, -0.156, 0.452), (s * 0.047, -0.115, 0.456), 0.025, 0.019, steps=5, scale_xyz=(0.95, 1.0, 0.88))
    add_ellipsoid((s * 0.038, -0.124, 0.446), 0.022, 0.028, 0.020, rot_deg=(8, s * 10, -s * 18))
    # Sculpted brow ridge & soft lower eyelid cushion framing recessed eye socket
    add_ellipsoid((s * 0.027, -0.172, 0.488), 0.015, 0.017, 0.0095, rot_deg=(-10, s * 14, -s * 18))
    add_ellipsoid((s * 0.028, -0.176, 0.460), 0.014, 0.016, 0.0085, rot_deg=(8, -s * 10, -s * 18))

# Slender fox muzzle & refined chin
add_capsule((0.0, -0.166, 0.458), (0.0, -0.258, 0.441), 0.034, 0.0145, steps=8, scale_xyz=(0.86, 1.0, 0.80))
add_capsule((0.0, -0.168, 0.436), (0.0, -0.242, 0.430), 0.025, 0.0115, steps=6, scale_xyz=(0.82, 1.0, 0.70))
for s in (-1, 1):
    add_ellipsoid((s * 0.0125, -0.232, 0.438), 0.012, 0.017, 0.0105)

# Fused concave sculpted ears
add_ear_volume(-1)
add_ear_volume(+1)

# --- Seated Hindquarters & Tucked Hind Legs (Balanced & Plush) ---
for s in (-1, 1):
    # Rounded haunch / upper thigh
    add_ellipsoid((s * 0.084, 0.084, 0.114), 0.062, 0.092, 0.080, rot_deg=(14, 0, s * 8))
    # Knee curving forward
    add_capsule((s * 0.088, 0.052, 0.098), (s * 0.090, -0.014, 0.076), 0.045, 0.029, steps=5)
    # Lower leg folding back to hock
    add_capsule((s * 0.090, -0.010, 0.072), (s * 0.086, 0.080, 0.032), 0.026, 0.021, steps=5)
    # Hind foot tucked neatly forward on cobblestones
    add_capsule((s * 0.084, 0.064, 0.023), (s * 0.082, -0.044, 0.018), 0.019, 0.018, steps=5, scale_xyz=(0.95, 1.0, 0.72))
    for ti, tx in enumerate((-0.0095, -0.0032, 0.0032, 0.0095)):
        ty = -0.055 - (0.006 if ti in (1, 2) else 0.0)
        add_ellipsoid((s * 0.082 + tx, ty, 0.014), 0.0068, 0.011, 0.0080)

# --- BOTH Front Legs Symmetrically Planted on Ground (Clean Clearance from Chest!) ---
# Shoulder blends smoothly into upper torso; elbow & forearm stand cleanly outside chest ribcage
# so right foreleg lifts smoothly during grooming with ZERO belly-pinch!
for s in (-1, 1):
    # Soft sloping shoulder into upper arm
    add_capsule((s * 0.056, -0.072, 0.288), (s * 0.068, -0.044, 0.178), 0.038, 0.025, steps=6)
    # Slender fox forearm angling gently forward to compact wrist
    add_capsule((s * 0.068, -0.044, 0.178), (s * 0.055, -0.105, 0.036), 0.024, 0.0165, steps=8)
    # Compact rounded vulpine paw pad + 4 delicate sculpted toes flush on Z=0
    add_ellipsoid((s * 0.054, -0.120, 0.019), 0.019, 0.021, 0.0135)
    for ti, tx in enumerate((-0.010, -0.0034, 0.0034, 0.010)):
        ty = -0.136 - (0.0065 if ti in (1, 2) else 0.0)
        add_ellipsoid((s * 0.054 + tx, ty, 0.0135), 0.0066, 0.0115, 0.0082)

# --- Plush, Smooth, Luxuriously Sweeping Red-Fox Tail (Zero Spiky Bumps!) ---
# Curled gracefully around the left haunch and resting cleanly beside (not fused to!) the left front paw
tail_pts = [
    (( 0.000,  0.176, 0.084), 0.044),
    ((-0.072,  0.236, 0.076), 0.064),
    ((-0.162,  0.244, 0.074), 0.082),
    ((-0.240,  0.188, 0.072), 0.090),
    ((-0.268,  0.090, 0.068), 0.088),
    ((-0.252, -0.020, 0.062), 0.076),
    ((-0.205, -0.112, 0.055), 0.060),
    ((-0.152, -0.168, 0.047), 0.040),
    ((-0.112, -0.202, 0.040), 0.018),
]
for (p0, r0), (p1, r1) in zip(tail_pts, tail_pts[1:]):
    add_capsule(p0, p1, r0, r1, steps=7, scale_xyz=(1.02, 1.02, 0.86))

# Convert union into a single watertight high-detail sculpted mesh
bmesh.ops.recalc_face_normals(sculpt_bm, faces=list(sculpt_bm.faces))
m_body = bpy.data.meshes.new('FoxBody')
sculpt_bm.to_mesh(m_body)
sculpt_bm.free()
fox_body = bpy.data.objects.new('FoxBody', m_body)
bpy.context.collection.objects.link(fox_body)
bpy.ops.object.select_all(action='DESELECT')
fox_body.select_set(True)
bpy.context.view_layer.objects.active = fox_body

# Fine 3.6mm voxel remesh preserves thin sculpted ear rims & sculpted toes!
rem = fox_body.modifiers.new('Remesh', 'REMESH')
rem.mode = 'VOXEL'
rem.voxel_size = 0.0036
rem.use_smooth_shade = True
bpy.ops.object.modifier_apply(modifier=rem.name)

sm = fox_body.modifiers.new('Smooth', 'SMOOTH')
sm.factor = 0.56
sm.iterations = 11
bpy.ops.object.modifier_apply(modifier=sm.name)

# Sculpt crisp eye socket recesses & subtle mouth groove, keep paws/tail flat on Z=0
for v in fox_body.data.vertices:
    if v.co.z < 0.0015:
        v.co.z = 0.0015
    for s in (-1, 1):
        eye_c = Vector((s * 0.0278, -0.175, 0.474))
        d = (v.co - eye_c).length
        if d < 0.0155:
            push = (1.0 - d / 0.0155) * 0.0085
            v.co.y += push
            v.co.x -= s * push * 0.35

# Gentle decimate to ~24K clean smooth triangles
dec = fox_body.modifiers.new('Decimate', 'DECIMATE')
dec.ratio = 0.26
bpy.ops.object.modifier_apply(modifier=dec.name)
fox_body.data.validate(clean_customdata=False)
for p in fox_body.data.polygons:
    p.use_smooth = True

# Smart UV unwrap for crisp 1024x1024 seamless Cycles baking
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.010, area_weight=0.0)
bpy.ops.object.mode_set(mode='OBJECT')
print(f"[Body] FoxBody sculpted: verts={len(fox_body.data.vertices)}, polys={len(fox_body.data.polygons)}")


# ===========================================================================
# 3. Recessed Lifelike Glossy Amber Eyes, Wet Black Nose & Fine Whiskers
# ===========================================================================
def make_simple_pbr_mat(name, base_col, rough=0.5, metal=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (*base_col, 1.0)
    bsdf.inputs['Roughness'].default_value = rough
    bsdf.inputs['Metallic'].default_value = metal
    return mat


def make_eye_material():
    mat = bpy.data.materials.new('FoxEyeMat')
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Roughness'].default_value = 0.035
    bsdf.inputs['Metallic'].default_value = 0.0
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

    w, h = 256, 256
    yy, xx = np.meshgrid(np.linspace(-1, 1, h, dtype=np.float32),
                         np.linspace(-1, 1, w, dtype=np.float32), indexing='ij')
    r = np.sqrt(xx * xx + yy * yy)
    ang = np.arctan2(yy, xx)
    fiber = 0.80 + 0.20 * np.sin(ang * 32.0 + r * 7.0)
    # Warm luminous golden-amber fox iris that catches twilight & lantern light
    iris = np.stack([
        np.clip(0.84 * fiber * (1.0 - 0.36 * r), 0, 1),
        np.clip(0.46 * fiber * (1.0 - 0.44 * r), 0, 1),
        np.clip(0.08 * fiber * (1.0 - 0.32 * r), 0, 1),
    ], axis=-1)
    limbal = np.clip((r - 0.68) / 0.18, 0, 1)[..., None]
    slit_d = np.sqrt((xx / 0.16) ** 2 + (yy / 0.56) ** 2)
    pupil = np.clip((1.0 - slit_d) * 9.0, 0, 1)[..., None]
    col = iris * (1.0 - limbal * 0.85) * (1.0 - pupil) + np.array([0.012, 0.010, 0.008], np.float32) * pupil

    img = bpy.data.images.new('fox_eye_tex', width=w, height=h, alpha=False)
    rgba = np.ones((h, w, 4), dtype=np.float32)
    rgba[:, :, :3] = col
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = str(ART_DIR / 'fox_eye.png')
    img.file_format = 'PNG'
    img.save()
    img.pack()

    tex = nt.nodes.new('ShaderNodeTexImage')
    tex.image = img
    nt.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
    return mat


eye_mat = make_eye_material()
nose_mat = make_simple_pbr_mat('FoxNoseMat', (0.025, 0.022, 0.024), rough=0.14)
whisker_mat = make_simple_pbr_mat('FoxWhiskerMat', (0.055, 0.045, 0.040), rough=0.42)

head_detail_objs = []
for s in (-1, 1):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=14, radius=0.0108,
                                         location=(s * 0.0272, -0.1725, 0.4745))
    eye = bpy.context.active_object
    eye.name = f'FoxEye_{"R" if s > 0 else "L"}'
    eye.rotation_euler = Euler((math.radians(4), 0, math.radians(-s * 24)))
    for p in eye.data.polygons:
        p.use_smooth = True
    bm = bmesh.new()
    bm.from_mesh(eye.data)
    uv_layer = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for loop in f.loops:
            co = loop.vert.co
            u = co.x / 0.0108 * 0.52 + 0.5
            v = co.z / 0.0108 * 0.52 + 0.5
            if co.y > 0.002:
                u, v = 0.02, 0.02
            loop[uv_layer].uv = (max(0.01, min(0.99, u)), max(0.01, min(0.99, v)))
    bm.to_mesh(eye.data)
    bm.free()
    eye.data.materials.append(eye_mat)
    head_detail_objs.append(eye)

# Sculpted wet black nose
bpy.ops.mesh.primitive_uv_sphere_add(segments=18, ring_count=12, radius=0.0125,
                                     location=(0.0, -0.260, 0.443))
nose = bpy.context.active_object
nose.name = 'FoxNose'
nose.scale = (1.12, 0.80, 0.84)
bpy.ops.object.transform_apply(scale=True)
for v in nose.data.vertices:
    if v.co.z < 0.0:
        v.co.x *= 0.80
for p in nose.data.polygons:
    p.use_smooth = True
nose.data.materials.append(nose_mat)
head_detail_objs.append(nose)

# Delicate tapered whiskers
bm_w = bmesh.new()
for s in (-1, 1):
    for row, dz in enumerate((-0.0035, 0.0, 0.0035)):
        for col in range(3):
            p0 = Vector((s * (0.013 + col * 0.002), -0.228 - col * 0.006, 0.438 + dz))
            length = 0.030 + 0.007 * (1 - abs(row - 1))
            sweep_y = 0.012 + col * 0.003
            droop_z = -0.005 + dz * 1.0
            segs = 5
            prev_ring = None
            for k in range(segs + 1):
                t = k / segs
                pt = p0 + Vector((s * length * t, sweep_y * (t ** 1.3), droop_z * (t ** 1.5)))
                rad = 0.00048 * (1.0 - 0.78 * t)
                ring = [bm_w.verts.new(pt + Vector((0, rad * math.cos(a), rad * math.sin(a))))
                        for a in (0, 2.094, 4.188)]
                if prev_ring:
                    for i in range(3):
                        j = (i + 1) % 3
                        bm_w.faces.new((prev_ring[i], prev_ring[j], ring[j], ring[i]))
                prev_ring = ring
bmesh.ops.recalc_face_normals(bm_w, faces=list(bm_w.faces))
m_w = bpy.data.meshes.new('FoxWhiskers')
bm_w.to_mesh(m_w)
bm_w.free()
whiskers = bpy.data.objects.new('FoxWhiskers', m_w)
bpy.context.collection.objects.link(whiskers)
whiskers.data.materials.append(whisker_mat)
head_detail_objs.append(whiskers)


# ===========================================================================
# 4. Seamless 3D Procedural Red-Fox Fur Shader -> Cycles Bake 1K PBR Maps
# ===========================================================================
def bake_3d_fur_pbr(obj, tex_size=1024):
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.cycles.samples = 16
    scene.cycles.use_denoising = False

    mat = bpy.data.materials.new('FoxFurBakeSrc')
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Metallic'].default_value = 0.0
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

    tc = nt.nodes.new('ShaderNodeTexCoord')

    # Directional combed 3D hair-strand grain
    mp = nt.nodes.new('ShaderNodeMapping')
    mp.inputs['Scale'].default_value = (13.0, 12.0, 2.8)
    nt.links.new(tc.outputs['Object'], mp.inputs['Vector'])

    noise_hair = nt.nodes.new('ShaderNodeTexNoise')
    noise_hair.inputs['Scale'].default_value = 11.5
    noise_hair.inputs['Detail'].default_value = 10.0
    noise_hair.inputs['Roughness'].default_value = 0.65
    nt.links.new(mp.outputs['Vector'], noise_hair.inputs['Vector'])

    mp_fine = nt.nodes.new('ShaderNodeMapping')
    mp_fine.inputs['Scale'].default_value = (26.0, 24.0, 6.0)
    nt.links.new(tc.outputs['Object'], mp_fine.inputs['Vector'])

    noise_fine = nt.nodes.new('ShaderNodeTexNoise')
    noise_fine.inputs['Scale'].default_value = 16.0
    noise_fine.inputs['Detail'].default_value = 8.0
    noise_fine.inputs['Roughness'].default_value = 0.60
    nt.links.new(mp_fine.outputs['Vector'], noise_fine.inputs['Vector'])

    fur_mix = nt.nodes.new('ShaderNodeMix')
    fur_mix.data_type = 'FLOAT'
    fur_mix.inputs['Factor'].default_value = 0.45
    nt.links.new(noise_hair.outputs['Fac'], fur_mix.inputs['A'])
    nt.links.new(noise_fine.outputs['Fac'], fur_mix.inputs['B'])

    noise_coarse = nt.nodes.new('ShaderNodeTexNoise')
    noise_coarse.inputs['Scale'].default_value = 5.0
    noise_coarse.inputs['Detail'].default_value = 4.0
    nt.links.new(tc.outputs['Object'], noise_coarse.inputs['Vector'])

    # Rich, natural russet-ginger red fox pelt palette
    ramp_coat = nt.nodes.new('ShaderNodeValToRGB')
    ramp_coat.color_ramp.elements[0].position = 0.24
    ramp_coat.color_ramp.elements[0].color = (0.32, 0.082, 0.018, 1.0)
    e_mid = ramp_coat.color_ramp.elements.new(0.55)
    e_mid.color = (0.64, 0.215, 0.044, 1.0)
    ramp_coat.color_ramp.elements[2].position = 0.84
    ramp_coat.color_ramp.elements[2].color = (0.86, 0.365, 0.095, 1.0)
    nt.links.new(fur_mix.outputs['Result'], ramp_coat.inputs['Fac'])

    ramp_cream = nt.nodes.new('ShaderNodeValToRGB')
    ramp_cream.color_ramp.elements[0].position = 0.22
    ramp_cream.color_ramp.elements[0].color = (0.66, 0.56, 0.44, 1.0)
    ramp_cream.color_ramp.elements[1].position = 0.78
    ramp_cream.color_ramp.elements[1].color = (0.94, 0.90, 0.82, 1.0)
    nt.links.new(fur_mix.outputs['Result'], ramp_cream.inputs['Fac'])

    ramp_dark = nt.nodes.new('ShaderNodeValToRGB')
    ramp_dark.color_ramp.elements[0].position = 0.25
    ramp_dark.color_ramp.elements[0].color = (0.012, 0.009, 0.008, 1.0)
    ramp_dark.color_ramp.elements[1].position = 0.80
    ramp_dark.color_ramp.elements[1].color = (0.055, 0.036, 0.024, 1.0)
    nt.links.new(fur_mix.outputs['Result'], ramp_dark.inputs['Fac'])

    def add_sphere_mask(center, rx, ry, rz, softness=0.36, pert_amp=0.22):
        sub = nt.nodes.new('ShaderNodeVectorMath'); sub.operation = 'SUBTRACT'; sub.inputs[1].default_value = center
        nt.links.new(tc.outputs['Object'], sub.inputs[0])
        div = nt.nodes.new('ShaderNodeVectorMath'); div.operation = 'DIVIDE'; div.inputs[1].default_value = (rx, ry, rz)
        nt.links.new(sub.outputs['Vector'], div.inputs[0])
        length = nt.nodes.new('ShaderNodeVectorMath'); length.operation = 'LENGTH'
        nt.links.new(div.outputs['Vector'], length.inputs[0])
        pert = nt.nodes.new('ShaderNodeMath'); pert.operation = 'ADD'
        nt.links.new(length.outputs['Value'], pert.inputs[0])
        sc = nt.nodes.new('ShaderNodeMath'); sc.operation = 'MULTIPLY'; sc.inputs[1].default_value = pert_amp
        nt.links.new(noise_coarse.outputs['Fac'], sc.inputs[0])
        nt.links.new(sc.outputs['Value'], pert.inputs[1])
        mr = nt.nodes.new('ShaderNodeMapRange'); mr.clamp = True
        mr.inputs['From Min'].default_value = 1.0 - softness
        mr.inputs['From Max'].default_value = 1.0 + 0.14
        mr.inputs['To Min'].default_value = 1.0
        mr.inputs['To Max'].default_value = 0.0
        nt.links.new(pert.outputs['Value'], mr.inputs['Value'])
        return mr.outputs['Result']

    def max_mask(a, b):
        m = nt.nodes.new('ShaderNodeMath'); m.operation = 'MAXIMUM'
        nt.links.new(a, m.inputs[0]); nt.links.new(b, m.inputs[1])
        return m.outputs['Value']

    # Cream markings (bib, throat, lower cheeks, muzzle sides, bushy tail tip, inner ears)
    cream_m = add_sphere_mask((0.0, -0.118, 0.285), 0.078, 0.068, 0.105, 0.38)
    cream_m = max_mask(cream_m, add_sphere_mask((0.0, -0.148, 0.405), 0.062, 0.056, 0.052, 0.40))
    cream_m = max_mask(cream_m, add_sphere_mask((-0.038, -0.155, 0.436), 0.038, 0.052, 0.025, 0.36))
    cream_m = max_mask(cream_m, add_sphere_mask(( 0.038, -0.155, 0.436), 0.038, 0.052, 0.025, 0.36))
    cream_m = max_mask(cream_m, add_sphere_mask(( 0.000, -0.222, 0.428), 0.028, 0.048, 0.017, 0.35))
    cream_m = max_mask(cream_m, add_sphere_mask((-0.135, -0.180, 0.046), 0.082, 0.080, 0.070, 0.35))
    cream_m = max_mask(cream_m, add_sphere_mask((-0.042, -0.134, 0.552), 0.020, 0.020, 0.046, 0.26, 0.12))
    cream_m = max_mask(cream_m, add_sphere_mask(( 0.042, -0.134, 0.552), 0.020, 0.020, 0.046, 0.26, 0.12))

    # Dark markings (both symmetric front stockings, hind paws, outer ear backs, subtle fox eyeliner & tear streaks)
    dark_m = add_sphere_mask((-0.055, -0.112, 0.064), 0.042, 0.068, 0.088, 0.36)
    dark_m = max_mask(dark_m, add_sphere_mask(( 0.055, -0.112, 0.064), 0.042, 0.068, 0.088, 0.36))
    dark_m = max_mask(dark_m, add_sphere_mask((-0.082, -0.014, 0.024), 0.038, 0.068, 0.036, 0.32))
    dark_m = max_mask(dark_m, add_sphere_mask(( 0.082, -0.014, 0.024), 0.038, 0.068, 0.036, 0.32))
    dark_m = max_mask(dark_m, add_sphere_mask((-0.054, -0.076, 0.576), 0.046, 0.040, 0.060, 0.30, 0.14))
    dark_m = max_mask(dark_m, add_sphere_mask(( 0.054, -0.076, 0.576), 0.046, 0.040, 0.060, 0.30, 0.14))
    # Subtle dark fox eyeliner & tear-streak accents
    dark_m = max_mask(dark_m, add_sphere_mask((-0.028, -0.176, 0.474), 0.0155, 0.016, 0.0135, 0.34, 0.04))
    dark_m = max_mask(dark_m, add_sphere_mask(( 0.028, -0.176, 0.474), 0.0155, 0.016, 0.0135, 0.34, 0.04))
    dark_m = max_mask(dark_m, add_sphere_mask((-0.017, -0.206, 0.456), 0.0085, 0.022, 0.0065, 0.40, 0.06))
    dark_m = max_mask(dark_m, add_sphere_mask(( 0.017, -0.206, 0.456), 0.0085, 0.022, 0.0065, 0.40, 0.06))

    mix1 = nt.nodes.new('ShaderNodeMix'); mix1.data_type = 'RGBA'
    nt.links.new(cream_m, mix1.inputs['Factor'])
    nt.links.new(ramp_coat.outputs['Color'], mix1.inputs['A'])
    nt.links.new(ramp_cream.outputs['Color'], mix1.inputs['B'])

    mix2 = nt.nodes.new('ShaderNodeMix'); mix2.data_type = 'RGBA'
    nt.links.new(dark_m, mix2.inputs['Factor'])
    nt.links.new(mix1.outputs['Result'], mix2.inputs['A'])
    nt.links.new(ramp_dark.outputs['Color'], mix2.inputs['B'])
    nt.links.new(mix2.outputs['Result'], bsdf.inputs['Base Color'])

    mr_r = nt.nodes.new('ShaderNodeMapRange')
    mr_r.inputs['From Min'].default_value = 0.0; mr_r.inputs['From Max'].default_value = 1.0
    mr_r.inputs['To Min'].default_value = 0.91; mr_r.inputs['To Max'].default_value = 0.70
    nt.links.new(fur_mix.outputs['Result'], mr_r.inputs['Value'])
    nt.links.new(mr_r.outputs['Result'], bsdf.inputs['Roughness'])

    bump = nt.nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value = 0.52
    bump.inputs['Distance'].default_value = 0.008
    nt.links.new(fur_mix.outputs['Result'], bump.inputs['Height'])
    nt.links.new(bump.outputs['Normal'], bsdf.inputs['Normal'])

    obj.data.materials.clear()
    obj.data.materials.append(mat)

    img_diff = bpy.data.images.new('fox_body_diff', width=tex_size, height=tex_size, alpha=False)
    img_nor  = bpy.data.images.new('fox_body_nor',  width=tex_size, height=tex_size, alpha=False)
    img_nor.colorspace_settings.name = 'Non-Color'
    img_rgh  = bpy.data.images.new('fox_body_rgh',  width=tex_size, height=tex_size, alpha=False)
    img_rgh.colorspace_settings.name = 'Non-Color'
    img_ao   = bpy.data.images.new('fox_body_ao',   width=tex_size, height=tex_size, alpha=False)
    img_ao.colorspace_settings.name = 'Non-Color'

    bake_node = nt.nodes.new('ShaderNodeTexImage')
    nt.nodes.active = bake_node
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj

    scene.render.bake.use_pass_direct = False
    scene.render.bake.use_pass_indirect = False
    scene.render.bake.use_pass_color = True
    scene.render.bake.margin = 8
    bake_node.image = img_diff; bpy.ops.object.bake(type='DIFFUSE')
    img_diff.filepath_raw = str(ART_DIR / 'fox_body_diff.png'); img_diff.file_format = 'PNG'; img_diff.save()

    bake_node.image = img_nor
    scene.render.bake.normal_space = 'TANGENT'
    scene.render.bake.normal_r = 'POS_X'; scene.render.bake.normal_g = 'POS_Y'; scene.render.bake.normal_b = 'POS_Z'
    bpy.ops.object.bake(type='NORMAL')
    img_nor.filepath_raw = str(ART_DIR / 'fox_body_nor.png'); img_nor.file_format = 'PNG'; img_nor.save()

    bake_node.image = img_rgh; bpy.ops.object.bake(type='ROUGHNESS')
    bake_node.image = img_ao;  bpy.ops.object.bake(type='AO')

    ao_arr  = np.array(img_ao.pixels[:], dtype=np.float32).reshape(tex_size, tex_size, 4)[:, :, 0]
    rgh_arr = np.array(img_rgh.pixels[:], dtype=np.float32).reshape(tex_size, tex_size, 4)[:, :, 0]
    arm_rgba = np.ones((tex_size, tex_size, 4), dtype=np.float32)
    arm_rgba[:, :, 0] = np.clip(ao_arr * 0.85 + 0.15, 0.25, 1.0)
    arm_rgba[:, :, 1] = np.clip(rgh_arr, 0.68, 0.94)
    arm_rgba[:, :, 2] = 0.0

    img_arm = bpy.data.images.new('fox_body_arm', width=tex_size, height=tex_size, alpha=False)
    img_arm.colorspace_settings.name = 'Non-Color'
    img_arm.pixels.foreach_set(arm_rgba.ravel())
    img_arm.filepath_raw = str(ART_DIR / 'fox_body_arm.png'); img_arm.file_format = 'PNG'; img_arm.save()

    bpy.data.images.remove(img_rgh); bpy.data.images.remove(img_ao)
    img_diff.pack(); img_nor.pack(); img_arm.pack()

    ng_name = 'glTF Material Output'
    if ng_name not in bpy.data.node_groups:
        ng = bpy.data.node_groups.new(ng_name, 'ShaderNodeTree')
        ng.interface.new_socket(name='Occlusion', in_out='INPUT', socket_type='NodeSocketFloat')
    else:
        ng = bpy.data.node_groups[ng_name]

    mat_final = bpy.data.materials.new('FoxFurPBR')
    mat_final.use_nodes = True
    nt2 = mat_final.node_tree
    nt2.nodes.clear()
    out2 = nt2.nodes.new('ShaderNodeOutputMaterial')
    bsdf2 = nt2.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf2.inputs['Metallic'].default_value = 0.0
    nt2.links.new(bsdf2.outputs['BSDF'], out2.inputs['Surface'])

    td = nt2.nodes.new('ShaderNodeTexImage'); td.image = img_diff
    nt2.links.new(td.outputs['Color'], bsdf2.inputs['Base Color'])

    ta = nt2.nodes.new('ShaderNodeTexImage'); ta.image = img_arm
    sp = nt2.nodes.new('ShaderNodeSeparateColor')
    nt2.links.new(ta.outputs['Color'], sp.inputs['Color'])
    nt2.links.new(sp.outputs['Green'], bsdf2.inputs['Roughness'])
    ao_g = nt2.nodes.new('ShaderNodeGroup'); ao_g.node_tree = ng
    nt2.links.new(sp.outputs['Red'], ao_g.inputs['Occlusion'])

    tn = nt2.nodes.new('ShaderNodeTexImage'); tn.image = img_nor
    nm = nt2.nodes.new('ShaderNodeNormalMap'); nm.inputs['Strength'].default_value = 0.88
    nt2.links.new(tn.outputs['Color'], nm.inputs['Color'])
    nt2.links.new(nm.outputs['Normal'], bsdf2.inputs['Normal'])

    obj.data.materials.clear()
    obj.data.materials.append(mat_final)
    bpy.data.materials.remove(mat)
    print(f"[Bake] Baked {tex_size}x{tex_size} seamless 3D fur PBR maps")


bake_3d_fur_pbr(fox_body, tex_size=1024)


# ===========================================================================
# 5. Clean 18-Bone Armature & Anatomically Isolated Smooth Weights
# ===========================================================================
arm_data = bpy.data.armatures.new('FoxArmature')
arm_obj = bpy.data.objects.new('FoxArmature', arm_data)
bpy.context.collection.objects.link(arm_obj)
bpy.context.view_layer.objects.active = arm_obj
arm_obj.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')

bone_specs = [
    ('Pelvis',     (0.0,  0.095, 0.104), (0.0,  0.042, 0.174), None),
    ('Spine1',     (0.0,  0.042, 0.174), (0.0, -0.012, 0.244), 'Pelvis'),
    ('Spine2',     (0.0, -0.012, 0.244), (0.0, -0.068, 0.318), 'Spine1'),
    ('Neck',       (0.0, -0.068, 0.318), (0.0, -0.118, 0.442), 'Spine2'),
    ('Head',       (0.0, -0.118, 0.442), (0.0, -0.252, 0.444), 'Neck'),
    ('Ear_L',      (-0.034, -0.114, 0.502), (-0.058, -0.106, 0.606), 'Head'),
    ('Ear_R',      ( 0.034, -0.114, 0.502), ( 0.058, -0.106, 0.606), 'Head'),
    # Left Front Leg (planted)
    ('UpperArm_L', (-0.056, -0.072, 0.288), (-0.068, -0.044, 0.178), 'Spine2'),
    ('ForeArm_L',  (-0.068, -0.044, 0.178), (-0.055, -0.105, 0.036), 'UpperArm_L'),
    ('Paw_L',      (-0.055, -0.105, 0.036), (-0.054, -0.145, 0.016), 'ForeArm_L'),
    # Right Front Leg (planted in rest pose; lifts gracefully during paw grooming!)
    ('UpperArm_R', ( 0.056, -0.072, 0.288), ( 0.068, -0.044, 0.178), 'Spine2'),
    ('ForeArm_R',  ( 0.068, -0.044, 0.178), ( 0.055, -0.105, 0.036), 'UpperArm_R'),
    ('Paw_R',      ( 0.055, -0.105, 0.036), ( 0.054, -0.145, 0.016), 'ForeArm_R'),
    # Bushy Tail Chain
    ('Tail1',      ( 0.000,  0.176, 0.084), (-0.125,  0.244, 0.075), 'Pelvis'),
    ('Tail2',      (-0.125,  0.244, 0.075), (-0.240,  0.184, 0.072), 'Tail1'),
    ('Tail3',      (-0.240,  0.184, 0.072), (-0.264,  0.045, 0.066), 'Tail2'),
    ('Tail4',      (-0.264,  0.045, 0.066), (-0.205, -0.112, 0.055), 'Tail3'),
    ('Tail5',      (-0.205, -0.112, 0.055), (-0.112, -0.202, 0.040), 'Tail4'),
]

ebones = {}
for bname, head, tail, parent in bone_specs:
    eb = arm_data.edit_bones.new(bname)
    eb.head = Vector(head)
    eb.tail = Vector(tail)
    eb.align_roll(Vector((0.0, 0.0, 1.0)) if abs((Vector(tail) - Vector(head)).normalized().z) < 0.85 else Vector((0.0, 1.0, 0.0)))
    if parent:
        eb.parent = ebones[parent]
    ebones[bname] = eb

bpy.ops.object.mode_set(mode='OBJECT')


def point_segment_dist(p, a, b):
    ab = b - a
    l2 = ab.length_squared
    if l2 < 1e-8:
        return (p - a).length
    t = max(0.0, min(1.0, (p - a).dot(ab) / l2))
    return (p - (a + ab * t)).length


def assign_smooth_weights(mesh_obj, rigid_bone=None):
    mesh_obj.parent = arm_obj
    mod = mesh_obj.modifiers.new('Armature', 'ARMATURE')
    mod.object = arm_obj
    vgs = {bname: mesh_obj.vertex_groups.new(name=bname) for bname, *_ in bone_specs}

    if rigid_bone is not None:
        vgs[rigid_bone].add([v.index for v in mesh_obj.data.vertices], 1.0, 'REPLACE')
        return

    segs = [(bname, Vector(h), Vector(t)) for bname, h, t, _ in bone_specs]
    radii = {
        'Pelvis': 0.092, 'Spine1': 0.076, 'Spine2': 0.070, 'Neck': 0.052, 'Head': 0.066,
        'Ear_L': 0.025, 'Ear_R': 0.025,
        'UpperArm_L': 0.036, 'ForeArm_L': 0.027, 'Paw_L': 0.025,
        'UpperArm_R': 0.036, 'ForeArm_R': 0.027, 'Paw_R': 0.025,
        'Tail1': 0.058, 'Tail2': 0.068, 'Tail3': 0.068, 'Tail4': 0.060, 'Tail5': 0.052,
    }
    # Hind leg reference polylines so hind paws/knees are NEVER captured by front-leg bones!
    hind_segs = [
        (Vector((s * 0.084,  0.084, 0.114)), Vector((s * 0.090, -0.014, 0.076))) for s in (-1, 1)
    ] + [
        (Vector((s * 0.090, -0.010, 0.072)), Vector((s * 0.086,  0.080, 0.032))) for s in (-1, 1)
    ] + [
        (Vector((s * 0.084,  0.064, 0.023)), Vector((s * 0.082, -0.062, 0.016))) for s in (-1, 1)
    ]
    r_fore_segs = [
        (Vector((0.068, -0.044, 0.178)), Vector((0.055, -0.105, 0.036))),
        (Vector((0.055, -0.105, 0.036)), Vector((0.054, -0.148, 0.016))),
    ]
    l_fore_segs = [
        (Vector((-0.068, -0.044, 0.178)), Vector((-0.055, -0.105, 0.036))),
        (Vector((-0.055, -0.105, 0.036)), Vector((-0.054, -0.148, 0.016))),
    ]

    tail_segs = [
        (Vector(tail_pts[i][0]), Vector(tail_pts[i + 1][0])) for i in range(len(tail_pts) - 1)
    ]

    for v in mesh_obj.data.vertices:
        p = v.co
        d_hind = min(point_segment_dist(p, a, b) for a, b in hind_segs)
        d_rfore = min(point_segment_dist(p, a, b) for a, b in r_fore_segs)
        d_lfore = min(point_segment_dist(p, a, b) for a, b in l_fore_segs)
        d_tail  = min(point_segment_dist(p, a, b) for a, b in tail_segs)

        # True geometric membership: strictly closer to the target limb than any neighboring body part!
        is_right_lower_arm = (d_rfore < 0.030 and d_rfore + 0.015 < d_hind and p.x > 0.034 and p.y < -0.036 and p.z < 0.200)
        is_left_lower_arm  = (d_lfore < 0.030 and d_lfore + 0.015 < d_hind and d_lfore + 0.012 < d_tail and p.x < -0.034 and p.y < -0.036 and p.z < 0.200)
        is_hind_region     = (d_hind < 0.052 and d_hind < d_rfore and d_hind < d_lfore and d_hind < d_tail and p.z < 0.175)
        is_tail_region     = (d_tail < 0.095 and d_tail < d_lfore and d_tail < d_hind and p.z < 0.170) and (p.x < -0.075 or p.y > 0.155)

        scores = []
        for bname, h, t in segs:
            d = point_segment_dist(p, h, t)
            r = radii[bname]

            # Strict anatomical isolation fences (zero cross-pulling!)
            if is_hind_region and bname != 'Pelvis' and not bname.startswith('Tail'):
                d += 0.35
            if bname in ('ForeArm_R', 'Paw_R') and not is_right_lower_arm:
                d += 0.32
            if bname == 'UpperArm_R' and (p.x < 0.032 or p.y > 0.008 or is_hind_region):
                d += 0.26
            if is_right_lower_arm and bname not in ('UpperArm_R', 'ForeArm_R', 'Paw_R'):
                d += 0.32

            if bname in ('ForeArm_L', 'Paw_L') and not is_left_lower_arm:
                d += 0.32
            if bname == 'UpperArm_L' and (p.x > -0.032 or p.y > 0.008 or is_tail_region or is_hind_region):
                d += 0.26
            if is_left_lower_arm and bname not in ('UpperArm_L', 'ForeArm_L', 'Paw_L'):
                d += 0.32

            if bname.startswith('Tail') and not is_tail_region and p.y < 0.12:
                d += 0.32
            if is_tail_region and not bname.startswith('Tail') and bname != 'Pelvis':
                d += 0.28

            if bname.startswith('Ear_') and p.z < 0.500:
                d += 0.24

            w = math.exp(-((d / r) ** 2.6))
            if w > 1e-4:
                scores.append((w, bname))
        scores.sort(reverse=True)
        top = scores[:4] if scores else [(1.0, 'Pelvis')]
        s_sum = sum(w for w, _ in top)
        for w, bname in top:
            vgs[bname].add([v.index], w / s_sum, 'REPLACE')

    # Pure-Python 3-pass Laplacian weight smoothing across mesh topology (no UI mode needed, keeps top-4 normalized!)
    nv = len(mesh_obj.data.vertices)
    adj = [[] for _ in range(nv)]
    for e in mesh_obj.data.edges:
        a, b = e.vertices[0], e.vertices[1]
        adj[a].append(b); adj[b].append(a)
    w_maps = [dict() for _ in range(nv)]
    for v in mesh_obj.data.vertices:
        for g in v.groups:
            w_maps[v.index][g.group] = g.weight
    for _ in range(3):
        nxt = [dict() for _ in range(nv)]
        for i in range(nv):
            cur = w_maps[i]
            nbrs = adj[i]
            if not nbrs:
                nxt[i] = cur
                continue
            acc = {k: val * 0.55 for k, val in cur.items()}
            inv_n = 0.45 / len(nbrs)
            for nb in nbrs:
                for k, val in w_maps[nb].items():
                    acc[k] = acc.get(k, 0.0) + val * inv_n
            top = sorted(acc.items(), key=lambda kv: kv[1], reverse=True)[:4]
            s_sum = sum(val for _, val in top) or 1.0
            nxt[i] = {k: val / s_sum for k, val in top}
        w_maps = nxt
    for vg in vgs.values():
        vg.remove(list(range(nv)))
    vg_by_idx = {vg.index: vg for vg in vgs.values()}
    for i, wm in enumerate(w_maps):
        for gidx, val in wm.items():
            vg_by_idx[gidx].add([i], val, 'REPLACE')


assign_smooth_weights(fox_body)
for hobj in head_detail_objs:
    assign_smooth_weights(hobj, rigid_bone='Head')


# ===========================================================================
# 6. Verified World-Axis Pose Helper (Exact Right-Hand Rule!)
# ===========================================================================
def smooth01(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def bell(t, t0, t1, ramp=0.18):
    if t <= t0 or t >= t1:
        return 0.0
    span = t1 - t0
    r = min(ramp, span * 0.45)
    if t < t0 + r:
        return smooth01((t - t0) / r)
    if t > t1 - r:
        return smooth01((t1 - t) / r)
    return 1.0


def set_world_delta_rot(pbone, pitch_down_deg, roll_right_deg, yaw_right_deg, frame):
    """Exact right-hand rule for fox facing -Y with +Z up:
    - Rx(+deg) rotates forward (-Y) -> DOWN (-Z), and rotates down (-Z) -> BACK (+Y).
      So +pitch_down bows head DOWN; -pitch_down swings a hanging arm FORWARD & UP!
    - Rz(+deg) rotates forward (-Y) -> +X (right side of viewer / fox's grooming arm side).
    - Ry(+deg) tilts +Z -> +X.
    """
    world_rot = (Matrix.Rotation(math.radians(yaw_right_deg), 3, 'Z')
                 @ Matrix.Rotation(math.radians(pitch_down_deg), 3, 'X')
                 @ Matrix.Rotation(math.radians(roll_right_deg), 3, 'Y'))
    rest_mat = pbone.bone.matrix_local.to_3x3()
    local_rot = rest_mat.transposed() @ world_rot @ rest_mat
    pbone.rotation_mode = 'QUATERNION'
    pbone.rotation_quaternion = local_rot.to_quaternion()
    pbone.keyframe_insert(data_path='rotation_quaternion', frame=frame)


def build_groom_action(name='Groom', fps=30, duration_s=10.0):
    act = bpy.data.actions.new(name=name)
    arm_obj.animation_data_create()
    arm_obj.animation_data.action = act
    pb = arm_obj.pose.bones
    total_frames = int(duration_s * fps)

    for f in range(0, total_frames + 1, 2):
        u = f / total_frames
        tau = 2.0 * math.pi * u
        breath = math.sin(tau * 4.0)

        # Phase 1 (0.14..0.52): Gracefully lift right front paw to mouth, bow head, lick paw 3 times!
        paw_env  = bell(u, 0.14, 0.52, ramp=0.09)
        lick_env = bell(u, 0.22, 0.44, ramp=0.045)
        lick_osc = math.sin((u - 0.22) / 0.22 * 3.0 * 2.0 * math.pi) * lick_env

        # Phase 2 (0.52..0.64): Curious poised glance slightly left + cute ear flick
        glance_env = bell(u, 0.52, 0.64, ramp=0.04)

        # Phase 3 (0.64..0.94): Both paws planted; curve gracefully right to comb shoulder/flank fur 2 times!
        flank_env = bell(u, 0.64, 0.94, ramp=0.085)
        comb_env  = bell(u, 0.72, 0.87, ramp=0.04)
        comb_osc  = math.sin((u - 0.72) / 0.15 * 2.0 * 2.0 * math.pi) * comb_env

        # Smooth natural breathing & spinal arch
        set_world_delta_rot(pb['Spine1'],
                            1.2 * breath + 4.5 * paw_env + 5.5 * flank_env,
                            2.5 * flank_env,
                            2.5 * paw_env + 10.0 * flank_env, f)
        set_world_delta_rot(pb['Spine2'],
                            1.6 * breath + 6.5 * paw_env + 7.5 * flank_env,
                            4.0 * flank_env,
                            3.5 * paw_env + 16.0 * flank_env, f)

        # Neck & Head: bow smoothly DOWN (+pitch) to lick raised paw, or curve around to comb shoulder fur!
        set_world_delta_rot(pb['Neck'],
                            1.5 * breath + 17.5 * paw_env + 4.5 * lick_osc + 21.0 * flank_env + 4.0 * comb_osc - 3.5 * glance_env,
                            3.0 * paw_env + 11.0 * flank_env - 4.0 * glance_env,
                            4.0 * paw_env + 34.0 * flank_env - 11.0 * glance_env, f)
        set_world_delta_rot(pb['Head'],
                            1.2 * math.sin(tau * 2.0) + 16.5 * paw_env + 6.5 * lick_osc + 20.0 * flank_env + 5.5 * comb_osc - 3.5 * glance_env,
                            5.5 * paw_env + 13.0 * flank_env - 6.0 * glance_env,
                            4.0 * paw_env + 28.0 * flank_env - 13.0 * glance_env + 4.0 * math.sin(tau) * (1.0 - paw_env - flank_env), f)

        # Expressive alert ears: gentle swivel & soft fold-back while grooming
        ear_flick = bell(u, 0.55, 0.60, ramp=0.015) * math.sin((u - 0.55) * 140.0)
        fold = (paw_env + flank_env) * 9.0
        set_world_delta_rot(pb['Ear_L'], -fold, -5.0 * ear_flick, -5.0 * glance_env, f)
        set_world_delta_rot(pb['Ear_R'], -fold,  7.0 * ear_flick,  5.0 * glance_env, f)

        # Right Front Leg: planted (0°) in rest & flank-groom; lifts smoothly forward & up (-pitch) right to mouth!
        set_world_delta_rot(pb['UpperArm_R'],
                            -62.0 * paw_env - 3.0 * lick_osc,
                            -4.0 * paw_env,
                            -8.0 * paw_env, f)
        set_world_delta_rot(pb['ForeArm_R'],
                            -46.0 * paw_env - 5.0 * lick_osc,
                            -4.0 * paw_env,
                            -6.0 * paw_env, f)
        set_world_delta_rot(pb['Paw_R'],
                            28.0 * paw_env + 8.0 * lick_osc,
                            -6.0 * paw_env,
                            -4.0 * paw_env, f)

        # Left Front Leg stays naturally planted on cobblestones
        set_world_delta_rot(pb['UpperArm_L'], -0.8 * breath, 0.0, 0.0, f)
        set_world_delta_rot(pb['ForeArm_L'],   0.8 * breath, 0.0, 0.0, f)
        set_world_delta_rot(pb['Paw_L'],       0.0,          0.0, 0.0, f)

        # Traveling gentle lazy tail wave along Tail1..Tail5
        for ti, tname in enumerate(('Tail1', 'Tail2', 'Tail3', 'Tail4', 'Tail5')):
            lag = ti * 0.55
            amp = 1.8 + ti * 1.8
            yaw = amp * math.sin(tau * 2.0 - lag) + (2.5 if ti >= 2 else 0.8) * flank_env
            pitch = (0.6 + ti * 0.45) * math.cos(tau * 2.0 - lag)
            set_world_delta_rot(pb[tname], pitch, 0.0, yaw, f)

    track = arm_obj.animation_data.nla_tracks.new()
    track.name = name
    strip = track.strips.new(name, 0, act)
    strip.action_frame_end = total_frames
    return act


def build_idle_action(name='IdleAlert', fps=30, duration_s=5.0):
    act = bpy.data.actions.new(name=name)
    arm_obj.animation_data.action = act
    pb = arm_obj.pose.bones
    total_frames = int(duration_s * fps)

    for f in range(0, total_frames + 1, 2):
        u = f / total_frames
        tau = 2.0 * math.pi * u
        breath = math.sin(tau * 2.0)
        scan = math.sin(tau)

        set_world_delta_rot(pb['Spine1'], 1.2 * breath, 0.0, 0.0, f)
        set_world_delta_rot(pb['Spine2'], 1.5 * breath, 0.0, 2.0 * scan, f)
        set_world_delta_rot(pb['Neck'],   1.5 * breath - 2.0 * math.cos(tau), 3.0 * scan, 8.0 * scan, f)
        set_world_delta_rot(pb['Head'],  -2.2 * math.sin(tau * 2.0), 5.0 * scan, 12.0 * scan, f)
        set_world_delta_rot(pb['Ear_L'],  4.0 * math.sin(tau * 3.0), -3.0 * scan, 0.0, f)
        set_world_delta_rot(pb['Ear_R'], -4.0 * math.cos(tau * 3.0),  3.0 * scan, 0.0, f)
        # Both front legs remain symmetrically planted on ground!
        set_world_delta_rot(pb['UpperArm_R'], -0.8 * breath, 0.0, 0.0, f)
        set_world_delta_rot(pb['ForeArm_R'],   0.8 * breath, 0.0, 0.0, f)
        set_world_delta_rot(pb['Paw_R'],       0.0,          0.0, 0.0, f)
        set_world_delta_rot(pb['UpperArm_L'], -0.8 * breath, 0.0, 0.0, f)
        set_world_delta_rot(pb['ForeArm_L'],   0.8 * breath, 0.0, 0.0, f)
        set_world_delta_rot(pb['Paw_L'],       0.0,          0.0, 0.0, f)
        for ti, tname in enumerate(('Tail1', 'Tail2', 'Tail3', 'Tail4', 'Tail5')):
            lag = ti * 0.5
            set_world_delta_rot(pb[tname], (0.6 + ti * 0.45) * math.cos(tau - lag), 0.0, (1.8 + ti * 1.6) * math.sin(tau - lag), f)

    track = arm_obj.animation_data.nla_tracks.new()
    track.name = name
    strip = track.strips.new(name, 0, act)
    strip.action_frame_end = total_frames
    return act


scene.render.fps = 30
build_groom_action('Groom', fps=30, duration_s=10.0)
build_idle_action('IdleAlert', fps=30, duration_s=5.0)
arm_obj.animation_data.action = None

# Triangulate cleanly before export (preserving Armature modifier!)
for o in [fox_body] + head_detail_objs:
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    tri = o.modifiers.new('Triangulate', 'TRIANGULATE')
    while o.modifiers[0] != tri:
        bpy.ops.object.modifier_move_up(modifier=tri.name)
    bpy.ops.object.modifier_apply(modifier=tri.name)
    o.data.validate(clean_customdata=False)

bpy.ops.object.select_all(action='DESELECT')
export_objs = [arm_obj, fox_body] + head_detail_objs
for o in export_objs:
    o.select_set(True)

res = bpy.ops.export_scene.gltf(
    filepath=str(OUT_GLB),
    export_format='GLB',
    use_selection=True,
    export_yup=True,
    export_apply=False,
    export_skins=True,
    export_animations=True,
    export_animation_mode='NLA_TRACKS',
    export_tangents=True,
    export_extras=False,
    export_cameras=False,
    export_image_format='JPEG',
    export_jpeg_quality=88,
)
assert 'FINISHED' in res

total_tris = sum(len(o.data.polygons) for o in export_objs if o.type == 'MESH')
print(f"[Export] Saved {OUT_GLB} ({OUT_GLB.stat().st_size / 1024:.1f} KB, {total_tris} tris, {len(bone_specs)} bones, 2 clips)")
bpy.ops.wm.save_as_mainfile(filepath=str(ART_DIR / 'fox_groom.blend'))

# Render 3 full-body + pose close-up previews in Cycles for immediate visual audit!
scene.render.engine = 'CYCLES'
scene.cycles.device = 'CPU'
scene.cycles.samples = 24
scene.cycles.use_denoising = False
scene.render.resolution_x = 640
scene.render.resolution_y = 640
world = bpy.data.worlds.new('PreviewWorld')
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes['Background']
bg.inputs[0].default_value = (0.14, 0.16, 0.22, 1.0)
bg.inputs[1].default_value = 0.85

sun_d = bpy.data.lights.new('Sun', type='SUN')
sun_d.energy = 3.2
sun_d.color = (1.0, 0.88, 0.72)
sun_o = bpy.data.objects.new('Sun', sun_d)
bpy.context.collection.objects.link(sun_o)
sun_o.rotation_euler = Euler((math.radians(52), math.radians(15), math.radians(-35)))

cam_d = bpy.data.cameras.new('PreviewCam')
cam_d.lens = 50
cam_o = bpy.data.objects.new('PreviewCam', cam_d)
bpy.context.collection.objects.link(cam_o)
scene.camera = cam_o

def snap_preview(pos, target, frame, fname):
    scene.frame_set(frame)
    cam_o.location = Vector(pos)
    cam_o.rotation_euler = (Vector(target) - Vector(pos)).to_track_quat('-Z', 'Y').to_euler()
    scene.render.filepath = str(ART_DIR / fname)
    bpy.ops.render.render(write_still=True)

arm_obj.animation_data.action = bpy.data.actions['Groom']
snap_preview((0.58, -0.94, 0.42), (-0.02, -0.02, 0.27), 0,   'preview_rest_34.png')
snap_preview((0.52, -0.86, 0.40), ( 0.00, -0.10, 0.28), 96,  'preview_groom_paw.png')
snap_preview((0.64, -0.74, 0.42), ( 0.02, -0.04, 0.27), 238, 'preview_groom_flank.png')
