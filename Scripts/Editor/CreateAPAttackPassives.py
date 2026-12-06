"""Create per-unit AP-attack passive BPs without changing DT values or existing assets."""
import json
from pathlib import Path
import unreal

parent = unreal.load_class(None, "/Script/Project_A.BasicAttackAPConversionSkill")
if not parent:
    raise RuntimeError("Build BasicAttackAPConversionSkill first")
rows = []
for folder, name in [
    ("/Game/BluePrints/Units/Cost3/LightningMage", "BP_Skill_LightningMageAPAttack"),
    ("/Game/BluePrints/Units/Cost5/Elementalist", "BP_Skill_ElementalistAPAttack"),
]:
    path = folder + "/" + name
    asset = unreal.EditorAssetLibrary.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    created = asset is None
    if created:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", parent)
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Blueprint, factory)
        if not asset:
            raise RuntimeError("Could not create " + path)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
    generated = unreal.EditorAssetLibrary.load_blueprint_class(path)
    if not generated or not unreal.MathLibrary.class_is_child_of(generated, parent):
        raise RuntimeError("Unexpected parent for " + path)
    default = unreal.get_default_object(generated)
    rows.append({"asset": path, "created": created,
                 "one_star_ap_ratio": default.get_editor_property("one_star_ap_ratio"),
                 "two_star_ap_ratio": default.get_editor_property("two_star_ap_ratio")})
output = Path(unreal.Paths.project_saved_dir()) / "APAttackPassiveSetup.json"
output.write_text(json.dumps(rows, indent=2), encoding="utf-8")
unreal.log("AP attack passive assets ready: " + str(output))
