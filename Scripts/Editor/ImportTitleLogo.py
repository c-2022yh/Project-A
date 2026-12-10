import os

import unreal


destination = "/Game/Art/UI/Title/Logo_HeroAppearance_v1"
texture = unreal.load_asset(destination)
if texture is None:
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.PNG 0")
    task = unreal.AssetImportTask()
    task.set_editor_property("factory", unreal.TextureFactory())
    task.set_editor_property("filename", os.path.join(
        unreal.Paths.project_content_dir(), "Art/UI/Title/Logo_HeroAppearance_v1.png"))
    task.set_editor_property("destination_path", "/Game/Art/UI/Title")
    task.set_editor_property("destination_name", "Logo_HeroAppearance_v1")
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(destination)

if not isinstance(texture, unreal.Texture2D):
    raise RuntimeError("Title logo texture import failed")

texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
texture.set_editor_property("srgb", True)
texture.set_editor_property("compression_no_alpha", False)
if not unreal.EditorAssetLibrary.save_loaded_asset(texture):
    raise RuntimeError("Title logo texture could not be saved")
unreal.log("TITLE_LOGO_IMPORTED: " + destination)
