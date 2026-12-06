"""Capture legacy cost-1 skill power, then migrate to AP-only ratios after rebuilding."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_saved_dir())
capture = root / "Cost1APBefore.json"
targets = [
    ("/Game/BluePrints/Units/Cost1/Knight/BP_Skill_KnightShield", unreal.UnitEffectKind.SHIELD,
     "one_star_shield_ap_ratio", "two_star_shield_ap_ratio"),
    ("/Game/BluePrints/Units/Cost1/Mage/BP_Skill_MageFireball", unreal.UnitEffectKind.DAMAGE,
     "one_star_damage_ap_ratio", "two_star_damage_ap_ratio"),
]
apply = "-ApplyCost1AP" in unreal.SystemLibrary.get_command_line()
verify = "-VerifyCost1AP" in unreal.SystemLibrary.get_command_line()
if verify:
    result = []
    for path, kind, one, two in targets:
        default = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
        effects = default.get_editor_property("settings").get_editor_property("effects")
        effect = next(e for e in effects if e.get_editor_property("kind") == kind)
        assert effect.get_editor_property("base_value") == 0
        assert effect.get_editor_property("two_star_base_value") == 0
        assert effect.get_editor_property("attack_damage_ratio") == 0
        result.append({"path": path, "one_ratio": default.get_editor_property(one),
                       "two_ratio": default.get_editor_property(two)})
    (root / "Cost1APVerified.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
elif not apply:
    records = []
    for path, kind, one, two in targets:
        cls = unreal.EditorAssetLibrary.load_blueprint_class(path)
        if not cls:
            raise RuntimeError("Missing skill BP: " + path)
        default = unreal.get_default_object(cls)
        effects = default.get_editor_property("settings").get_editor_property("effects")
        effect = next(e for e in effects if e.get_editor_property("kind") == kind)
        base = effect.get_editor_property("base_value")
        two_base = effect.get_editor_property("two_star_base_value")
        ap = effect.get_editor_property("ability_power_ratio")
        records.append({"path": path, "base": base, "two_base": two_base, "ap_ratio": ap,
                        "one_ratio": base / 100.0 + ap,
                        "two_ratio": (two_base if two_base >= 0 else base * 1.8) / 100.0 + ap})
    capture.write_text(json.dumps(records, indent=2), encoding="utf-8")
    unreal.log("Captured existing AP=100 power: " + str(capture))
else:
    records = {r["path"]: r for r in json.loads(capture.read_text(encoding="utf-8"))}
    result = []
    for path, kind, one, two in targets:
        record = records[path]
        asset = unreal.EditorAssetLibrary.load_asset(path)
        default = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
        default.set_editor_property(one, record["one_ratio"])
        default.set_editor_property(two, record["two_ratio"])
        settings = default.get_editor_property("settings")
        effects = list(settings.get_editor_property("effects"))
        for effect in effects:
            if effect.get_editor_property("kind") == kind:
                effect.set_editor_property("base_value", 0.0)
                effect.set_editor_property("two_star_base_value", 0.0)
                effect.set_editor_property("attack_damage_ratio", 0.0)
                effect.set_editor_property("ability_power_ratio", record["one_ratio"])
        settings.set_editor_property("effects", effects)
        default.set_editor_property("settings", settings)
        unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
        result.append({"path": path, "one_ratio": default.get_editor_property(one),
                       "two_ratio": default.get_editor_property(two)})
    (root / "Cost1APMigration.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    unreal.log("Migrated only Knight/Mage AP ratios and legacy effect power fields")
