import unreal

MAP_PATH = "/Game/Maps/FarmMap"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# Start from a fresh empty level
les.new_level(MAP_PATH)

# NOTE: unreal.Rotator positional args are (roll, pitch, yaw) - always use keywords here.

cube = unreal.load_asset("/Engine/BasicShapes/Cube")

# --- Ground (decorative, NOT plantable: only AFarmPlot slabs accept plants) ---
ground = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -50), unreal.Rotator(roll=0, pitch=0, yaw=0))
ground.set_actor_label("GroundFloor")
ground.set_actor_scale3d(unreal.Vector(80, 80, 1))
ground.static_mesh_component.set_static_mesh(cube)
ground.set_editor_property("tags", [unreal.Name("Ground")])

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

# --- Farm plots: one per player (AFarmPlot has its own soil slab, grid and occupied cells) ---
farm_plot_class = unreal.load_class(None, "/Script/FarmGame.FarmPlot")
if farm_plot_class is None:
    unreal.log_error("FarmPlot class not found - build the C++ module first!")
else:
    for index, x in ((0, -600.0), (1, 600.0)):
        plot = eas.spawn_actor_from_class(farm_plot_class, unreal.Vector(x, 0.0, 1.0), unreal.Rotator(roll=0, pitch=0, yaw=0))
        plot.set_actor_label("FarmPlot_P%d" % (index + 1))
        plot.set_editor_property("plot_index", index)
        unreal.log("FarmPlot_P%d spawned at %s" % (index + 1, plot.get_actor_location()))

# --- Sell crate (tag "Sell") and seed shop stall (tag "Shop") between the plots ---
def add_box(label, location, scale, tag):
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, location, unreal.Rotator(roll=0, pitch=0, yaw=0))
    actor.set_actor_label(label)
    actor.set_actor_scale3d(scale)
    actor.static_mesh_component.set_static_mesh(cube)
    actor.set_editor_property("tags", [unreal.Name(tag)])
    return actor

add_box("SellCrate", unreal.Vector(0, -600, 50), unreal.Vector(1.0, 1.0, 1.0), "Sell")
add_box("ShopStall", unreal.Vector(0, 0, 75), unreal.Vector(1.5, 1.0, 1.5), "Shop")

# --- Player starts (the GameMode teleports each player in front of their own plot) ---
start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-600, -850, 120), unreal.Rotator(roll=0, pitch=0, yaw=90))
start.set_actor_label("PlayerStart")

start2 = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(600, -850, 120), unreal.Rotator(roll=0, pitch=0, yaw=90))
start2.set_actor_label("PlayerStart2")

les.save_current_level()
unreal.log("FarmMap created and saved.")
