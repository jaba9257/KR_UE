"""Run through UnrealEditor-Cmd -run=pythonscript."""

import os
from pathlib import Path

import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
SOURCE = Path(os.environ.get("ASHEN_FBX_DIR", str(PROJECT / "SourceArt")))
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
ASSETS = unreal.EditorAssetLibrary


def import_file(source, destination, options=None):
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.automated = True
    task.replace_existing = False
    task.save = True
    if options:
        task.options = options
    TOOLS.import_asset_tasks([task])
    return task.get_objects()


def fighter(name):
    folder = "/Game/Art/" + name
    assets = [ASSETS.load_asset(path) for path in ASSETS.list_assets(folder)] if ASSETS.does_directory_exist(folder) else []
    mesh = next((asset for asset in assets if isinstance(asset, unreal.SkeletalMesh)), None)
    if not mesh:
        settings = unreal.FbxImportUI()
        settings.automated_import_should_detect_type = False
        settings.import_as_skeletal = True
        settings.import_mesh = True
        settings.import_animations = True
        settings.import_materials = True
        settings.import_textures = True
        settings.create_physics_asset = True
        settings.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
        settings.original_import_type = unreal.FBXImportType.FBXIT_SKELETAL_MESH
        assets = import_file(SOURCE / (name + ".fbx"), folder, settings)
        mesh = next((asset for asset in assets if isinstance(asset, unreal.SkeletalMesh)), None)
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    if mesh is None:
        raise RuntimeError("No SkeletalMesh for " + name)
    if mesh.get_name() != "SK_" + name:
        ASSETS.rename_asset(mesh.get_path_name(), folder + "/SK_" + name)
    if not mesh.get_editor_property("skeleton"):
        raise RuntimeError("No skeleton for " + name)
    ASSETS.save_directory(folder, False, True)
    paths = ASSETS.list_assets(folder)
    clips = [ASSETS.load_asset(path) for path in paths]
    clips = [asset for asset in clips if isinstance(asset, unreal.AnimSequence)]
    for clip in clips:
        clip.set_editor_property("enable_root_motion", False)
        clip.set_editor_property("force_root_lock", True)
        ASSETS.save_loaded_asset(clip)
    unreal.log("FIGHTER " + name + " clips: " + ", ".join(clip.get_name() for clip in clips))
    if len(clips) < 8:
        raise RuntimeError("Too few animation clips for " + name)
    assets_only = os.environ.get("ASHEN_ASSETS_ONLY") == "1"
    if not assets_only and not unreal.KeepAssetTools.create_animation_blueprint(mesh, folder + "/ABP_" + name):
        raise RuntimeError("Animation Blueprint creation failed for " + name)


def main():
    fighter("Hero")
    fighter("Zombie")
    audio_sources = PROJECT / "Saved" / "AudioSource"
    for name in ("Wind", "Fire", "Impact", "Singularity", "Strike", "Roar", "Defeat"):
        if not ASSETS.does_asset_exist("/Game/Audio/" + name):
            if not (audio_sources / (name + ".wav")).exists():
                raise FileNotFoundError(audio_sources / (name + ".wav"))
            import_file(audio_sources / (name + ".wav"), "/Game/Audio")
    if not ASSETS.does_asset_exist("/Game/Maps/Keep"):
        ASSETS.make_directory("/Game/Maps")
        world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        if not world:
            raise RuntimeError("Cannot create Keep level")
        actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-1050, 0, 100), unreal.Rotator())
        if not unreal.EditorLoadingAndSavingUtils.save_map(world, "/Game/Maps/Keep"):
            raise RuntimeError("Cannot save Keep level")
    unreal.log("ASHEN CONTENT READY")


main()
