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
    ('1_entrance', (0,2.45,-14.8), (0,2.05,2)),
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

# Closed solids are collected by stone finish. Coordinates are always in engine metres.
import bmesh
from collections import defaultdict
from math import sin, cos, pi
palette = {
    'ashlar': (.46,.43,.39), 'trim': (.68,.65,.60), 'paver': (.42,.41,.39),
    'inset': (.23,.23,.235), 'border': (.34,.32,.30), 'bronze': (.12,.11,.10),
    'pool': (.18,.235,.25), 'glow': (.9,.67,.32),
}
parts = defaultdict(lambda: ([], []))

def solid(points, polys, mat):
    verts, faces = parts[mat]
    n = len(verts)
    verts.extend((x,-z,y) for x,y,z in points)
    faces.extend(tuple(n+i for i in f) for f in polys)

def prism(poly, depth, mat, across=False):
    # A polygon in the wall plane, extruded along its normal.
    n = len(poly)
    pts = [(u,y,d) if not across else (d,y,u) for d in depth for u,y in poly]
    fs = [tuple(range(n)),tuple(range(n,2*n))]
    fs += [(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
    solid(pts,fs,mat)

def box(x,y,z,w,h,d,mat='ashlar'):
    prism([(x-w/2,y-h/2),(x+w/2,y-h/2),(x+w/2,y+h/2),(x-w/2,y+h/2)],
          (z-d/2,z+d/2),mat)

def lathe(x,z,profile,mat='trim',n=32):
    # Each pair in the profile is (height, radius).
    pts = [(x+r*cos(2*pi*i/n),y,z+r*sin(2*pi*i/n)) for y,r in profile for i in range(n)]
    end = len(pts)-n
    fs = [tuple(range(n)),tuple(range(end,end+n))]
    for j in range(0,end,n):
        for i in range(n):
            a,b = j+i,j+(i+1)%n
            fs.append((a,b,b+n,a+n))
    solid(pts,fs,mat)

def ring(x,z,ri,ro,y,h,mat='trim',n=48):
    pts = [(x+r*cos(2*pi*i/n),v,z+r*sin(2*pi*i/n))
           for r,v in [(ri,y),(ro,y),(ro,y+h),(ri,y+h)] for i in range(n)]
    fs = []
    for k in range(4):
        for i in range(n):
            j=(i+1)%n
            a,b=k*n,((k+1)%4)*n
            fs.append((a+i,a+j,b+j,b+i))
    solid(pts,fs,mat)

def arch(u,d,span,spring,rise,top,depth,across=False,band=.21):
    # Build spandrels down to the intrados and separate voussoirs with a keystone.
    def xy(angle, trim=0):
        return (u+(span/2+trim)*cos(angle),spring+(rise+trim)*sin(angle))
    half=depth/2
    curve=[xy(pi*i/32) for i in range(33)]
    for a,b in zip(curve,curve[1:]):
        prism([a,b,(b[0],top),(a[0],top)],(d-half,d+half),'ashlar',across)
    for i in range(17):
        a,b = i*pi/17+.002, (i+1)*pi/17-.002
        w = band*(1.36 if i==8 else 1)
        outer=half+(.115 if i==8 else .066)
        prism([xy(a,-.014),xy(b,-.014),xy(b,w),xy(a,w)],(d-outer,d+outer),'trim',across)

def column(x,z):
    box(x,.13,z,.88,.26,.88,'border')
    box(x,.315,z,.77,.11,.77,'trim')
    lathe(x,z,[(.37,.36),(.47,.36),(.52,.305),(.59,.295),(.66,.258),
               (3.02,.215),(3.08,.26),(3.15,.26),(3.17,.225),(3.32,.34),(3.39,.34)],'trim',16)
    box(x,3.445,z,.74,.12,.74,'border')
    box(x,3.55,z,.87,.10,.87,'trim')

# Shallow mortar bedding (-0.004m top) and broad paving courses to avoid sub-pixel dark slits.
box(0,-.134,0,19.6,.26,34,'border')
for row in range(-15,15):
    for col in range(-5,5):
        box((col+.5)*1.2,-.035,(row+.5)*.8,1.188,.07,.788,'paver')
for side in (-1,1):
    x=side*6
    box(7.67*side,.005,0,3.35,.08,24,'border')
    box(5.77*side,.015,0,.24,.035,24,'trim')
    for i in range(7):
        z=(i-3)*3.6
        column(x,z)
        box(side*9.18,2.83,z,.50,5.66,.65)
        box(side*9.18,.32,z,.66,.64,.82,'trim')
        box(side*9.18,3.5,z,.68,.2,.79,'trim')
    for i in range(6):
        z=(i-2.5)*3.6
        arch(z,x,3.6,3.6,1.2,5.55,.48,True)
        # Open western clerestory, recessed panels on the opposite wall.
        arch(z,side*9.18,3.6,3.6,1.24,5.65,.35,True)
        box(side*9.18,.5,z,.38,1,3.6)
        box(side*9.18,1.045,z,.51,.09,3.6,'trim')
        if side>0:
            box(9.38,2.95,z,.22,4.1,3.6,'border')
        box(side*7.6,5.5,z,3.15,.2,.14,'trim')
    for y,w,h,mat in [(5.34,.56,.11,'trim'),(5.54,.69,.14,'border'),(5.73,.82,.24,'trim'),(5.925,.97,.15,'trim')]:
        box(x,y,0,w,h,22.1,mat)
    box(side*7.62,5.77,0,3.56,.34,23.9)
    for i in range(13):
        z=(i-6)*1.8
        box(x,6.24,z,.32,.53,.32,'trim')
    box(x,6.54,0,.34,.11,21.96,'trim')
    box(x,6.2,0,.17,.42,21.9,'border')

# Southern entrance and northern end facade. A tiered arcade frames the central niche.
arch(0,-12,3,2.7,1.5,6,.64,band=.31)
for side in (-1,1):
    box(side*5.5,3,-12,8,6,.64)
    box(side*1.82,1.35,-12,.63,2.7,1.02,'trim')
    box(side*1.86,2.61,-12,.82,.18,1.21,'border')
    box(side*1.86,.28,-12,.77,.56,1.16,'border')
    box(side*6,2.88,-11.44,.5,5.76,1.16)
    box(side*6,2.88,11.44,.5,5.76,1.16)
    for u in [3.5,6.95]:
        box(side*u,2.65,-11.62,.35,5.3,.34,'trim')
    # Raised side benches along the end wall.
    for i in [3.35,6.85]:
        box(side*i,.29,10.35,2.5,.55,.65,'ashlar')
        box(side*i,.6,10.35,2.7,.12,.79,'trim')
box(0,5.9,-12,19,.28,1.04,'trim')
box(0,3.50,12.23,19.4,7,.46,'ashlar')
for u in [-7.2,-3.6,0,3.6,7.2]:
    arch(u,11.55,3.6,3.6,1.36,5.65,.48)
    box(u,1.7,11.958,2.52,3.4,.1,'border')
    box(u,1.56,11.882,2.15,3.12,.1,'inset')
    for i in range(-3,4):
        box(u+i*.26,1.48,11.801,.048,2.96,.08,'bronze')
    box(u,3.13,11.823,2.3,.09,.18,'trim')
for i in range(6):
    column(i*3.6-9,11.53)
box(0,5.74,11.7,19.55,.22,.98,'trim')
box(0,6.31,11.84,19.4,.93,.55,'border')
box(0,6.93,11.77,19.65,.20,.84,'trim')
for i in range(-10,11):
    box(i*.91,6.28,11.49,.58,.56,.19,'ashlar')
for j in range(3):
    box(0,.075+j*.15,10.7+j*.27,4.4-j*.28,.15,2.5-j*.54,'trim')
# Radial paving and a circular, stepped basin with two shallow scalloped tiers.
ring(0,2,1.79,2.04,.003,.018,'border')
ring(0,2,2.05,2.13,.003,.018)
ring(0,2,3.56,3.71,.003,.018,'border')
lathe(0,2,[(0,1.75),(.12,1.75),(.15,1.59),(.23,1.59)],'border',48)
ring(0,2,1.32,1.48,.23,.34)
ring(0,2,1.29,1.55,.56,.095,'trim')
ring(0,2,1.47,1.52,.29,.08,'border')
lathe(0,2,[(.24,1.32),(.54,1.32)],'pool',48)
lathe(0,2,[(.5,.49),(.62,.49),(.7,.34),(.9,.22),(1.05,.25),(1.12,.42),
           (1.25,.78),(1.32,.87),(1.4,.87),(1.43,.8)],'trim',48)
lathe(0,2,[(1.43,.22),(1.5,.25),(1.57,.15),(1.84,.12),(1.91,.23),
           (2.04,.48),(2.10,.52),(2.16,.52),(2.19,.44)],'trim')
lathe(0,2,[(2.19,.09),(2.25,.13),(2.36,.17),(2.48,.115),(2.54,.025)],'border')
for x in [-1,1]:
    for z in [-7.2,3.6]:
        box(5.64*x,2.13,z,.51,.08,.10,'bronze')
        lathe(5.43*x,z,[(2.12,.17),(2.16,.20),(2.2,.145)],'bronze',8)
        lathe(5.43*x,z,[(2.2,.125),(2.59,.156)],'glow',8)
        lathe(5.43*x,z,[(2.59,.215),(2.65,.2),(2.8,.035)],'bronze',8)
        for a in range(4):
            box(5.43*x+.13*cos(a*pi/2),2.4,z+.13*sin(a*pi/2),.023,.4,.023,'bronze')

for name,(verts,faces) in parts.items():
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    bsdf=next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value=(*palette[name],1)
    bsdf.inputs['Roughness'].default_value=.78 if name!='pool' else .21
    if name=='glow':
        bsdf.inputs['Emission Color'].default_value=(1,.45,.10,1)
        bsdf.inputs['Emission Strength'].default_value=3
    mesh.materials.append(mat)
    if name in ('trim','border','bronze'):
        bevel=obj.modifiers.new('Edge highlights','BEVEL')
        bevel.width=.012 if name!='bronze' else .003
        bevel.segments=2
        bevel.limit_method='ANGLE'
        bevel.angle_limit=.65
        bevel.harden_normals=True
    obj.select_set(True)
export('courtyard_static')
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / 'art_src/courtyard.blend'))
