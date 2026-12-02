"""Builds /Game/Movement/Lvl_MovementBox: a sealed box room with tall thin walls.

Run with the editor closed:
UnrealEditor-Cmd.exe Juked.uproject -run=pythonscript -script="<this file>"
Units are centimeters.
"""
import unreal

MAP_PATH = "/Game/Movement/Lvl_MovementBox"
CUBE = "/Engine/BasicShapes/Cube.Cube"  # 100 x 100 x 100 cm, pivot at center

# Room interior size
SIZE_X = 6000.0
SIZE_Y = 6000.0
HEIGHT = 1400.0
T = 100.0  # thickness of floor, ceiling and outer walls

# Tall thin walls to jump off: (x, y, yaw, length, thickness, height)
PILLARS = [
    (-1200.0, -900.0, 0.0, 800.0, 40.0, 1000.0),
    (900.0, 1100.0, 90.0, 900.0, 40.0, 1100.0),
    (1800.0, -1500.0, 30.0, 700.0, 40.0, 900.0),
    (-1800.0, 1600.0, -35.0, 800.0, 40.0, 1200.0),
]

level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if not level_sub.new_level(MAP_PATH):
    raise RuntimeError("Could not create level " + MAP_PATH)

cube = unreal.load_asset(CUBE)


def add_box(label, center, size, yaw=0.0):
    """Spawn a cube scaled to `size` (cm) centered at `center`."""
    actor = actor_sub.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(*center), unreal.Rotator(0.0, 0.0, yaw)
    )
    actor.set_actor_label(label)
    actor.static_mesh_component.set_static_mesh(cube)
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    return actor


half_x = SIZE_X / 2.0
half_y = SIZE_Y / 2.0
outer_x = SIZE_X + 2 * T
outer_y = SIZE_Y + 2 * T

# Floor top surface sits at z = 0
add_box("Floor", (0, 0, -T / 2), (outer_x, outer_y, T))
add_box("Ceiling", (0, 0, HEIGHT + T / 2), (outer_x, outer_y, T))
wall_z = HEIGHT / 2
add_box("Wall_North", (0, half_y + T / 2, wall_z), (outer_x, T, HEIGHT))
add_box("Wall_South", (0, -half_y - T / 2, wall_z), (outer_x, T, HEIGHT))
add_box("Wall_East", (half_x + T / 2, 0, wall_z), (T, SIZE_Y, HEIGHT))
add_box("Wall_West", (-half_x - T / 2, 0, wall_z), (T, SIZE_Y, HEIGHT))

for i, (x, y, yaw, length, thick, height) in enumerate(PILLARS, start=1):
    add_box("TallWall_%d" % i, (x, y, height / 2), (length, thick, height), yaw)

# Lights (movable: project has static lighting disabled)
for i, (x, y) in enumerate([(-1500, -1500), (1500, -1500), (-1500, 1500), (1500, 1500), (0, 0)], start=1):
    light = actor_sub.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x, y, HEIGHT - 150))
    light.set_actor_label("CeilingLight_%d" % i)
    comp = light.get_component_by_class(unreal.PointLightComponent)
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    comp.set_editor_property("intensity", 20000.0)
    comp.set_editor_property("attenuation_radius", 4000.0)

start = actor_sub.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-2500, 0, 100))
start.set_actor_label("PlayerStart")

if not level_sub.save_current_level():
    raise RuntimeError("Could not save level")
unreal.log("Built " + MAP_PATH)
