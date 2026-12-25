import unreal

MAP_PATH = "/Game/Maps/FarmMap"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# Fresh empty level
les.new_level(MAP_PATH)

# --- Soil floor (6000 x 6000 cm, top surface at Z = 0) ---
floor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -50), unreal.Rotator(0, 0, 0))
floor.set_actor_label("SoilFloor")
floor.set_actor_scale3d(unreal.Vector(60, 60, 1))
cube = unreal.load_asset("/Engine/BasicShapes/Cube")
floor.static_mesh_component.set_static_mesh(cube)
floor.set_editor_property("tags", [unreal.Name("Soil")])

# --- Sun ---
sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(-45, 30, 0))
sun.set_actor_label("Sun")
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_intensity(8.0)

# --- Sky ---
eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500), unreal.Rotator(0, 0, 0))
sky.set_actor_label("SkyLight")
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property("real_time_capture", True)

# --- Player start ---
start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, -300, 120), unreal.Rotator(0, 0, 0))
start.set_actor_label("PlayerStart")

les.save_current_level()
unreal.log("FarmMap created and saved.")
