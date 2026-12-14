"""Build the editable castle scene with Blender, then export its game mesh."""

import math
import random
import sys
from collections import defaultdict
from pathlib import Path

import bpy
from mathutils import Vector

ROOT = Path(sys.argv[sys.argv.index("--") + 1])
TEXTURES = ROOT / "SourceArt" / "Textures"
SOURCE = ROOT / "SourceArt" / "AshenKeep.blend"
EXPORT = ROOT / "Saved" / "CastleSource" / "SM_Castle.fbx"
rng = random.Random(1531)
sections = defaultdict(lambda: [[], [], []])


def append(section, material, vertices, faces):
    points, polygons, slots = sections[section]
    start = len(points)
    points.extend(vertices)
    polygons.extend(tuple(start + index for index in face) for face in faces)
    slots.extend([material] * len(faces))


def prism(section, material, outline, z, height, bevel=.04):
    count = len(outline)
    center = sum((Vector(point) for point in outline), Vector((0, 0))) / count
    vertices = []
    for inset, level in ((bevel,z), (0,z+bevel), (0,z+height-bevel), (bevel,z+height)):
        for x, y in outline:
            point = Vector((x, y))
            vertices.append(tuple(point + (center-point).normalized() * inset) + (level,))
    faces = [tuple(reversed(range(count)))]
    faces += [(a*count+i, a*count+(i+1)%count, (a+1)*count+(i+1)%count, (a+1)*count+i)
              for a in range(3) for i in range(count)]
    faces.append(tuple(range(3*count, 4*count)))
    append(section, material, vertices, faces)


def stone(section, material, x, y, z, width, depth, height, angle=0):
    a, b = width / 2, depth / 2
    chip = min(.22, a*.3, b*.3) * rng.uniform(.65, 1.35)
    outline = [(-a+chip,-b), (a-chip,-b), (a,-b+chip), (a,b-chip),
               (a-chip,b),(-a+chip,b),(-a,b-chip),(-a,-b+chip)]
    for index, (u, v) in enumerate(outline):
        outline[index] = (x + u*math.cos(angle) - v*math.sin(angle),
                          y + u*math.sin(angle) + v*math.cos(angle))
    prism(section, material, outline, z, height, min(.075, height*.19, depth*.16))


def elliptical(section, material, x, y, z, radius, height, sides=12):
    outline = [(x+radius*math.cos(i*math.tau/sides), y+radius*math.sin(i*math.tau/sides))
               for i in range(sides)]
    prism(section, material, outline, z, height, .04)


def arch(name, x, y, width, spring, thickness, rise=1.0):
    radius = width*.5
    for layer, extra in ((0,0), (1,.32)):
        r = radius + extra
        for index in range(19):
            a = (index+.013)*math.pi/19
            b = (index+.974)*math.pi/19
            outer = r + (.34 if layer==0 else .24)
            outline = [(y+v*math.cos(t), spring+rise*v*math.sin(t))
                       for v,t in ((r,a),(outer,a),(outer,b),(r,b))]
            verts = [(d, u, v) for d in (x-thickness*.55,x+thickness*.55) for u,v in outline]
            faces = [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
            append(name, "DressedStone", verts, faces)
        for side in (-1,1):
            for row in range(int(spring/.51)):
                stone(name, "DressedStone", x, y+side*(r+.16), row*.51, thickness+.16, .36, .49)


def gate_backing(x):
    """Close the mortar joints and corner returns while preserving the arch opening."""
    section = "Masonry backing"
    for side in (-1, 1):
        stone(section, "WallStone", x, side * 9.90, 0, .72, 11.28, 7.31)

    half_width = 4.67
    radius = 4.18
    spring = 4.35
    for step in range(48):
        left = -half_width + step * (2 * half_width / 48)
        right = -half_width + (step + 1) * (2 * half_width / 48)
        low_left = spring + 1.12 * math.sqrt(max(0, radius**2 - left**2))
        low_right = spring + 1.12 * math.sqrt(max(0, radius**2 - right**2))
        outline = [(left, low_left), (right, low_right), (right, 10.92), (left, 10.92)]
        vertices = [(face_x, y, z) for face_x in (x - .31, x + .31) for y, z in outline]
        faces = [(0,3,2,1), (4,5,6,7), (0,1,5,4), (1,2,6,5), (2,3,7,6), (3,0,4,7)]
        append(section, "WallStone", vertices, faces)


def tower(x, y):
    name = "Gatehouse towers"
    rings = [(0,2.3,.42),(.43,2.23,.28)]
    rings.extend((.73+i*.51,2.02,.49) for i in range(16))
    rings.extend(((8.95,2.34,.38),(9.34,2.41,.30)))
    for z, r, h in rings:
        elliptical(name, "DressedStone" if h<.44 else "WallStone", x,y,z,r,h,12)
    for index in range(12):
        theta = index*math.tau/12
        stone(name,"DressedStone",x+2.15*math.cos(theta),y+2.15*math.sin(theta),
              9.64,.65,.66,1.08 if index%2==0 else .62,theta)


def portcullis(x):
    for i in range(-8,9):
        y = i*.45
        height = 4.5+math.sqrt(max(0,3.94**2-y*y))*1.11
        stone("Portcullis","WroughtIron",x,y,.04,.15,.15,height)
        elliptical("Portcullis","WroughtIron",x,y,.04,.19,.31,4)
    for z in (.48,2.00,3.50,4.29):
        stone("Portcullis","WroughtIron",x-.12,0,z,.16,7.46,.115)
        for i in range(-8,9):
            elliptical("Portcullis","Bronze",x-.21,i*.45,z,.055,.11,8)


def banner(x, y, side):
    vertices = []
    for row in range(11):
        for column in range(13):
            u = (column/12 - .5)*1.32
            v = row/10
            vertices.append((x+u, y+side*(.18+math.sin(u*12+v)*.065*v),
                             5.1-v*2.40+.32*v**5*abs(u)/.66))
    faces = [(row*13+i,row*13+i+1,(row+1)*13+i+1,(row+1)*13+i)
             for row in range(10) for i in range(12)]
    append("Banners","Cloth",vertices,faces)
    stone("Banners","Bronze",x,y,5.1,1.70,.081,.075)
    for z in (3.26,3.44):
        stone("Banners","Bronze",x,y+side*.19,z,.35,.02,.021,.0)


def bracket(x, y, z):
    stone("Sconces","WroughtIron",x,y,z-.48,.16,.19,.46)
    for radius,height,dz in ((.16,.17,-.22),(.26,.10,-.07),(.29,.06,.05)):
        elliptical("Sconces","WroughtIron",x,y,z+dz,radius,height,8)


def geometry():
    stone("Courtyard","Paving",0,0,-.30,46.8,32.1,.30)
    for side in (-1,1):
        stone("Masonry backing","WallStone",0,side*15.07,0,45.24,.58,6.50)
        for row in range(13):
            z = .21 + row*.48
            for col in range(25):
                x = (col-12)*1.82 + .58*(row%2)
                stone("Curtain walls","WallStone",x,side*15.07,z,1.80,rng.uniform(.8,1.06),.47)
        stone("Curtain walls","DressedStone",0,side*15.03,6.46,46,1.26,.31)
        for x in range(-21,22,2):
            stone("Curtain walls","DressedStone",x,side*15,6.78,1.02,1.25,.87)
        for x in (-16.3,-6.5,4.4,15.2):
            for width, height, z in ((1.82,.37,0),(1.43,.32,.37),(1.21,3.25,.69),(1.5,.30,3.94),(1.24,2.23,4.24)):
                stone("Pilasters","DressedStone",x,side*14.46,z,width,1.22,height)
            banner(x+2.38,side*14.47,-side)
            bracket(x,side*12.98,2.38)

    for x in (-22.2,22.2):
        gate_backing(x)
        arch("Gothic gateways",x,0,7.9,4.35,1.06,1.12)
        portcullis(x+.38)
        for side in (-1,1):
            tower(x,side*8.1)
            for row in range(15):
                for step in range(7):
                    y = side*(5.02+step*1.38+(row%2)*.18)
                    stone("Gatehouse curtain","WallStone",x,y,row*.49,1.44,1.37,.48)
            bracket(x-math.copysign(1.45,x),side*5.32,3.18)
        for row in range(5):
            for index in range(-4,5):
                y = index*1.02 + .22*(row%2)
                underside = 4.44+1.12*math.sqrt(max(0,4.48**2-y*y))
                z = 8.65+row*.43
                if z > underside+.10:
                    stone("Gothic gateways","WallStone",x,y,z,1.2,1.01,.42)
        stone("Gothic gateways","DressedStone",x,0,10.90,1.58,10.10,.28)
        for y in range(-4,5,2):
            stone("Gothic gateways","DressedStone",x,y,11.18,1.21,1.14,.76)

    for x,y in ((-6.8,-6.5),(-2.4,6.45),(5.9,-6.5),(10.8,5.85)):
        name = "Ruin pillars"
        for z, r, h in ((0,1.52,.31),(.31,1.30,.35),(.66,1.18,.26),(.92,.95,2.30),
                        (3.22,1.13,.28),(3.5,1.34,.31),(3.81,1.15,.24)):
            elliptical(name,"DressedStone",x,y,z,r,h,8)
        bracket(x,y,4.45)
    for _ in range(78):
        x = rng.uniform(-21,21)
        y = rng.choice((-1,1))*rng.uniform(13.7,14.6)
        stone("Fallen masonry","WallStone",x,y,.02,rng.uniform(.13,.63),rng.uniform(.19,.58),
              rng.uniform(.12,.23),rng.random()*math.tau)
    for y in (-3.30,3.30):
        for j in range(22):
            x = -14.15+j*1.32
            stone("Paving border","DressedStone",x,y,-.014,1.29,.20,.049)


def setup_material(name, tint, prefix=None):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*tint,1)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    shader = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    shader.inputs["Base Color"].default_value = (*tint,1)
    shader.inputs["Roughness"].default_value = .83
    if name in {"WroughtIron","Bronze"}:
        shader.inputs["Metallic"].default_value = .72
        shader.inputs["Roughness"].default_value = .43
    if prefix:
        path = TEXTURES / (prefix + "_Color.jpg")
        if path.exists():
            image = nodes.new("ShaderNodeTexImage")
            image.image = bpy.data.images.load(str(path), check_existing=True)
            mat.node_tree.links.new(image.outputs["Color"], shader.inputs["Base Color"])
        normal = TEXTURES / (prefix + "_Normal.jpg")
        if normal.exists():
            image = nodes.new("ShaderNodeTexImage")
            image.image = bpy.data.images.load(str(normal), check_existing=True)
            image.image.colorspace_settings.name = "Non-Color"
            bump = nodes.new("ShaderNodeNormalMap")
            mat.node_tree.links.new(image.outputs["Color"], bump.inputs["Color"])
            mat.node_tree.links.new(bump.outputs["Normal"], shader.inputs["Normal"])
    return mat


def make_meshes():
    materials = {name: setup_material(name, color, prefix) for name,color,prefix in (
        ("WallStone",(.22,.22,.23),"Stone"),("DressedStone",(.30,.29,.27),"Stone"),
        ("Paving",(.25,.23,.21),"Paving"),("WroughtIron",(.055,.062,.073),None),
        ("Bronze",(.30,.16,.055),None),("Cloth",(.20,.025,.035),None))}
    for name,(points,faces,slots) in sections.items():
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(points,[],faces)
        mesh.validate()
        mesh.update()
        obj = bpy.data.objects.new(name,mesh)
        bpy.context.collection.objects.link(obj)
        for label in materials:
            mesh.materials.append(materials[label])
        uv = mesh.uv_layers.new(name="UVMap")
        for poly, label in zip(mesh.polygons, slots):
            poly.material_index = tuple(materials).index(label)
            axis = max(range(3),key=lambda i:abs(poly.normal[i]))
            u,v = [(1,2),(0,2),(0,1)][axis]
            for index in poly.loop_indices:
                p = mesh.vertices[mesh.loops[index].vertex_index].co
                uv.data[index].uv = (p[u] / 2.25,p[v] / (1.16 if label in {"Paving","WallStone","DressedStone"} else 2.25))
        obj.select_set(True)


def light(name, position, color, power):
    data = bpy.data.lights.new(name, 'POINT')
    data.color = color
    data.energy = power
    data.shadow_soft_size = .47
    obj = bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(obj)
    obj.location = position


bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
geometry()
make_meshes()
EXPORT.parent.mkdir(parents=True,exist_ok=True)
bpy.ops.export_scene.fbx(filepath=str(EXPORT),use_selection=True,axis_forward="-Y",axis_up="Z",
                         apply_unit_scale=True, path_mode="AUTO", add_leaf_bones=False)
bpy.ops.object.select_all(action='DESELECT')
for side in (-1,1):
    for x in (-16.3,-6.5,4.4,15.2):
        light("Torch", (x,side*12.98,2.77),(1.0,.36,.115),670)
    light("Gate torch",(20.75,side*5.32,3.50),(1.0,.34,.12),790)
light("Moon",(-1,0,17),(.39,.56,1.0),5150)
data = bpy.data.cameras.new("Courtyard preview")
camera = bpy.data.objects.new("Courtyard preview",data)
bpy.context.collection.objects.link(camera)
camera.location = (-16,-3.2,3.65)
camera.rotation_euler = (Vector((15,0,4.55))-camera.location).to_track_quat("-Z","Y").to_euler()
data.lens = 32
scene = bpy.context.scene
scene.camera = camera
scene.render.resolution_x = 1200
scene.render.resolution_y = 700
scene.world.color = (.11,.14,.20)
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == "VIEW_3D":
            area.spaces.active.region_3d.view_perspective = "CAMERA"
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE))
print(f"CASTLE_READY {len(sections)} sections, {sum(len(mesh[1]) for mesh in sections.values())} faces")
