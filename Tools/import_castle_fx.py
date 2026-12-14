"""Import the Blender castle and author the Niagara systems in Unreal Editor."""

import os
from pathlib import Path

import unreal as ue

ROOT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
MAT = ue.MaterialEditingLibrary
ART = "/Game/Art/Castle"
FX = "/Game/Art/FX"


def load(folder, name):
    path = folder + "/" + name
    return ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None


def import_file(file, folder, options=None, replace=False):
    current = load(folder, file.stem)
    if current and not replace:
        return current
    task = ue.AssetImportTask()
    task.filename = str(file)
    task.destination_path = folder
    task.automated = True
    task.save = True
    task.replace_existing = replace
    task.replace_existing_settings = replace
    if options:
        task.options = options
    TOOLS.import_asset_tasks([task])
    imported = task.get_objects()
    if not imported:
        raise RuntimeError("Could not import " + str(file))
    return imported[0]


def expr(mat, name, x, y):
    return MAT.create_material_expression(mat, getattr(ue, "MaterialExpression" + name), x, y)


def wire(node, plug, dest, slot):
    if not MAT.connect_material_expressions(node, plug, dest, slot):
        raise RuntimeError(f"Cannot link {plug} to {slot} on {dest.get_class().get_name()}")


def link(node, mat, channel, pin=""):
    if not MAT.connect_material_property(node, pin, getattr(ue.MaterialProperty, "MP_" + channel)):
        raise RuntimeError("Cannot connect material channel " + channel)


def save(mat):
    MAT.recompile_material(mat)
    ASSETS.save_loaded_asset(mat)


def scalar(mat, value, x, y):
    node = expr(mat, "Constant", x, y)
    node.set_editor_property("r", value)
    return node


def surface(name, texture_prefix=None, color=None, metal=0.0, tint=None):
    mat = load(ART, name)
    if mat:
        return mat
    mat = TOOLS.create_asset(name, ART, ue.Material, ue.MaterialFactoryNew())
    if color:
        base = expr(mat, "Constant3Vector", -350, -130)
        base.set_editor_property("constant", ue.LinearColor(*color, 1))
        link(base, mat, "BASE_COLOR")
        link(scalar(mat, .47 if metal else .83, -350, 90), mat, "ROUGHNESS")
    else:
        for row, (kind, channel, sampler) in enumerate((
                ("Color", "BASE_COLOR", ue.MaterialSamplerType.SAMPLERTYPE_COLOR),
                ("Normal", "NORMAL", ue.MaterialSamplerType.SAMPLERTYPE_NORMAL),
                ("Rough", "ROUGHNESS", ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE))):
            file = ROOT / "SourceArt" / "Textures" / f"{texture_prefix}_{kind}.jpg"
            texture = import_file(file, ART + "/Textures")
            if kind != "Color":
                texture.set_editor_property("srgb", False)
                texture.set_editor_property("compression_settings",
                    ue.TextureCompressionSettings.TC_NORMALMAP if kind == "Normal" else ue.TextureCompressionSettings.TC_GRAYSCALE)
                if kind == "Normal":
                    texture.set_editor_property("flip_green_channel", True)
                ASSETS.save_loaded_asset(texture)
            sample = expr(mat, "TextureSample", -590, row * 205)
            sample.set_editor_property("texture", texture)
            sample.set_editor_property("sampler_type", sampler)
            if kind == "Color" and tint:
                multiply = expr(mat, "Multiply", -300, 0)
                tone = expr(mat, "Constant3Vector", -600, -110)
                tone.set_editor_property("constant", ue.LinearColor(*tint, 1))
                wire(sample, "RGB", multiply, "A")
                wire(tone, "", multiply, "B")
                link(multiply, mat, channel)
            else:
                link(sample, mat, channel, "R" if kind == "Rough" else "RGB")
    if metal:
        link(scalar(mat, metal, -350, 210), mat, "METALLIC")
    save(mat)
    return mat


NOISE = """
float2 p = UV * 2 - 1;
float t = Clock;
float d = length(p);
float a = atan2(p.y, p.x);
float waves = sin(11*a + d*22 - t*4.4) * .48 + sin(19*a - d*13 - t*7.3) * .32 + sin(6*a + d*29 + t*3.5) * .20;
"""

VORTEX = """
float2 q = float2(.94*p.x+.342*p.y, -.342*p.x+.94*p.y);
float el = length(float2(q.x, q.y * 2.05));
float corona = exp(-pow((d - .345 - .010*waves)*24, 2));
float filaments = exp(-pow((el - .620 - .055*waves)*10, 2)) * (1 - smoothstep(.65,.93,d));
float rings = (exp(-pow((el - .525)*72,2)) + .48*exp(-pow((el - .742)*52,2))) * (.27+.73*saturate(.64+waves)) * (1-smoothstep(.68,.9,d));
float halo = exp(-pow((d-.43)*6.3,2)) * (1-smoothstep(.69,.97,d));
float front = smoothstep(-.07,.09,q.y);
float core = 1 - smoothstep(.295,.325,d);
float coreShade = (1-core) + core * front * .32;
float3 cold = lerp(float3(.20,.048,1.18), float3(.52,.85,2.46), saturate(.58+p.x + waves*.24));
float3 heat = float3(1.05,.38,.14);
float3 color = (cold*(corona*3.2 + .65*halo) + lerp(cold,heat,saturate(.46+waves*.36))*filaments*2.4 + cold*rings*1.7) * coreShade;
float stars = pow(saturate(sin(79*a+20*d-t*3.9)*sin(50*d-5*t+2*a)), 27) * (1-smoothstep(.63,.91,d)) * smoothstep(.34,.53,d);
return float4(color + cold*stars*2.8, saturate(core+corona*.8+filaments*.72+halo*.17+rings*.72+stars));
"""

ORB = """
float edge = .39 + .037*waves;
float hot = 1-smoothstep(.14,.38,d);
float tongues = (1-smoothstep(edge*.60,edge,d)) * (.59+.41*cos(5*a-d*15+t*6));
float halo = .26*exp(-d*d*8)*(1-smoothstep(.64,.94,d));
float sparks = pow(saturate(sin(a*58+t*9)*sin(24*d-t*9+a)),25)*smoothstep(.36,.49,d)*(1-smoothstep(.55,.89,d));
return float4(hot*float3(6.0,3.0,.66)+tongues*float3(3.2,.68,.055)+(halo+sparks)*float3(2.9,.37,.027),saturate(hot+tongues+halo+sparks));
"""

BLAST = """
float rim = exp(-pow((d-.57-.054*waves)*16,2));
float flicker = .32 + .68*saturate(.44+waves);
float flares = pow(saturate(sin(49*a+28*d-t*28)*cos(9*a+53*d-t*17)),15)*(1-smoothstep(.62,.95,d));
float inner = exp(-d*d*8)*(1-smoothstep(.69,.94,d));
return float4(float3(5.6,1.28,.087)*(rim*flicker+.70*flares)+float3(2.8,.67,.16)*inner,saturate(rim*.65+flares+inner*.56));
"""

TORCH = """
float h = saturate((p.y + .84)/1.75);
float x = p.x + sin(9*h-Clock*7)*.10*h + sin(17*h-Clock*12)*.048*h;
float width = (1-h)*.30 + .11*sin(h*3.14);
float shape = 1-smoothstep(width*.36,width,abs(x));
float breakup = saturate(.62+.25*sin(x*17-h*24+Clock*13)+.21*sin(x*31+h*16-Clock*10));
float flame = shape*breakup*smoothstep(0,.15,h)*(1-smoothstep(.81,1,h));
float core = pow(flame,2.2)*(1-smoothstep(.28,.73,h));
float ember = pow(saturate(sin(p.x*128+h*8)*sin(h*92+Clock*13+p.x*24)),32)*(1-smoothstep(.33,.62,abs(p.x)))*h;
return float4(core*float3(7.5,3.6,.56)+flame*float3(4.0,.75,.075)+ember*float3(4.8,1.03,.18),saturate(flame*1.27+ember));
"""


def custom(mat, code, output, x=-460, y=0):
    uv = expr(mat, "TextureCoordinate", -780, y-80)
    clock = expr(mat, "Time", -780, y+80)
    node = expr(mat, "Custom", x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", output)
    inputs = []
    for name in ("UV", "Clock"):
        item = ue.CustomInput()
        item.set_editor_property("input_name", name)
        inputs.append(item)
    node.set_editor_property("inputs", inputs)
    wire(uv, "", node, "UV")
    wire(clock, "", node, "Clock")
    return node


def vfx_material(name, code=None):
    mat = load(FX, name)
    if mat:
        return mat
    mat = TOOLS.create_asset(name, FX, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("used_with_niagara_sprites", True)
    if code:
        vector = custom(mat, NOISE + code, ue.CustomMaterialOutputType.CMOT_FLOAT4)
        for index, channel in enumerate(("EMISSIVE_COLOR", "OPACITY")):
            mask = expr(mat, "ComponentMask", -155, index*110)
            for prop in ("r", "g", "b", "a"):
                mask.set_editor_property(prop, (prop != "a") == (index == 0))
            wire(vector, "", mask, "")
            link(mask, mat, channel)
    else:
        distortion = custom(mat, NOISE + """
            float lens = exp(-pow((d-.47)*7,2))*(1-smoothstep(.62,.96,d));
            return -p * lens * (.098 + .014*waves);
            """, ue.CustomMaterialOutputType.CMOT_FLOAT2)
        opacity = custom(mat, NOISE + """
            return (exp(-pow((d-.49)*7,2))*.92) * (1-smoothstep(.68,.95,d));
            """, ue.CustomMaterialOutputType.CMOT_FLOAT1, -460, 270)
        scene = expr(mat, "SceneColor", -170, 0)
        scene.set_editor_property("input_mode", ue.MaterialSceneAttributeInputMode.OFFSET_FRACTION)
        wire(distortion, "", scene, "")
        link(scene, mat, "EMISSIVE_COLOR")
        link(opacity, mat, "OPACITY")
    save(mat)
    return mat


def castle():
    settings = ue.FbxImportUI()
    settings.automated_import_should_detect_type = False
    settings.mesh_type_to_import = ue.FBXImportType.FBXIT_STATIC_MESH
    settings.original_import_type = ue.FBXImportType.FBXIT_STATIC_MESH
    settings.import_as_skeletal = False
    settings.import_materials = False
    settings.import_textures = False
    settings.static_mesh_import_data.set_editor_property("combine_meshes", True)
    mesh = import_file(ROOT / "Saved" / "CastleSource" / "SM_Castle.fbx", ART, settings,
                       replace=os.environ.get("ASHEN_REIMPORT_CASTLE") == "1")
    materials = {
        "wallstone": surface("M_WallStone", "Stone", tint=(.78,.79,.83)),
        "dressedstone": surface("M_DressedStone", "Stone", tint=(1.04,.98,.87)),
        "paving": surface("M_Paving", "Paving", tint=(.83,.85,.89)),
        "wroughtiron": surface("M_WroughtIron", color=(.039,.046,.05), metal=.78),
        "bronze": surface("M_Bronze", color=(.26,.12,.045), metal=.73),
        "cloth": surface("M_Cloth", color=(.20,.018,.027)),
    }
    slots = mesh.get_editor_property("static_materials")
    for index, item in enumerate(slots):
        key = str(item.get_editor_property("material_slot_name")).lower()
        surface_for_slot = materials.get(key)
        if not surface_for_slot:
            raise RuntimeError("Unknown mesh material slot " + key)
        mesh.set_material(index, surface_for_slot)
    if len(slots) != len(materials):
        raise RuntimeError(f"Expected {len(materials)} material slots, imported {len(slots)}")
    mesh.get_editor_property("body_setup").set_editor_property(
        "collision_trace_flag", ue.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    ASSETS.save_loaded_asset(mesh)

    world = ue.EditorLoadingAndSavingUtils.load_map("/Game/Maps/Keep")
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    label = "Ashen Keep - Castle from Blender"
    actor = next((item for item in actors.get_all_level_actors() if item.get_actor_label() == label), None)
    if actor is None:
        actor = actors.spawn_actor_from_class(ue.StaticMeshActor, ue.Vector(0,0,0))
    actor.set_actor_label(label)
    component = actor.get_editor_property("static_mesh_component")
    component.set_static_mesh(mesh)
    component.set_collision_profile_name("BlockAll")
    if not ue.EditorLoadingAndSavingUtils.save_map(world, "/Game/Maps/Keep"):
        raise RuntimeError("Cannot save the castle map")
    ue.log(f"CASTLE: {len(slots)} slots, mesh bounds {mesh.get_bounds().box_extent}")


def main():
    castle()
    for name, shader, lens in (("NS_Singularity", VORTEX, True), ("NS_FireOrb", ORB, False),
                               ("NS_FireImpact", BLAST, False), ("NS_Torch", TORCH, False)):
        material = vfx_material("M_" + name[3:], shader)
        distortion = vfx_material("M_GravitationalLens") if lens else None
        if not ue.KeepAssetTools.create_niagara_effect(name, material, distortion):
            raise RuntimeError("Cannot save Niagara effect " + name)
    import_file(ROOT / "Saved" / "AudioSource" / "Singularity.wav", "/Game/Audio")
    ue.log("CASTLE AND NIAGARA READY")


main()
