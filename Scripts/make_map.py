import unreal

MAP_PATH = "/Game/Maps/FarmMap"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# Start from a fresh empty level
les.new_level(MAP_PATH)

# NOTE: unreal.Rotator positional args are (roll, pitch, yaw) - always use keywords here.

# --- Soil floor (6000 x 6000 cm, top surface at Z = 0) ---
floor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -50), unreal.Rotator(roll=0, pitch=0, yaw=0))
floor.set_actor_label("SoilFloor")
floor.set_actor_scale3d(unreal.Vector(60, 60, 1))
cube = unreal.load_asset("/Engine/BasicShapes/Cube")
floor.static_mesh_component.set_static_mesh(cube)
floor.set_editor_property("tags", [unreal.Name("Soil")])

# --- Sun ---
sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=-45, yaw=30))
sun.set_actor_label("Sun")
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_intensity(10.0)
unreal.log("Sun rotation: %s" % sun.get_actor_rotation())

# --- Sky ---
eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(roll=0, pitch=0, yaw=0))
sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500), unreal.Rotator(roll=0, pitch=0, yaw=0))
sky.set_actor_label("SkyLight")
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property("real_time_capture", True)

# --- Player start ---
start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, -300, 120), unreal.Rotator(roll=0, pitch=0, yaw=90))
start.set_actor_label("PlayerStart")

les.save_current_level()
unreal.log("FarmMap created and saved.")
