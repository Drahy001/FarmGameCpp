import unreal

MAP_PATH = "/Game/Maps/FarmMap"
MESH_DIR = "/Game/UltimateFarming/Meshes/"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# Start from an empty level. If the map already exists, load it and remove its actors so the
# script can simply be re-run after adding new actors to it.
if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    les.load_level(MAP_PATH)
    for old_actor in eas.get_all_level_actors():
        eas.destroy_actor(old_actor)
else:
    les.new_level(MAP_PATH)

# NOTE: unreal.Rotator positional args are (roll, pitch, yaw) - always use keywords here.

cube = unreal.load_asset("/Engine/BasicShapes/Cube")


def spawn_mesh(label, mesh_name, location, scale=(1.0, 1.0, 1.0), yaw=0.0, tags=(), material=None):
    """Spawns a StaticMeshActor using an Ultimate Farming mesh (None if the asset is missing)."""
    mesh = unreal.load_asset(MESH_DIR + mesh_name) if mesh_name else None
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, location, unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    if actor is None:
        return None
    actor.set_actor_label(label)
    actor.set_actor_scale3d(unreal.Vector(scale[0], scale[1], scale[2]))
    if mesh is not None:
        actor.static_mesh_component.set_static_mesh(mesh)
    else:
        unreal.log_warning("Mesh %s not found - using the engine cube for %s" % (mesh_name, label))
        actor.static_mesh_component.set_static_mesh(cube)
    if material is not None:
        actor.static_mesh_component.set_material(0, material)
    if tags:
        actor.set_editor_property("tags", [unreal.Name(t) for t in tags])
    return actor


# --- Ground (decorative, NOT plantable: only AFarmPlot slabs accept plants) ---
ground = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -50), unreal.Rotator(roll=0, pitch=0, yaw=0))
ground.set_actor_label("GroundFloor")
ground.set_actor_scale3d(unreal.Vector(80, 80, 1))
ground.static_mesh_component.set_static_mesh(cube)
ground_material = unreal.load_asset("/Game/UltimateFarming/Materials/MI_Ground")
if ground_material is not None:
    ground.static_mesh_component.set_material(0, ground_material)
ground.set_editor_property("tags", [unreal.Name("Ground")])

# --- Sun ---
sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=-45, yaw=30))
sun.set_actor_label("Sun")
sun.set_editor_property("tags", [unreal.Name("Sun")])
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_intensity(10.0)
unreal.log("Sun rotation: %s" % sun.get_actor_rotation())

# --- Moon: dim blue night light. It is NOT an atmosphere sun light, so the sky goes dark at night. ---
moon = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=-60, yaw=30))
moon.set_actor_label("Moon")
moon.set_editor_property("tags", [unreal.Name("Moon")])
moon.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
moon.light_component.set_intensity(0.0)
moon.light_component.set_light_color(unreal.LinearColor(0.55, 0.65, 1.0, 1.0))
moon.light_component.set_editor_property("atmosphere_sun_light", False)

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

# --- Sell crate: a pile of wooden crates overflowing with roses (tag "Sell") ---
# SM_WoodenCrate is ~63 x 62 x 33.6 cm at scale 1 (origin sits at the bottom-ish center).
for i, (x, y, z, yaw, scale) in enumerate([
    (-35, -637, 0, 12, 1.5),
    (-35, -563, 0, -8, 1.5),
    (-35, -600, 50.4, 24, 1.5),
]):
    spawn_mesh("SellCrate_%d" % i, "SM_WoodenCrate", unreal.Vector(x, y, z), (scale, scale, scale), yaw, ("Sell",))
spawn_mesh("SellRose_0", "SM_Rose_C", unreal.Vector(-30, -605, 100.5), (1.6, 1.6, 1.6), 0, ("Sell",))
spawn_mesh("SellRose_1", "SM_Rose_C", unreal.Vector(-60, -585, 100.5), (1.2, 1.2, 1.2), 70, ("Sell",))

# --- Seed shop stall: crates as a counter with baskets of produce on top (tag "Shop") ---
for i, y in enumerate((-110, 0, 110)):
    spawn_mesh("ShopCounter_%d" % i, "SM_WoodenCrate", unreal.Vector(0, y, 0), (1.8, 1.8, 1.8), 0, ("Shop",))
for i, (mesh_name, y, scale, yaw) in enumerate([
    ("SM_Load_of_Tomatoes_A", -110, 1.6, 15),
    ("SM_Load_of_Pepper", 0, 1.6, -20),
    ("SM_Load_of_Grape", 110, 1.5, 35),
]):
    spawn_mesh("ShopProduce_%d" % i, mesh_name, unreal.Vector(0, y, 60.5), (scale, scale, scale), yaw, ("Shop",))
# A sunflower next to the stall makes the shop easy to spot from the spawn.
spawn_mesh("ShopSunflower", "SM_Sunflower_C", unreal.Vector(70, -175, 0), (1.25, 1.25, 1.25), 0)

# --- Bed (tag "Bed"): wooden sleeping platform - interact to sleep until next morning ---
spawn_mesh("Bed", "SM_WoodenCrate", unreal.Vector(0, -900, 0), (2.4, 3.4, 0.8), 0, ("Bed",))
# Folded "blanket" (a low crate) and a basket at the foot of the bed for a lived-in look.
spawn_mesh("BedBlanket", "SM_WoodenCrate", unreal.Vector(0, -960, 26.5), (2.2, 1.5, 0.25), 3, ("Bed",))
spawn_mesh("BedBasket", "SM_GreenHouse_Basket", unreal.Vector(150, -930, 0), (1.6, 1.6, 1.6), 20)

# --- Player starts (the GameMode teleports each player in front of their own plot) ---
start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-600, -850, 120), unreal.Rotator(roll=0, pitch=0, yaw=90))
start.set_actor_label("PlayerStart")

start2 = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(600, -850, 120), unreal.Rotator(roll=0, pitch=0, yaw=90))
start2.set_actor_label("PlayerStart2")

# --- Wooden fence around the farmyard (SM_Fence is ~144 cm long, ~80 cm tall) ---
def fence_row(prefix, start_x, start_y, end_x, end_y, spacing=175.0, scale=1.2):
    dx = end_x - start_x
    dy = end_y - start_y
    length = (dx * dx + dy * dy) ** 0.5
    count = max(1, int(round(length / spacing)))
    yaw = 0.0 if abs(dx) >= abs(dy) else 90.0
    for i in range(count):
        t = (i + 0.5) / count
        x = start_x + dx * t
        y = start_y + dy * t
        spawn_mesh("%s_%02d" % (prefix, i), "SM_Fence", unreal.Vector(x, y, 2), (scale, scale, scale), yaw)

FENCE_LEFT = -1500.0
FENCE_RIGHT = 1500.0
FENCE_FRONT = -1150.0
FENCE_BACK = 750.0
fence_row("FenceBack", FENCE_LEFT, FENCE_BACK, FENCE_RIGHT, FENCE_BACK)
fence_row("FenceFront", FENCE_LEFT, FENCE_FRONT, FENCE_RIGHT, FENCE_FRONT)
fence_row("FenceLeft", FENCE_LEFT, FENCE_FRONT, FENCE_LEFT, FENCE_BACK)
fence_row("FenceRight", FENCE_RIGHT, FENCE_FRONT, FENCE_RIGHT, FENCE_BACK)

# --- Raised decorative vegetable beds along the side fences ---
# SM_Planter_A_03 is ~459 x 459 cm, top surface ~53 cm high at scale 1; bottom sits at -14.5 * scale.
for i, (x, y, crop) in enumerate([
    (-1310, -330, "SM_Tomatoes_C"),
    (-1310, 260, "SM_Strawberry_A"),
    (1310, -330, "SM_Lettuce_C"),
    (1310, 260, "SM_Pepper_C"),
]):
    s = 0.8
    spawn_mesh("RaisedBed_%d" % i, "SM_Planter_A_03", unreal.Vector(x, y, 14.5 * s), (s, s, s), 0)
    spawn_mesh("RaisedCrop_%d" % i, crop, unreal.Vector(x, y, 53.2 * s), (1.0, 1.0, 1.0), 20 * i)
    if crop == "SM_Strawberry_A":
        # a second bush to fill the bed
        spawn_mesh("RaisedCrop_%d_b" % i, crop, unreal.Vector(x + 90, y - 90, 53.2 * s), (1.0, 1.0, 1.0), 90)

# --- Small props near the bed / shop ---
spawn_mesh("Barrel", "SM_GreenHouse_Barrel", unreal.Vector(-180, -990, 0), (1.2, 1.2, 1.2), 15)
spawn_mesh("Watercan", "SM_GreenHouse_Watercan", unreal.Vector(190, -520, 0), (2.6, 2.6, 2.6), -30)

# --- Backdrop: wheat field, sunflowers, corn and pumpkins beyond the back fence ---
# SM_Wheat_D bottom is ~-12.5 cm below its origin -> lift by 12.5 * scale.
for row, y in enumerate((850, 935, 1020)):
    for col, x in enumerate(range(-650, 651, 130)):
        spawn_mesh("Wheat_%d_%02d" % (row, col), "SM_Wheat_D", unreal.Vector(x + (row % 2) * 25, y, 13), (1.15, 1.15, 1.15), 40 + (row * 13 + col * 29) % 60)

for i, x in enumerate(range(-600, 601, 200)):
    spawn_mesh("Sunflower_%d" % i, "SM_Sunflower_C", unreal.Vector(x, 1210, 0), (1.3, 1.3, 1.3), 15 * i)

for i, (x, y) in enumerate([(-1250, 880), (-1050, 880), (-850, 950), (950, 910), (1150, 960), (1050, 1120)]):
    spawn_mesh("Corn_%d" % i, "SM_Corn_C", unreal.Vector(x, y, 0), (1.15, 1.15, 1.15), 25 * i)

for i, (x, y, yaw, s) in enumerate([
    (760, 890, 10, 1.2), (880, 1040, 95, 1.1), (620, 1030, 170, 1.35),
    (-720, 1080, 60, 1.2), (-560, 920, 140, 1.0), (-1400, 1150, 35, 1.3),
]):
    spawn_mesh("Pumpkin_%d" % i, "SM_Pumpkin_A", unreal.Vector(x, y, 7 * s), (s, s, s), yaw)

# --- Greenhouse backdrop behind the fields ---
spawn_mesh("Greenhouse", "SM_GreenHouse", unreal.Vector(0, 1850, 0), (1.0, 1.0, 1.0), 0)
spawn_mesh("GreenhouseBarrel", "SM_GreenHouse_Barrel", unreal.Vector(380, 1240, 0), (1.3, 1.3, 1.3), 40)
spawn_mesh("GreenhouseBasket", "SM_GreenHouse_Basket", unreal.Vector(-420, 1230, 0), (1.6, 1.6, 1.6), -25)

# --- Frostscape dressing: hemlock forest around the farmyard, rocks, bushes, ferns, grass ---
import math
import random
rng = random.Random(42)
FS_MESH_DIR = "/Game/Frostscape/Meshes/"
fs_cache = {}


def fs_ground_mesh(label, mesh_name, x, y, scale, yaw):
    """Spawns a Frostscape mesh with its bounding-box bottom resting 2 cm into the ground."""
    mesh = fs_cache.get(mesh_name)
    if mesh is None:
        mesh = unreal.load_asset(FS_MESH_DIR + mesh_name)
        if mesh is None:
            unreal.log_warning("Frostscape mesh %s missing" % mesh_name)
            return None
        fs_cache[mesh_name] = mesh
    b = mesh.get_bounds()
    bottom = b.origin.z - b.box_extent.z
    z = -bottom * scale - 2.0
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    if actor is None:
        return None
    actor.set_actor_label(label)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    actor.static_mesh_component.set_static_mesh(mesh)

    # Frostscape meshes have a separate "Snow" material slot (snow caps). This is a summer farm,
    # so swap the snow material for the matching leaves material (rocks have no snow slot).
    if mesh_name.startswith(("SM_Hemlock", "SM_Bush", "SM_Fern")):
        materials = mesh.get_editor_property("static_materials")
        leaves_material = None
        snow_slot = None
        for slot_index, sm in enumerate(materials):
            mat = sm.get_editor_property("material_interface")
            if mat is None:
                continue
            mat_name = mat.get_name()
            if mat_name.endswith("_Leaves") or (mesh_name.startswith("SM_Fern") and "_Snow" not in mat_name):
                leaves_material = mat
            if "Snow" in mat_name:
                snow_slot = slot_index
        if leaves_material is not None and snow_slot is not None:
            actor.static_mesh_component.set_material(snow_slot, leaves_material)
    return actor


# Tree line (base scales keep the hemlocks roughly 9-14 m tall)
tree_species = [
    ("SM_Hemlock_A", 0.42), ("SM_Hemlock_B", 0.40), ("SM_Hemlock_C", 0.55),
    ("SM_Hemlock_D", 0.85), ("SM_Hemlock_E", 0.36), ("SM_Hemlock_F", 0.45),
]
tree_count = [0]


def add_tree(x, y, size_mult=1.0):
    mesh_name, base_scale = tree_species[rng.randrange(len(tree_species))]
    scale = base_scale * size_mult * rng.uniform(0.85, 1.15)
    fs_ground_mesh("Tree_%03d" % tree_count[0], mesh_name, x, y, scale, rng.uniform(0, 360))
    tree_count[0] += 1


# Back of the farm (behind the wheat field / greenhouse); keep the greenhouse footprint clear
for _ in range(18):
    x = rng.uniform(-2900, 2900)
    y = rng.uniform(1350, 2850)
    if -560 < x < 760 and y < 2720:
        continue
    add_tree(x, y, rng.uniform(0.95, 1.25))
# A few behind the greenhouse so the horizon is closed
for x in (-820, -180, 480, 1100):
    add_tree(x + rng.uniform(-80, 80), rng.uniform(2850, 3200), 1.1)

# Left / right sides
for _ in range(9):
    add_tree(rng.uniform(-2950, -1750), rng.uniform(-1350, 900), rng.uniform(0.9, 1.2))
    add_tree(rng.uniform(1750, 2950), rng.uniform(-1350, 900), rng.uniform(0.9, 1.2))

# Front (behind the player's spawn)
for _ in range(12):
    add_tree(rng.uniform(-2700, 2700), rng.uniform(-2850, -1420), rng.uniform(0.9, 1.2))

# Far silhouette ring
for i in range(10):
    angle = (i / 10.0) * 2.0 * math.pi + rng.uniform(-0.15, 0.15)
    radius = rng.uniform(3300, 3900)
    add_tree(radius * math.cos(angle), radius * math.sin(angle), 1.25)

# Dead trees and fallen branches just outside the fence
fs_ground_mesh("DeadTree_0", "SM_DeadTree", -1560, 520, 0.75, 25)
fs_ground_mesh("DeadTree_1", "SM_DeadTree", 1620, -780, 0.6, 200)
for i, (bx, by, yaw) in enumerate([(-1630, -420, 15), (1680, 260, 110), (-1600, 300, 200), (1660, -980, 45)]):
    fs_ground_mesh("Branch_%d" % i, "SM_Branch_%s" % "ABCD"[i], bx, by, 1.4, yaw)

# Rocks: big ones outside the fence, small ones tucked in the corners
rock_layout = [
    ("SM_Rock_F", -1580, 700, 1.5, 20), ("SM_Rock_E", 1640, 620, 1.4, 140),
    ("SM_Rock_C", -1720, -980, 1.6, 70), ("SM_Rock_F", 1780, -420, 1.6, 310),
    ("SM_Rock_E", -1470, 1080, 1.2, 95), ("SM_Rock_B", 320, -1185, 2.2, 0),
    ("SM_Rock_A", -320, -1190, 2.2, 60), ("SM_Rock_D", 1380, -940, 1.3, 30),
    ("SM_Rock_A", -1370, -980, 1.5, 160), ("SM_Rock_C", 1250, 660, 1.1, 250),
]
for i, (mesh_name, x, y, scale, yaw) in enumerate(rock_layout):
    fs_ground_mesh("Rock_%d" % i, mesh_name, x, y, scale, yaw)

# Bushes just outside the fence and in the corners
bush_layout = [
    ("SM_Bush_A", -1520, -1100, 1.3, 0), ("SM_Bush_B", 1530, -1090, 1.4, 80),
    ("SM_Bush_C", -1510, 760, 1.2, 200), ("SM_Bush_D", 1540, 760, 1.35, 10),
    ("SM_Bush_B", -1150, 860, 1.5, 45), ("SM_Bush_D", 1220, 880, 1.4, 130),
    ("SM_Bush_A", 430, 840, 1.3, 250), ("SM_Bush_C", -460, 850, 1.5, 300),
    ("SM_Bush_A", 1660, -260, 1.5, 170), ("SM_Bush_C", -1640, 140, 1.4, 60),
]
for i, (mesh_name, x, y, scale, yaw) in enumerate(bush_layout):
    fs_ground_mesh("Bush_%d" % i, mesh_name, x, y, scale, yaw)

# Grass tufts along the inside of the fence (never on the plots / walking lane) and outside it
grass_count = 0
for _ in range(34):
    x = rng.uniform(-1450, 1450)
    y = rng.choice([rng.uniform(-1125, -1050), rng.uniform(660, 725)])
    fs_ground_mesh("Grass_%02d" % grass_count, "SM_Grass_%s" % rng.choice("AB"), x, y, rng.uniform(1.3, 2.0), rng.uniform(0, 360))
    grass_count += 1
for _ in range(22):
    side = rng.choice([-1, 1])
    x = side * rng.uniform(1400, 1470)
    y = rng.uniform(-1080, 690)
    fs_ground_mesh("Grass_%02d" % grass_count, "SM_Grass_%s" % rng.choice("AB"), x, y, rng.uniform(1.3, 2.0), rng.uniform(0, 360))
    grass_count += 1
for _ in range(40):
    side = rng.choice([-1, 1])
    x = side * rng.uniform(1520, 1900)
    y = rng.uniform(-1350, 850)
    fs_ground_mesh("Grass_%02d" % grass_count, "SM_Grass_%s" % rng.choice("AB"), x, y, rng.uniform(1.6, 2.4), rng.uniform(0, 360))
    grass_count += 1
for _ in range(24):
    x = rng.uniform(-1600, 1600)
    y = rng.uniform(800, 1150)
    fs_ground_mesh("Grass_%02d" % grass_count, "SM_Grass_%s" % rng.choice("AB"), x, y, rng.uniform(1.6, 2.4), rng.uniform(0, 360))
    grass_count += 1

fern_layout = [
    (-1390, -1030, 1.5, 20), (-1230, -1040, 1.3, 80), (-880, -1030, 1.6, 150), (-620, -1020, 1.2, 220),
    (-250, -1030, 1.4, 300), (260, -1025, 1.3, 40), (700, -1035, 1.6, 100), (1120, -1020, 1.4, 180),
    (1380, -1040, 1.5, 250), (-1420, 690, 1.5, 10), (-980, 700, 1.3, 90), (-430, 705, 1.6, 160),
    (480, 700, 1.4, 230), (1000, 710, 1.5, 290), (1410, 690, 1.3, 15), (-1415, -260, 1.4, 70),
    (1420, -360, 1.5, 130), (-1420, 420, 1.3, 190), (1415, 430, 1.4, 260),
]
for i, (x, y, scale, yaw) in enumerate(fern_layout):
    fs_ground_mesh("Fern_%02d" % i, "SM_Fern_%s" % "ABCD"[i % 4], x, y, scale, yaw)

# Rocky outcrops / cliffs at the back corners behind the tree line
fs_ground_mesh("CliffBackLeft", "SM_Cliff_04", -2350, 1500, 1.0, 25)
fs_ground_mesh("CliffBackRight", "SM_Cliff_04", 2450, 1450, 1.1, 205)
fs_ground_mesh("CliffNorthWest", "SM_Cliff_03", -2000, 2400, 0.9, 60)
fs_ground_mesh("CliffNorthEast", "SM_Cliff_02", 2100, 2450, 0.85, 240)

les.save_current_level()
unreal.log("FarmMap created and saved.")
