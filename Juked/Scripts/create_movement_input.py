"""Creates the movement Input Actions and adds them to IMC_Default. Safe to run more than once.

Run with the editor closed:
UnrealEditor-Cmd.exe Juked.uproject -run=pythonscript -script="<this file>"
"""
import unreal

ACTIONS_DIR = "/Game/Input/Actions"
IMC_PATH = "/Game/Input/IMC_Default"

# action name -> keys
ACTIONS = {
    "IA_Sprint": ["LeftShift", "Gamepad_LeftThumbstick"],
    "IA_Crouch": ["C", "Gamepad_FaceButton_Right"],
    "IA_Prone": ["LeftControl", "Gamepad_RightThumbstick"],
    "IA_ADS": ["RightMouseButton", "Gamepad_LeftTrigger"],
}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

imc = unreal.load_asset(IMC_PATH)
if imc is None:
    raise RuntimeError("Missing " + IMC_PATH)

existing = imc.get_editor_property("default_key_mappings").get_editor_property("mappings")


def key_name(key):
    return key.export_text()


def make_key(name):
    key = unreal.Key()
    key.import_text(name)
    return key


for m in existing:
    unreal.log("Existing mapping: %s -> %s" % (m.action.get_name() if m.action else None, key_name(m.key)))

for name, keys in ACTIONS.items():
    path = "%s/%s" % (ACTIONS_DIR, name)
    action = unreal.load_asset(path) if eal.does_asset_exist(path) else None
    if action is None:
        action = asset_tools.create_asset(name, ACTIONS_DIR, unreal.InputAction, unreal.InputAction_Factory())
        action.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
        eal.save_loaded_asset(action)
        unreal.log("Created " + path)

    mapped = {key_name(m.key) for m in existing if m.action == action}
    for key in keys:
        if key in mapped:
            continue
        clash = [m.action.get_name() for m in existing if key_name(m.key) == key and m.action]
        if clash:
            unreal.log_warning("Key %s is already used by %s, also mapping to %s" % (key, clash, name))
        imc.map_key(action, make_key(key))
        unreal.log("Mapped %s -> %s" % (key, name))

eal.save_loaded_asset(imc)
unreal.log("Movement input setup done")
