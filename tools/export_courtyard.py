"""Generate the Gate 1 blockout and independent transform-only glTF in Blender 4.5."""
from pathlib import Path
import math
import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'code/resources/models/courtyard'
OUT.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
# Convert engine Y-up coordinates into Blender Z-up before exporting with +Y up.
to_blender = Matrix.Rotation(math.pi / 2, 4, 'X')
def marker(name, point, aim=None):
    item = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(item)
    item.location = to_blender @ Vector(point)
    if aim:
        rot = (Vector(aim) - Vector(point)).to_track_quat('-Z', 'Y').to_matrix().to_4x4()
        item.rotation_euler = (to_blender @ rot @ to_blender.inverted()).to_euler()
    item.empty_display_size = .18
    item.select_set(True)

def export(stem):
    result = bpy.ops.export_scene.gltf(filepath=str(OUT / (stem+'.glb')), export_format='GLB',
        use_selection=True, export_yup=True, export_apply=True, export_tangents=True,
        export_extras=False, export_animations=False, export_cameras=False)
    assert 'FINISHED' in result

views = [
    ('1_entrance', (0,1.62,-13.9), (0,2.05,2)),
    ('2_fountain', (-3.8,1.65,-2.5), (0,1.1,2)),
    ('3_arcade', (7.55,1.58,-9.3), (6.5,2,6)),
    ('4_lamps', (-4.7,2.4,8.7), (1,1.85,0)),
    ('5_path', (3.8,.84,5.9), (-1,1.18,1)),
]
for name, pos, target in views:
    marker('CAM_'+name, pos, target)
for side, x in [('W',-1), ('E',1)]:
    for i,z in [(2,-7.2),(5,3.6)]:
        pos = (5.43*x,2.4,z)
        marker(f'LIGHT_sconce_{side}{i}', pos)
        marker(f'EMBER_sconce_{side}{i}', pos)
for i in range(12):
    t = i*math.pi/6
    p = (3.05*math.sin(t),0,2+3.05*math.cos(t))
    marker(f'PATH_fox_{i:02}', p)
    if i in [1,5,9]:
        marker(f'STOP_fox_{i:02}', p)
export('courtyard_markers')
bpy.ops.object.select_all(action='DESELECT')
