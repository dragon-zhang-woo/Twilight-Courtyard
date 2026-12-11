"""Inspect and prepare Poly Haven CC0 glTF props for runtime courtyard use in Blender 4.5."""
from pathlib import Path
import math
import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[1]
DL = ROOT / 'art_src/downloads/models'
OUT = ROOT / 'code/resources/models/courtyard'
OUT.mkdir(parents=True, exist_ok=True)


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def mesh_bounds(objs):
    lo = Vector((1e9, 1e9, 1e9))
    hi = Vector((-1e9, -1e9, -1e9))
    tris = 0
    for obj in objs:
        if obj.type != 'MESH':
            continue
        tris += sum(max(len(p.vertices) - 2, 0) for p in obj.data.polygons)
        for corner in obj.bound_box:
            w = obj.matrix_world @ Vector(corner)
            lo.x, lo.y, lo.z = min(lo.x, w.x), min(lo.y, w.y), min(lo.z, w.z)
            hi.x, hi.y, hi.z = max(hi.x, w.x), max(hi.y, w.y), max(hi.z, w.z)
    return lo, hi, tris


def export_glb(name, objs):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    res = bpy.ops.export_scene.gltf(
        filepath=str(OUT / f'{name}.glb'),
        export_format='GLB',
        use_selection=True,
        export_yup=True,
        export_apply=True,
        export_tangents=True,
        export_extras=False,
        export_animations=False,
        export_cameras=False,
        export_image_format='JPEG',
        export_jpeg_quality=88,
    )
    assert 'FINISHED' in res


def clear_parents_keep_transform(objs):
    for o in objs:
        if o.parent:
            m = o.matrix_world.copy()
            o.parent = None
            o.matrix_world = m


def shift_and_scale(objs, scale, shift_vec):
    clear_parents_keep_transform(objs)
    for o in objs:
        if o.type != 'MESH':
            continue
        o.location = (o.location + shift_vec) * scale
        o.scale = o.scale * scale
    bpy.context.view_layer.update()


# ---------------------------------------------------------------------------
# 1. Lantern_01 -> lantern.glb (centered on glowing glass core at origin!)
# ---------------------------------------------------------------------------
reset_scene()
bpy.ops.import_scene.gltf(filepath=str(DL / 'Lantern_01/Lantern_01_1k.gltf'))
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
lo, hi, tris = mesh_bounds(meshes)
ext = hi - lo
print(f"[Inspect] Lantern_01: meshes={len(meshes)}, tris={tris}, size=({ext.x:.3f}, {ext.y:.3f}, {ext.z:.3f}), z=[{lo.z:.3f},{hi.z:.3f}]")

# Center XY at 0 and place glass core (approx 45% height) at Z=0 so point light aligns with wick
glass_objs = [o for o in meshes if 'glass' in o.name.lower()]
if glass_objs:
    glo, ghi, _ = mesh_bounds(glass_objs)
    core = (glo + ghi) * 0.5
else:
    core = Vector(((lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, lo.z + ext.z * 0.45))

target_h = 0.52  # 52 cm medieval wrought-brass lantern
s = target_h / max(ext.z, 1e-4)
shift_and_scale(meshes, s, -core)

# Light decimation on high-poly brass shell keeps 14 instanced lanterns fast while preserving silhouette
for o in meshes:
    if 'glass' not in o.name.lower():
        dec = o.modifiers.new('Optimize', 'DECIMATE')
        dec.ratio = 0.50

# Convert glass material to warm glowing frosted glass so deferred PBR + Bloom looks authentic
for mat in bpy.data.materials:
    if 'glass' in mat.name.lower():
        mat.use_nodes = True
        mat.blend_method = 'OPAQUE'
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new('ShaderNodeOutputMaterial')
        bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
        bsdf.inputs['Base Color'].default_value = (1.0, 0.78, 0.42, 1.0)
        bsdf.inputs['Roughness'].default_value = 0.25
        bsdf.inputs['Metallic'].default_value = 0.0
        bsdf.inputs['Emission Color'].default_value = (1.0, 0.52, 0.14, 1.0)
        bsdf.inputs['Emission Strength'].default_value = 3.2
        nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    else:
        # Remove transmission from brass if present
        if mat.use_nodes:
            for n in mat.node_tree.nodes:
                if n.type == 'BSDF_PRINCIPLED' and 'Transmission Weight' in n.inputs:
                    n.inputs['Transmission Weight'].default_value = 0.0

export_glb('lantern', meshes)
lo2, hi2, _ = mesh_bounds(meshes)
print(f"[Export] lantern.glb: size=({hi2.x-lo2.x:.3f}, {hi2.y-lo2.y:.3f}, {hi2.z-lo2.z:.3f}), z=[{lo2.z:.3f},{hi2.z:.3f}]")


# ---------------------------------------------------------------------------
# 2. planter_pot_clay -> planter_pot.glb (bottom at Z=0, centered XY)
# ---------------------------------------------------------------------------
reset_scene()
bpy.ops.import_scene.gltf(filepath=str(DL / 'planter_pot_clay/planter_pot_clay_1k.gltf'))
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
lo, hi, tris = mesh_bounds(meshes)
ext = hi - lo
print(f"[Inspect] planter_pot_clay: meshes={len(meshes)}, tris={tris}, size=({ext.x:.3f}, {ext.y:.3f}, {ext.z:.3f})")

target_h = 0.52
s = target_h / max(ext.z, 1e-4)
shift_and_scale(meshes, s, Vector((-(lo.x + hi.x) * 0.5, -(lo.y + hi.y) * 0.5, -lo.z)))
export_glb('planter_pot', meshes)
lo2, hi2, _ = mesh_bounds(meshes)
print(f"[Export] planter_pot.glb: size=({hi2.x-lo2.x:.3f}, {hi2.y-lo2.y:.3f}, {hi2.z-lo2.z:.3f}), z=[{lo2.z:.3f},{hi2.z:.3f}]")


# ---------------------------------------------------------------------------
# 3. fern_02 -> fern.glb (check if modeled fronds or alpha cards; cluster at origin)
# ---------------------------------------------------------------------------
reset_scene()
bpy.ops.import_scene.gltf(filepath=str(DL / 'fern_02/fern_02_1k.gltf'))
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
for o in meshes:
    olo, ohi, otris = mesh_bounds([o])
    print(f"  fern part {o.name}: tris={otris}, center=({(olo.x+ohi.x)/2:.3f},{(olo.y+ohi.y)/2:.3f}), z=[{olo.z:.3f},{ohi.z:.3f}]")
lo, hi, tris = mesh_bounds(meshes)
ext = hi - lo
print(f"[Inspect] fern_02 total: meshes={len(meshes)}, tris={tris}, size=({ext.x:.3f}, {ext.y:.3f}, {ext.z:.3f})")

# Stack the 4 fern varieties into a lush centered clump at origin with bottom at Z=0
clear_parents_keep_transform(meshes)
offsets = [(0.0, 0.0, 0.0), (0.04, 0.03, 1.3), (-0.04, 0.02, 2.7), (0.01, -0.04, 4.1)]
for idx, o in enumerate(meshes):
    olo, ohi, _ = mesh_bounds([o])
    cx, cy = (olo.x + ohi.x) * 0.5, (olo.y + ohi.y) * 0.5
    ox, oy, rot = offsets[idx % len(offsets)]
    o.location.x += -cx + ox
    o.location.y += -cy + oy
    o.location.z += -olo.z
    o.rotation_euler.z += rot
bpy.context.view_layer.update()

# Normalize overall clump height to ~0.68m
lo, hi, _ = mesh_bounds(meshes)
ext = hi - lo
s = 0.68 / max(ext.z, 1e-4)
shift_and_scale(meshes, s, Vector((-(lo.x + hi.x) * 0.5, -(lo.y + hi.y) * 0.5, -lo.z)))
export_glb('fern', meshes)
lo2, hi2, _ = mesh_bounds(meshes)
print(f"[Export] fern.glb: size=({hi2.x-lo2.x:.3f}, {hi2.y-lo2.y:.3f}, {hi2.z-lo2.z:.3f}), z=[{lo2.z:.3f},{hi2.z:.3f}]")
