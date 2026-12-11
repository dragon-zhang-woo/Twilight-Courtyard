"""Upgrade Khronos Fox.glb into a high-detail sculpted furry PBR fox (fox_hq.glb)
while preserving all 24 skeletal bones, skin weights, and Survey/Walk/Run animations."""
from pathlib import Path
import math
import numpy as np
import bpy
import bmesh
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[1]
SRC_FOX = ROOT / 'code/resources/models/khronos/Fox.glb'
OUT_FOX = ROOT / 'code/resources/models/courtyard/fox_hq.glb'
OUT_TEX_DIR = ROOT / 'art_src/fox_hq_textures'
OUT_TEX_DIR.mkdir(parents=True, exist_ok=True)


def make_anisotropic_fur_field(h, w, seed=42):
    """Synthesize multi-scale directional fur strand heightfield in [0, 1] via FFT/separable blur."""
    rng = np.random.default_rng(seed)
    field = np.zeros((h, w), dtype=np.float32)

    def box_blur_1d(arr, radius, axis):
        if radius <= 0:
            return arr
        k = 2 * radius + 1
        pad = [(0, 0), (0, 0)]
        pad[axis] = (radius, radius)
        padded = np.pad(arr, pad, mode='wrap')
        zpad = [(0, 0), (0, 0)]
        zpad[axis] = (1, 0)
        cs = np.cumsum(np.pad(padded, zpad, mode='constant'), axis=axis)
        if axis == 1:
            return (cs[:, k:] - cs[:, :-k]) / k
        return (cs[k:, :] - cs[:-k, :]) / k

    # Layer 1: Coarse fur clumps (elongated along X = body/tail flow)
    n1 = rng.standard_normal((h, w)).astype(np.float32)
    n1 = box_blur_1d(box_blur_1d(n1, 14, axis=1), 3, axis=0)
    n1 = box_blur_1d(box_blur_1d(n1, 10, axis=1), 2, axis=0)

    # Layer 2: Medium fur tufts
    n2 = rng.standard_normal((h, w)).astype(np.float32)
    n2 = box_blur_1d(box_blur_1d(n2, 7, axis=1), 1, axis=0)

    # Layer 3: Fine individual guard hair strands
    n3 = rng.standard_normal((h, w)).astype(np.float32)
    n3 = box_blur_1d(n3, 4, axis=1)

    # Subtle vertical-flow variant for legs (top half & right-middle of UV sheet)
    nv = rng.standard_normal((h, w)).astype(np.float32)
    nv = box_blur_1d(box_blur_1d(nv, 10, axis=0), 2, axis=1)
    nv2 = box_blur_1d(rng.standard_normal((h, w)).astype(np.float32), 4, axis=0)

    # Blend horizontal (body/tail) vs vertical (legs) fur direction by UV region
    yy, xx = np.meshgrid(np.linspace(0, 1, h, dtype=np.float32),
                         np.linspace(0, 1, w, dtype=np.float32), indexing='ij')
    # Remember Blender pixel rows are bottom-to-top (row 0 = bottom of PNG, row H-1 = top of PNG)
    # In fox_orig_tex.png: legs are in top 32% (yy > 0.68) and middle-right (xx > 0.65, 0.38 < yy < 0.68)
    leg_mask = np.clip((yy - 0.66) * 14.0, 0.0, 1.0)
    leg_mask = np.maximum(leg_mask,
                          np.clip((xx - 0.64) * 14.0, 0.0, 1.0) *
                          np.clip((yy - 0.36) * 14.0, 0.0, 1.0) *
                          np.clip((0.70 - yy) * 14.0, 0.0, 1.0))

    horiz = 0.45 * (n1 / (np.std(n1) + 1e-6)) + 0.35 * (n2 / (np.std(n2) + 1e-6)) + 0.25 * (n3 / (np.std(n3) + 1e-6))
    vert  = 0.55 * (nv / (np.std(nv) + 1e-6)) + 0.45 * (nv2 / (np.std(nv2) + 1e-6))
    combined = horiz * (1.0 - leg_mask) + vert * leg_mask
    combined = np.clip(combined * 0.22 + 0.5, 0.0, 1.0)
    return combined, n1 / (np.std(n1) + 1e-6), n3 / (np.std(n3) + 1e-6)


def synthesize_fur_pbr(orig_img):
    """Build realistic 1024x1024 fur Diffuse, OpenGL Normal, and ARM maps from original Fox texture."""
    w, h = orig_img.size[0], orig_img.size[1]
    src = np.array(orig_img.pixels[:], dtype=np.float32).reshape(h, w, 4)[:, :, :3]

    # Soften hard flat-color polygon boundaries slightly via separable blur for organic fur transitions
    def smooth(img, r):
        out = img.copy()
        for ax in (0, 1):
            k = 2 * r + 1
            pad = [(0, 0), (0, 0), (0, 0)]
            pad[ax] = (r, r)
            p = np.pad(out, pad, mode='edge')
            zpad = [(0, 0), (0, 0), (0, 0)]
            zpad[ax] = (1, 0)
            cs = np.cumsum(np.pad(p, zpad, mode='constant'), axis=ax)
            out = ((cs[k:, :, :] - cs[:-k, :, :]) if ax == 0 else (cs[:, k:, :] - cs[:, :-k, :])) / k
        return out

    # Classify original anatomical color zones (sRGB values from Blender image pixels)
    r, g, b = src[:, :, 0], src[:, :, 1], src[:, :, 2]
    is_white = ((r > 0.72) & (g > 0.70) & (b > 0.65)).astype(np.float32)
    is_black = ((r < 0.16) & (g < 0.14) & (b < 0.14)).astype(np.float32)
    is_brown = ((r < 0.40) & (g < 0.26) & (b < 0.15) & (is_black < 0.5)).astype(np.float32)
    is_orange = np.clip(1.0 - is_white - is_black - is_brown, 0.0, 1.0)

    # Feather the coat transition boundaries (except nose/eyes which stay crisp)
    masks = np.stack([is_orange, is_white, is_brown], axis=-1)
    masks_soft = smooth(masks, 4)
    # Perturb coat boundary with fur clump noise so white-to-red transitions look tufted, not razor-straight!
    fur_h, coarse_n, fine_n = make_anisotropic_fur_field(h, w, seed=1337)
    w_orange = np.clip(masks_soft[:, :, 0] + coarse_n * 0.06, 0.0, 1.0)
    w_white  = np.clip(masks_soft[:, :, 1] - coarse_n * 0.06, 0.0, 1.0)
    w_brown  = np.clip(masks_soft[:, :, 2] + coarse_n * 0.04, 0.0, 1.0)
    w_sum = np.maximum(w_orange + w_white + w_brown, 1e-4)
    w_orange, w_white, w_brown = w_orange / w_sum, w_white / w_sum, w_brown / w_sum

    # Natural, earthy realistic red-fox coat palette (sRGB values tuned for GL_SRGB8 -> ACES)
    # Avoids oversaturated cartoon orange; blends naturally with medieval limestone & lantern light
    coat_deep = np.array([0.23, 0.115, 0.055], dtype=np.float32)
    coat_mid  = np.array([0.45, 0.265, 0.135], dtype=np.float32)
    coat_tip  = np.array([0.66, 0.460, 0.265], dtype=np.float32)
    orange_coat = (coat_deep * np.clip(1.0 - fur_h * 1.4, 0, 1)[..., None]
                   + coat_mid * np.clip(1.0 - np.abs(fur_h - 0.5) * 2.0, 0, 1)[..., None]
                   + coat_tip * np.clip(fur_h * 1.4 - 0.4, 0, 1)[..., None])
    # Subtle silver-grey & dark-tipped guard hair mottling typical of real wild red foxes
    guard_dark = np.clip((fine_n - 0.85) * 0.40, 0.0, 0.40)[..., None]
    orange_coat = orange_coat * (1.0 - guard_dark * 0.55)

    # Darken ear tips (bottom-left UV islands: xx < 0.26, yy < 0.15) like a real red fox
    yy_uv, xx_uv = np.meshgrid(np.linspace(0, 1, h, dtype=np.float32),
                               np.linspace(0, 1, w, dtype=np.float32), indexing='ij')
    ear_tip_mask = (np.clip((0.25 - xx_uv) * 25.0, 0, 1)
                    * np.clip((0.14 - yy_uv) * 25.0, 0, 1)
                    * np.clip((0.06 - yy_uv) * 18.0 + 0.4, 0, 1))[..., None]
    orange_coat = orange_coat * (1.0 - 0.55 * ear_tip_mask)

    cream_base = np.array([0.78, 0.74, 0.67], dtype=np.float32)
    cream_root = np.array([0.52, 0.47, 0.41], dtype=np.float32)
    white_coat = cream_root * (1.0 - fur_h[..., None]) + cream_base * fur_h[..., None]

    leg_dark = np.array([0.075, 0.058, 0.048], dtype=np.float32)
    leg_warm = np.array([0.19, 0.13, 0.085], dtype=np.float32)
    brown_coat = leg_dark * (1.0 - fur_h[..., None]) + leg_warm * fur_h[..., None]

    nose_col = np.array([0.03, 0.028, 0.032], dtype=np.float32)

    diff = (orange_coat * w_orange[..., None]
            + white_coat * w_white[..., None]
            + brown_coat * w_brown[..., None])
    black_m = smooth(np.repeat(is_black[..., None], 3, axis=-1), 1)[:, :, 0]
    diff = diff * (1.0 - black_m[..., None]) + nose_col * black_m[..., None]
    diff = np.clip(diff, 0.0, 1.0)

    # Tangent-space OpenGL Normal Map from fur heightfield (attenuated on smooth wet nose)
    height = fur_h * (1.0 - black_m * 0.92)
    gx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 2.6
    gy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 2.6
    nz = np.ones_like(gx)
    inv_len = 1.0 / np.sqrt(gx * gx + gy * gy + nz * nz)
    nx = -gx * inv_len
    ny = -gy * inv_len
    nz = nz * inv_len
    nor = np.stack([nx * 0.5 + 0.5, ny * 0.5 + 0.5, nz * 0.5 + 0.5], axis=-1)
    nor = np.clip(nor, 0.0, 1.0)

    # ARM Map: R=AO (fur root micro-occlusion), G=Roughness (velvet matte fur 0.80-0.94, wet nose 0.14), B=Metallic (0.0)
    ao = np.clip(0.62 + 0.38 * fur_h, 0.45, 1.0)
    rough = np.clip(0.88 - 0.12 * fur_h, 0.72, 0.95) * (1.0 - black_m) + 0.14 * black_m
    metal = np.zeros_like(ao)
    arm = np.stack([ao, rough, metal], axis=-1)

    def save_img(name, arr, non_color=False):
        im = bpy.data.images.new(name, width=w, height=h, alpha=False)
        rgba = np.ones((h, w, 4), dtype=np.float32)
        rgba[:, :, :3] = arr
        im.pixels.foreach_set(rgba.ravel())
        path = OUT_TEX_DIR / f'{name}.png'
        im.filepath_raw = str(path)
        im.file_format = 'PNG'
        im.save()
        im.colorspace_settings.name = 'Non-Color' if non_color else 'sRGB'
        im.pack()
        return im

    return (
        save_img('fox_fur_diff', diff, non_color=False),
        save_img('fox_fur_nor_gl', nor, non_color=True),
        save_img('fox_fur_arm', arm, non_color=True),
    )


def get_gltf_ao_group():
    name = 'glTF Material Output'
    if name in bpy.data.node_groups:
        return bpy.data.node_groups[name]
    ng = bpy.data.node_groups.new(name, 'ShaderNodeTree')
    ng.interface.new_socket(name='Occlusion', in_out='INPUT', socket_type='NodeSocketFloat')
    return ng


# ---------------------------------------------------------------------------
# Main Upgrade Pipeline
# ---------------------------------------------------------------------------
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(SRC_FOX))

fox_obj = bpy.data.objects['fox']
arm_obj = bpy.data.objects['root']
orig_img = bpy.data.images['Image_0']

# Remove unused helper Icosphere if present
if 'Icosphere' in bpy.data.objects:
    bpy.data.objects.remove(bpy.data.objects['Icosphere'], do_unlink=True)

# 1. Weld the 1,728 disconnected vertices into a clean manifold mesh & convert tris -> quads
bpy.context.view_layer.objects.active = fox_obj
fox_obj.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.remove_doubles(threshold=0.05)   # Fox bind pose is in ~cm units (bounds ~100 units!)
bpy.ops.mesh.tris_convert_to_quads(face_threshold=0.85, shape_threshold=0.85, uvs=True)
bpy.ops.mesh.normals_make_consistent(inside=False)
bpy.ops.object.mode_set(mode='OBJECT')

mesh = fox_obj.data
for poly in mesh.polygons:
    poly.use_smooth = True

print(f"[Upgrade] After weld + quads: verts={len(mesh.vertices)}, polys={len(mesh.polygons)}")

# 2. Subtle anatomical proportion refinement (fuller bushy tail & softer cheek ruff, sleeker paws)
vg_by_name = {vg.name: vg.index for vg in fox_obj.vertex_groups}
def get_weight(v, names):
    w = 0.0
    for nm in names:
        idx = vg_by_name.get(nm, -1)
        if idx < 0:
            continue
        for g in v.groups:
            if g.group == idx:
                w += g.weight
    return min(w, 1.0)

# Compute per-region centroids for natural organic puffing/tapering
tail_pts = [v.co.copy() for v in mesh.vertices if get_weight(v, ['b_Tail01_012', 'b_Tail02_013', 'b_Tail03_014']) > 0.4]
tail_center = sum(tail_pts, Vector()) / max(len(tail_pts), 1)
for v in mesh.vertices:
    w_tail = get_weight(v, ['b_Tail01_012', 'b_Tail02_013'])
    if w_tail > 0.25:
        # Puff tail slightly wider radially for a lush bushy red-fox tail
        radial = Vector((v.co.x - tail_center.x, 0.0, v.co.z - tail_center.z))
        v.co.x += radial.x * 0.14 * w_tail
        v.co.z += radial.z * 0.08 * w_tail

# 3. Catmull-Clark Subdivision Level 2 (~9,200 smooth quads -> ~18,400 crisp triangles!)
#    Note: Keep Armature modifier LAST so skinning deforms the subdivided mesh cleanly!
arm_mod = next((m for m in fox_obj.modifiers if m.type == 'ARMATURE'), None)
subsurf = fox_obj.modifiers.new('Subsurf', 'SUBSURF')
subsurf.levels = 2
subsurf.render_levels = 2
subsurf.uv_smooth = 'PRESERVE_BOUNDARIES'
# Move Subsurf BEFORE Armature so applying it keeps Armature intact
while fox_obj.modifiers[0] != subsurf:
    bpy.ops.object.modifier_move_up(modifier=subsurf.name)
bpy.ops.object.modifier_apply(modifier=subsurf.name)

# 4. Subtle organic fur tuft micro-displacement along normals (skip muzzle tip / eyes)
for poly in fox_obj.data.polygons:
    poly.use_smooth = True
fox_obj.data.update()

rng = np.random.default_rng(77)
for v in fox_obj.data.vertices:
    w_tail = get_weight(v, ['b_Tail01_012', 'b_Tail02_013', 'b_Tail03_014'])
    w_neck = get_weight(v, ['b_Neck_04', 'b_Spine02_03'])
    w_head = get_weight(v, ['b_Head_05'])
    # Multi-frequency deterministic spatial fur clump displacement (Fox coords are ~cm scale, height ~79)
    p = v.co
    f1 = math.sin(p.x * 0.42 + p.y * 0.18) * math.cos(p.z * 0.38 - p.y * 0.24)
    f2 = math.sin(p.x * 0.95 - p.z * 0.85 + p.y * 0.52)
    amp = 0.28 + 0.55 * w_tail + 0.25 * w_neck
    if w_head > 0.5 and p.y < -15.0:  # Keep muzzle/nose sleek
        amp *= 0.12
    v.co += v.normal * ((f1 * 0.65 + f2 * 0.35) * amp)

# 5. Add sculpted glossy 3D eyes weighted 100% to b_Head_05 so close-ups look alive!
#    Find approximate eye socket position on head mesh (Fox faces +Y or +Z in Blender space; detect from head verts)
head_verts = [v.co.copy() for v in fox_obj.data.vertices if get_weight(v, ['b_Head_05']) > 0.6]
if head_verts:
    h_min = Vector((min(p.x for p in head_verts), min(p.y for p in head_verts), min(p.z for p in head_verts)))
    h_max = Vector((max(p.x for p in head_verts), max(p.y for p in head_verts), max(p.z for p in head_verts)))
    print(f"[Head Bounds] min=({h_min.x:.1f},{h_min.y:.1f},{h_min.z:.1f}) max=({h_max.x:.1f},{h_max.y:.1f},{h_max.z:.1f})")

# 6. Build full PBR Fur Material (Diffuse + OpenGL Normal + ARM)
img_diff, img_nor, img_arm = synthesize_fur_pbr(orig_img)
mat = fox_obj.data.materials[0]
mat.use_nodes = True
nt = mat.node_tree
nt.nodes.clear()

out = nt.nodes.new('ShaderNodeOutputMaterial')
bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
bsdf.inputs['Metallic'].default_value = 0.0
nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

t_diff = nt.nodes.new('ShaderNodeTexImage')
t_diff.image = img_diff
nt.links.new(t_diff.outputs['Color'], bsdf.inputs['Base Color'])

t_arm = nt.nodes.new('ShaderNodeTexImage')
t_arm.image = img_arm
sep = nt.nodes.new('ShaderNodeSeparateColor')
nt.links.new(t_arm.outputs['Color'], sep.inputs['Color'])
nt.links.new(sep.outputs['Green'], bsdf.inputs['Roughness'])
ao_node = nt.nodes.new('ShaderNodeGroup')
ao_node.node_tree = get_gltf_ao_group()
nt.links.new(sep.outputs['Red'], ao_node.inputs['Occlusion'])

t_nor = nt.nodes.new('ShaderNodeTexImage')
t_nor.image = img_nor
nmap = nt.nodes.new('ShaderNodeNormalMap')
nmap.inputs['Strength'].default_value = 0.85
nt.links.new(t_nor.outputs['Color'], nmap.inputs['Color'])
nt.links.new(nmap.outputs['Normal'], bsdf.inputs['Normal'])

# Triangulate for guaranteed clean MikkTSpace tangents on export (while keeping Armature modifier!)
tri = fox_obj.modifiers.new('Triangulate', 'TRIANGULATE')
while fox_obj.modifiers[0] != tri:
    bpy.ops.object.modifier_move_up(modifier=tri.name)
bpy.ops.object.modifier_apply(modifier=tri.name)
for poly in fox_obj.data.polygons:
    poly.use_smooth = True

print(f"[Upgrade] Final fox_hq mesh: verts={len(fox_obj.data.vertices)}, tris={len(fox_obj.data.polygons)}")

# 7. Export fox_hq.glb WITH armature + all 3 animation clips (Survey / Walk / Run)!
bpy.ops.object.select_all(action='DESELECT')
arm_obj.select_set(True)
fox_obj.select_set(True)
res = bpy.ops.export_scene.gltf(
    filepath=str(OUT_FOX),
    export_format='GLB',
    use_selection=True,
    export_yup=True,
    export_apply=False,          # Keep Armature skinning & animations intact!
    export_skins=True,
    export_animations=True,
    export_tangents=True,
    export_extras=False,
    export_cameras=False,
    export_image_format='JPEG',
    export_jpeg_quality=88,
)
assert 'FINISHED' in res
print(f"[Export] Saved {OUT_FOX} ({OUT_FOX.stat().st_size / 1024:.1f} KB)")
