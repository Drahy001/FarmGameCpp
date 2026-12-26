# FarmGame (C++)

A first-person farming game prototype built from scratch in **Unreal Engine 5.8 with C++**.
This repository contains the C++ implementation of the core grid farming loop:

- Raycast from the first-person camera (left mouse button, 300 cm reach, trace complex)
- Two separate farm plots (`AFarmPlot`, one per player): each is its own soil slab with its
  own **50 x 100 cm grid** and its own occupied-cell list
- The GameMode gives every joining player their own plot and teleports them in front of it
- Planting on someone else's plot is rejected (`ServerPlant` checks `Plot == MyPlot`)
- Snap the hit point to the grid of the hit plot (cells clamped one step inside the slab)
- Reject a second plant on an already occupied grid cell
- Seeds are inventory items (`RoseSeed`): planting consumes one from the selected hotbar slot,
  the `Shop` adds one (`FHotbarSlot` maps a seed item to the plant class it spawns)
- Seed hotbar: slots 0-4 (keys `1`-`5`) hold seed types; the selected slot is replicated and the
  HUD shows all filled slots with the active one highlighted
- Server-authoritative planting, harvesting and hotbar selection (works as a listen server for 2-player co-op)
- Replicated day / time system (`AFarmGameState`, server-authoritative): a 24-hour clock
  (240 s per in-game day by default, i.e. one game hour every 10 s), a moving sun and day/night
  lighting (sunrise 06:00, sunset 18:00)
- Sleep in the bed actor tagged `Bed`: the clock jumps to 06:00 of the next day and the day
  advances for everyone on the server (including the co-op partner)
- Rose growth is tied to days: 4 stages, one stage per new in-game day (midnight or sleeping) -
  seedling, young bush, leafy bush without flowers (the harvested mesh), then blooming with roses -
  harvest when ripe, regrows one day after harvest (`DaysPerStage` / `RegrowDays` on `APlant`)
- RepNotify-based visual sync so every client sees the same plant stage
- Replicated per-player inventory (`UInventoryComponent`: `FInventoryItem` array)
- Money: sell every harvested rose at an actor tagged `Sell` (+10 each),
  buy one seed at an actor tagged `Shop` (-5 each)
- Plant ownership: a planted crop is owned by the player who planted it
  (`PlanterSlot`, replicated) and only that player can harvest it
- Resource gathering: gatherable trees (`Wood`) and rocks (`Stone`) around the farm. Left click
  gives +1 resource per hit, 3 hits deplete the node (it hides) and it respawns at the start of
  the next in-game day. Node state (hits / depleted day) is replicated and saved
- Toy Maker workshop crafting: interact with the workbench (table or anything on it) to open the
  two-column `ATOLYE` panel. All recipes are server-authoritative (`ServerCraft`, costs validated,
  one-time upgrades rejected if already owned):
  - `Tarla citi` (20 Odun + 10 Tas) - wooden fence around your plot (replicated visual, also after plot growth)
  - `Guberli toprak` (20 Odun + 15 Tas + 60 Para) - plants grow/regrow 2 steps per day
  - `Otomatik hasat` (25 Odun + 25 Tas + 100 Para) - ripe roses are auto-harvested at dawn
  - `Gul tohumu x3` (6 Odun + 2 Tas) - repeatable seed crafting
  - `Tarla buyutme` (40 Odun + 30 Tas + 120 Para) - plot grows from 1000 to 1400 cm (more cells)
  - `Yeni tarla ac` (60 Odun + 40 Tas + 250 Para) - spawns a second 1000 x 1000 plot for you
    (east of the farm for Player 1, west for Player 2) that only you can plant on and harvest
  - `Masa` (14 Odun), `Sandalye` (6 Odun), `Cit (parca)` (4 Odun), `Sandik` (8 Odun + 2 Tas) and
    `Fener` (6 Odun + 4 Tas, warm point light) - repeatable build items added to the inventory
  - `Gul buketi` (3 Gul) - turns harvested roses into bouquets that sell for 35 each
- Build mode & placed props: crafted build items are placed from the second hotbar (keys `6`-`0`:
  Masa, Sandalye, Cit, Sandik, Fener). Selecting a slot with stock shows a live ghost preview at
  the aim point on the ground; left click asks the server (`ServerPlaceBuildItem`) to spawn a
  replicated `APlacedProp`, consume one item and put the tool away when the stack runs dry.
  Selecting a seed slot (`1`-`5`) turns build mode off.
- Save / load (host-authoritative): the host saves the day/time, every planted crop
  (type, plot cell, planter, growth stage, harvest state, tool upgrades), resource node state,
  placed build props (table/chair/fence/crate/lamp with position + rotation), plot upgrades
  (fence, expanded soil), unlocked extra plots and every player's money, inventory, hotbar,
  upgrades and position to `Saved/SaveGames/FarmSave.sav`. The game autosaves every 60 s, when
  sleeping and on exit (player state is also captured every 1.5 s so closing the window keeps
  everybody's money/inventory); if a save exists on startup the host picks `Devam et` (continue)
  or `Yeni oyun` (new game) on the HUD prompt
- Pure C++ Slate HUD (`SFarmHudWidget`): crosshair, compact money + always-visible resource
  counts (Gul / Buket / Odun / Tas / Tohum), day + clock + player label, fading toast messages,
  seed hotbar (1-5), build hotbar (6-0), controls hint and an **inventory window opened with
  `I`**: scrollable with the mouse wheel, one card per owned item showing its name, count
  (`Adet: N`) and description, plus a hover tooltip repeating the item name, count and
  description (e.g. hover `Gul` -> `Gul`, `Adet: 7`, what it is used for)
- Dressed map (`Scripts/make_map.py`): the farmyard is built from Ultimate Farming meshes -
  a crate stack full of roses marked `Sell`, a produce counter with baskets (`Shop`), a wooden
  bed (`Bed`), a wooden fence around the yard (with a gate on the east side), raised vegetable
  beds, and a backdrop with wheat, sunflowers, corn, pumpkins and the greenhouse. A ring of
  Frostscape hemlock trees, bushes, ferns, grass tufts, rocks and cliffs surrounds the yard.
  Outside the east gate stands a **Toy Maker Workshop** built from the ToyWorkshop pack: a small
  wooden cabin (floor, plank walls, corrugated roof, light, open 2 m doorway) furnished with a
  workbench, tool board, lathe, drawers, chair, paint cans, cardboard boxes and hand-made toys
  (doll house, train, duck, boat, plane, tools). Farm plots wear the tilled-soil material from
  the pack (darkened and tiled), and the ground uses its grass/dirt material.

## Controls

| Input | Action |
| --- | --- |
| `W` `A` `S` `D` | Move |
| Mouse | Look |
| `Space` | Jump |
| `1` - `5`, `Q`, `E` | Select seed hotbar slot (turns build mode off) |
| `R` | Water the plant under the crosshair (needs a watering can and water in the tank) |
| `I` | Open / close the inventory window (square item grid, mouse wheel scrolls, hover shows the description) |
| Right Mouse Button | Take everything out of the crate you are aiming at |
| `6` - `0` | Select build slot: Masa, Sandalye, Cit, Sandik, Fener (shows a ghost preview) |
| `I` | Open / close the inventory window (mouse wheel scrolls the list, hover for item tooltip) |
| Left Mouse Button | Plant selected seed on your plot / harvest a ripe plant / gather Wood or Stone / refill water at the well / deliver the order at the order board / switch a placed lamp / put items into a crate / open the workshop panel (workbench) / place the selected build item / sell at `Sell` / buy seed at `Shop` / sleep at `Bed` |

## Project structure

```
Source/FarmGame/
  FarmGameMode.*      GameMode: pawn/HUD/GameState, plot assignment, save/load, Continue/New game prompt
  FarmGameState.*     AFarmGameState: replicated day counter, 24h clock, sleep, sun/day-night light
  FarmSaveGame.*      UFarmSaveGame: save data structs (plants + players + day/time)
  FarmPlot.*          AFarmPlot: per-player soil slab with its own grid and occupied cells (soil material)
  FarmHUD.*           Hosts the Slate HUD widget in the local player's viewport
  UI/FarmHudWidget.*  SFarmHudWidget: pure C++ Slate HUD (crosshair, panel, toast)
  FarmCharacter.*     First-person character: input, raycast, grid snap, sell/buy, RPCs
  InventoryComponent.* UInventoryComponent: replicated item list (FInventoryItem array)
  Plant/Plant.*       APlant: growth stages, ripe check, harvest, regrow, replication
  Plant/Rose.*        ARose: data-only subclass with rose stage/harvested meshes
  ResourceNode.*      AResourceNode: gatherable tree/rock (hits, depletion, daily respawn, save state)
  PlacedProp.*        APlacedProp: player-built table/chair/fence/crate/lamp (replicated, lamp light)
Config/               DefaultEngine / DefaultGame / DefaultInput
Scripts/make_map.py   Editor Python script that creates /Game/Maps/FarmMap
Content/Maps/         FarmMap.umap (ground, FarmPlot_P1/P2, Sell crates, Shop counter, Bed, Sun, Moon,
                      fence + east gate, raised beds, backdrop fields, greenhouse, Frostscape forest,
                      Wood/Stone resource nodes, Toy Maker Workshop, sky, PlayerStarts)
```

## How it works

1. **Input** - `AFarmCharacter::OnInteractPressed` traces from the camera.
2. **Plot hit** - hitting an `AFarmPlot` converts the impact point to a plot-local cell
   (`AFarmPlot::WorldToCell`: round relative to the plot origin, clamped inside the slab).
3. **Hotbar & ServerPlant (Reliable Server RPC)** - `Hotbar` is an array of `FHotbarSlot`
   (`SeedItemName` + `PlantClass`); slot 0 is `RoseSeed` -> `ARose` (more crops can be added by
   pushing another slot in the constructor). Keys `1`-`5` call `ServerSelectHotbarSlot`, which
   validates the index against the server-side hotbar and replicates `SelectedHotbarSlot`.
   `ServerPlant` takes the hit plot and the cell. The server rejects plots that are not `MyPlot`,
   occupied cells (`Plot->IsCellOccupied`) and players without the selected seed; otherwise it
   consumes one seed from the inventory, occupies the cell and spawns the selected `PlantClass`
   at `Plot->CellToWorld(Cell, PlotZ)`.
   `AFarmGameMode::HandleStartingNewPlayer` assigns plots in join order (plot 0 = Player 1,
   plot 1 = Player 2) and teleports the player 760 cm in front of it.
4. **Day cycle & sleep** - `AFarmGameState` is the replicated GameState (`GameStateClass` on the
   GameMode). The server advances `TimeOfDay` every tick (`24 * DeltaSeconds / DayLengthSeconds`
   hours); reaching 24 starts the next `Day`. The clock, `Day` and `TimeOfDay` replicate to every
   client. On every machine `ApplySun` rotates the directional light tagged `Sun` (pitch 0 at
   06:00, -90 at noon, -180 at 18:00) and fades its intensity/color between warm daylight and
   off below the horizon; a second directional light tagged `Moon` (not an atmosphere sun light,
   so the sky darkens) takes over at night with dim blue light and stays at least 25 degrees
   above the horizon so dusk never goes pitch black. Hitting an actor tagged `Bed` calls
   `ServerSleep`, which runs `SleepUntilMorning()` (next day, clock = `WakeUpHour` = 06:00) and
   shows a toast to all players.
5. **Day-based plant growth** - `APlant` ticks on the server only to watch `AFarmGameState::Day`.
   Whenever the day number increases (midnight or sleep), `OnNewDay()` runs: a growing plant
   accumulates `StageDays` and advances one stage per `DaysPerStage` days, a harvested plant
   accumulates `HarvestedDays` and becomes ripe again after `RegrowDays` days. A rose goes
   `Starter -> B -> SM_Rose_C_Harvested (leafy, no roses) -> SM_Rose_C (blooming, ripe)`, so the
   roses only appear one day after the bush has fully grown. `GrowthStage` and
   `bHarvested` are replicated with `OnRep_VisualState`, which updates the static mesh on every
   client.
6. **Harvest** - the hit plant is sent to the server via `ServerHarvest`. The server checks
   `Plant->CanBeHarvestedBy(this)` (the plant's `Owner` must be the harvester; wild plants without
   an owner are free for all). If `IsRipe()` is true, the harvested mesh is shown, one rose is
   added to the inventory; the plant becomes ripe again on a later day.
7. **Inventory & money** - the inventory is replicated (`TArray<FInventoryItem>`; Unreal does not
   support replicating `TMap`). `ServerSell` (actor tagged `Sell`) removes all roses and adds
   `count * RoseSellPrice` money; `ServerBuySeed` (actor tagged `Shop`) spends `SeedPrice` and
   adds one seed of the selected hotbar slot to the inventory. `Money` is a replicated int on the
   character.
8. **HUD** - `AFarmHUD` adds `SFarmHudWidget` (Slate) to the local player's viewport. The widget
   reads the local character every frame via attribute lambdas: money, quick resource counts,
   player label, seed hotbar slots (count + selected highlight), build hotbar slots (crafted
   item counts + selected highlight), the GameState day/clock (`Gun 1  08:24`) and the last
   toast message (`LastMessage` / `LastMessageTime`). `I` toggles the inventory window
   (`bInventoryMenuOpen` on the character, `FInputModeGameAndUI` so the cursor stays free while
   keys still reach the game; clicks on the world are ignored while it is open). It lists the
   known item ids in an `SScrollBox` (mouse wheel scrolls; a visible scrollbar shows when the
   list overflows), each owned item as a card with name, description and `Adet: N`, wrapped in
   an `SToolTip` with the same title + `Adet: N` + description, and a `Kapat (I)` button.
9. **Save / load** - `UFarmSaveGame` stores `Day`, `TimeOfDay`, an array of
   `FFarmPlantSaveData` (plant class, plot index, grid cell, planter slot, growth stage,
   harvested flag, stage/regrow day counters, last-seen day) and an array of
   `FFarmPlayerSaveData` (player slot, money, inventory, hotbar slot, location, view
   rotation). `AFarmGameMode::SaveGame` runs on the host: it syncs each plant to the
   current day first, captures connected players (keeping saved data of offline slots)
   and writes the `FarmSave` slot. It is called when the host sleeps, every
   `AutoSaveIntervalSeconds` (60 s) and on exit. Plants remember their planter by player
   slot (`PlanterSlot`), so ownership survives a reload even before the player reconnects.
   On startup a found save is held behind the host-only prompt (`Devam et` / `Yeni oyun`,
   mouse released via `FInputModeUIOnly`); `Devam et` restores clock, plants and players
   (late joiners get their saved data in `HandleStartingNewPlayer`), `Yeni oyun` deletes
   the save and resets clock, crops, plots, resource nodes and every connected player.
10. **Resource gathering** - `AResourceNode` actors (8 trees with `ResourceType = "Wood"` and
    8 rocks with `"Stone"`, placed by `Scripts/make_map.py` with a stable `NodeIndex`) are traced
    like plants. Left click calls `ServerHitResourceNode` (rough reach check), which runs
    `AResourceNode::Hit`: it adds `YieldPerHit` of `ResourceType` to the inventory and reduces the
    replicated `HitsRemaining`. At 0 the node sets `bDepleted` (hidden, no collision) and
    remembers the day; `Tick` on the server restores it when the GameState day moves past that
    day. `OnRep_State` hides/shows the mesh on every client.
11. **Workshop crafting & upgrades** - the Toy Maker workbench (the metal table and every prop on
    it) is tagged `Workshop`. Left clicking it opens the local Slate `ATOLYE` panel
    (`bCraftingMenuOpen`, mouse cursor released with `FInputModeUIOnly`; `Kapat` closes and
    restores game input). The 12 recipes live in `AFarmCharacter::GetCraftRecipes()` and are shown
    in two columns; the HUD shows title, description, cost (Wood / Stone / Money / Rose) and an
    `Uret` / `Alindi` / `Yetersiz` button. Clicking calls `ServerCraft(RecipeIndex)` ->
    `CraftRecipe`, which validates ownership (one-time recipes cannot be bought twice), verifies
    the cost against the replicated inventory + money, deducts it and applies the effect:
    `MyPlot->SetFenced` (fence segments built from `SM_Fence`, replicated through
    `OnRep_Visual`), `bFastGrowth` (plants advance 2 steps per day; `APlant::OnNewDay` uses
    `StepsPerDay = 2`), `bAutoHarvest` (ripe plants are collected into the planter's inventory at
    dawn), seed items, `MyPlot->SetPlotSize(1400)`, `AFarmGameMode::EnsureExtraPlot` which
    spawns the player's extra `AFarmPlot` (PlotIndex 2 for slot 0 east at `(2700, 500)`, PlotIndex
    3 for slot 1 west at `(-2700, 500)`), a build item in the inventory (Table, Chair, Fence,
    Crate, Lamp) or a bouquet (`Bouquet`, 3 roses -> 1, sells for 35; `ServerSell` now sells roses
    and bouquets together). Plots carry a replicated `OwnerSlot`, and planting checks
    `Plot->CanBeUsedBy(PlayerSlot)`, so both the main plot and the extra plot accept only their
    owner's seeds.
12. **Build mode & placed props** - build items live in the inventory and are selected with keys
    `6`-`0` (`SelectedBuildSlot`, replicated; -1 = off; selecting a seed slot resets it). Every
    frame on the locally controlled player, `AFarmCharacter::UpdateBuildPreview` raycasts 600 cm
    from the camera and positions a non-colliding ghost mesh (`BuildPreview`) at the hit point
    (top-facing surfaces only, not on plants/nodes/characters, bottom of the mesh resting on the
    surface). Left click calls `ServerPlaceBuildItem(Location, Rotation)`, which validates reach
    (700 cm), stock and mesh, consumes one item, spawns a replicated `APlacedProp`
    (`PlacedProp.*`: `PropId` replicated, `OnRep_PropId` sets mesh/scale; the Lamp prop enables a
    warm `UPointLightComponent`) and turns build mode off when the last item of the stack was
    used. Placed props are saved in `UFarmSaveGame::PlacedProps` (save version 3) and restored on
    load / cleared on `Yeni oyun`; the save buffer also captures connected players every 1.5 s
    (`GameMode::Tick` -> `StorePlayerState`) so a window close keeps their latest state.
13. **New crops** - `Plant/Crops.*` adds Wheat, Corn, Tomato, Strawberry, Pumpkin and Sunflower
    (UltimateFarming stage meshes). Each has its own seed item, growth speed and regrow time and
    sells for 6-22 (`AFarmCharacter::GetItemSellPrice`). The seed hotbar has 7 slots (keys `1`-`5`,
    `Q`, `E`); the shop sells whichever seed is selected. The `Tohum paketi` recipe gives 2 of each.
14. **Watering** - craft `Sulama kabi` (4 Odun + 2 Tas) once, then aim at a plant and press `R`.
    The tank (`WaterTank`, 10 units, replicated and saved) is refilled by clicking the well (the
    actor tagged `Well`). A plant that was not watered during a day is thirsty (`APlant::bThirsty`)
    and only grows on every other day. The watered and thirsty state of each plant is saved.
15. **Daily co-op order** - `AFarmGameState::CurrentOrder` (replicated) picks one of five orders per
    day, e.g. `3 Buket + 5 Domates -> 250 para`. Click the order board (actor tagged `Orders`) to
    deliver: items are taken from both players' inventories, the requester gets the money. The
    order day and its delivered state are saved and restored.
16. **Placed prop functions** - clicking a placed lamp switches it on/off (replicated, saved). A
    placed crate stores your inventory when you click it (except the watering can and placeable
    items); right click takes everything back. Crate contents and lamp state are saved. Tables and
    chairs are decoration only; animal pens are not implemented.
17. **HUD extras** - compass at the top center, today's order on the top right, seed/build item
    description above the hotbar, and the stats panel shows farm level, XP, harvest count and water.
18. **Farm level (XP)** - harvests give 10 XP, crafting 5 XP, a delivered order 40 XP; every 100 XP
    is a new level (`AFarmCharacter::GetFarmLevel`). Recipes have a `RequiredLevel` (the workshop
    shows `Seviye N` for locked recipes). Save version is 4 (XP, harvests, water tank, lamp and
    crate contents).

## Co-op test

In the editor click the three dots next to **Play** -> set **Number of Players: 2** and
**Net Mode: Play As Listen Server**, then Play. Player 1 spawns in front of `FarmPlot_P1`
(left) and Player 2 in front of `FarmPlot_P2` (right), with the sell crate and seed shop stall
between the plots. Each player has their own money/inventory, can only plant on and harvest
from their own plot, and can only harvest the plants they planted themselves. The bed (`Bed`)
is in front of the plots next to the sell crate; sleeping advances the day for both players and
grows every plant on the map by one day. The host writes `Saved/SaveGames/FarmSave.sav`; on the
next launch the host chooses `Devam et` to restore both players' money, inventories, positions
and all crops (the second player gets their saved data when they connect).

## Previewing a time of day (launch options)

Append any of these to the launch command line (standalone `-game` or `UnrealEditor-Cmd.exe`):

| Option | Effect |
| --- | --- |
| `-FarmStartHour=21` | Start the clock at 21:00 instead of 08:00 (fractions work: `17.5` = 17:30) |
| `-FarmDayLength=60` | Real seconds for a full day (default `240`; `60` = fast cycle) |
| `-FarmStartDay=3` | Start on a later day number |
| `-FarmAutoSave=15` | Seconds between automatic saves (default `60`; `0` = only on sleep and exit) |
| `-FarmScreenshot=C:\shots\farm.png` | Dev helper: write an in-game screenshot after `-FarmScreenshotDelay=5` seconds |
| `-FarmShotYaw=40` / `-FarmShotPitch=-10` | Dev helper: turn the host camera (degrees) before the `-FarmScreenshot` capture |
| `-FarmShotX=2700` / `-FarmShotY=500` / `-FarmShotZ=98` | Dev helper: teleport the host pawn before the `-FarmScreenshot` capture |
| `-FarmScreenshotQuit` | Dev helper: exit the game right after the `-FarmScreenshot` capture |

Example (PowerShell):

```
& "C:\Users\bozde\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" `
  "C:\unrealproject\FarmGameCpp\FarmGame.uproject" /Game/Maps/FarmMap -game -windowed -ResX=1280 -ResY=720 `
  -FarmStartHour=21
```

## Dev console (host)

When running as the listen server host you can also press `~` to open the Unreal console:

| Command | Effect |
| --- | --- |
| `FarmSleep` | Sleep until 06:00 of the next day (same as using the bed) |
| `FarmSetTime 19` | Jump the clock to the given hour (0-24); e.g. `17.5` = 17:30 to preview the evening light |
| `FarmSetDayLength 60` | Real seconds for a full day (default `240`); e.g. `30` to watch a fast day/night cycle |
| `FarmSave` | Write the save file now (same as the autosave) |
| `FarmGiveWood 100` | Give wood to the host player (testing) |
| `FarmGiveStone 100` | Give stone to the host player (testing) |
| `FarmGiveMoney 500` | Give money to the host player (testing) |
| `FarmGiveRose 9` | Give harvested roses to the host player (testing bouquet crafting) |
| `FarmCraft 0` | Craft workshop recipe by index: 0 Tarla citi, 1 Guberli toprak, 2 Otomatik hasat, 3 Tohum x3, 4 Tarla buyutme, 5 Yeni tarla, 6 Masa, 7 Sandalye, 8 Cit parca, 9 Sandik, 10 Fener, 11 Gul buketi |
| `FarmWorkshop` | Open the workshop crafting panel on the host screen |
| `FarmBuild 0` | Select build slot 0-4 (same as keys 6-0) |
| `FarmInventory` | Toggle the inventory window (same as the `I` key) |
| `FarmAddXP 100` | Give farm XP to the host player (testing level-gated recipes) |
| `FarmWater` | Refill the host player's water tank |

Any of the commands above can also be run at startup with `-ExecCmds="FarmGiveWood 200,FarmGiveStone 200,FarmCraft 4"`.

## Build & run

1. Install Unreal Engine 5.8 and a supported C++ toolchain (Visual Studio 2022+ with the
   "Game development with C++" workload).
2. Right-click `FarmGame.uproject` -> **Generate Visual Studio project files**.
3. Build the `FarmGameEditor` target (or open the project and let the editor compile it).
4. Open `/Game/Maps/FarmMap` and press **Play**.

To regenerate the test map (adds the plots, sell crate, shop stall, bed, sun tag, sky and player
starts; safe to re-run on an existing map, it clears the level actors first):

```
UnrealEditor-Cmd.exe FarmGame.uproject -ExecutePythonScript=Scripts/make_map.py -unattended -nosplash
```

## Content notice

The rose and farm meshes/materials come from the paid **Ultimate Farming** pack, the
**Frostscape** environment pack and the **ToyWorkshop** (Toy Maker Workshop) pack (CropCraft
Studios) and are **not included** in this repository. The `Content/UltimateFarming`,
`Content/Frostscape` and `Content/ToyWorkshop` folders are git-ignored. To run the game locally,
copy the assets from your own licensed copy of the packs into those folders.

From **Ultimate Farming**:

- `Meshes/SM_Rose_Starter`, `SM_Rose_B`, `SM_Rose_C`, `SM_Rose_C_Harvested`, `SM_Rose_A_Harvested`
- `Meshes/` props used by the map: `SM_WoodenCrate`, `SM_Fence`, `SM_Planter_A_03`, `SM_GreenHouse`,
  `SM_GreenHouse_Barrel`, `SM_GreenHouse_Basket`, `SM_GreenHouse_Watercan`, `SM_Wheat_D`,
  `SM_Sunflower_C`, `SM_Corn_C`, `SM_Pumpkin_A`, `SM_Tomatoes_C`, `SM_Strawberry_A`,
  `SM_Lettuce_C`, `SM_Pepper_C`, `SM_Load_of_Tomatoes_A`, `SM_Load_of_Pepper`, `SM_Load_of_Grape`
- `Materials/` (including `MasterMaterials/M_Foliage`, `M_Showcase`), `MI_Rose*`,
  `MI_GreenSappling_A`, `MI_Planter_A`, `MI_Ground`, `MI_FertileGround` and the textures they use

From **Frostscape**:

- `Meshes/SM_Hemlock_A..F`, `SM_Bush_A..D`, `SM_Fern_A..D`, `SM_Grass_A/B`, `SM_Rock_A..F`,
  `SM_Branch_A..E`, `SM_DeadTree`, `SM_Cliff_01..04`
- `Materials/` and `Textures/` they reference

From **ToyWorkshop** (Toy Maker Workshop):

- `Meshes/` used by the workshop: `SM_Floor`, `SM_Wall`, `SM_Roof`, `SM_Light_01`, `SM_MetalTable`,
  `SM_ToolBoard`, `SM_Train_01`, `SM_DollHouse`, `SM_Duck_Toy`, `SM_SmallBoat`, `SM_Plane_Toy_01`,
  `SM_PaintCan_01..03`, `SM_Mallet`, `SM_HackSaw`, `SM_HandPlane`, `SM_PaintBursh_01`,
  `SM_CubbyDraw`, `SM_Lathe`, `SM_Chair`, `SM_CardboardBox_01/02`, `SM_Bin`, `SM_Ladder`
- `Materials/` and `Textures/` they reference

If the meshes are missing the project still compiles and runs; plants simply have no visible mesh
and the map generator falls back to the engine cube for missing props.
To use your own crops, subclass `APlant` and fill `StageMeshes` / `HarvestedMeshes` in the
constructor or in the editor.

## License

MIT - see [LICENSE](LICENSE).
