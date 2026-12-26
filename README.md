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
- Save / load (host-authoritative): the host saves the day/time, every planted crop
  (type, plot cell, planter, growth stage, harvested state) and every player's money,
  inventory, hotbar and position to `Saved/SaveGames/FarmSave.sav`. The game autosaves
  every 60 s, when sleeping and on exit; if a save exists on startup the host picks
  `Devam et` (continue) or `Yeni oyun` (new game) on the HUD prompt
- Pure C++ Slate HUD (`SFarmHudWidget`): crosshair, money/inventory panel,
  day + clock and player label, fading toast messages, bottom seed hotbar, controls hint
- Dressed map (`Scripts/make_map.py`): the farmyard is built from Ultimate Farming meshes -
  a crate stack full of roses marked `Sell`, a produce counter with baskets (`Shop`), a wooden
  bed (`Bed`), a wooden fence around the yard, raised vegetable beds, and a backdrop with wheat,
  sunflowers, corn, pumpkins and the greenhouse. A ring of Frostscape hemlock trees, bushes,
  ferns, grass tufts, rocks and cliffs surrounds the yard. Farm plots wear the tilled-soil
  material from the pack (darkened and tiled), and the ground uses its grass/dirt material.

## Controls

| Input | Action |
| --- | --- |
| `W` `A` `S` `D` | Move |
| Mouse | Look |
| `Space` | Jump |
| `1` - `5` | Select hotbar seed slot |
| Left Mouse Button | Plant selected seed on your plot / harvest a ripe plant / sell at `Sell` / buy seed at `Shop` / sleep at `Bed` |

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
Config/               DefaultEngine / DefaultGame / DefaultInput
Scripts/make_map.py   Editor Python script that creates /Game/Maps/FarmMap
Content/Maps/         FarmMap.umap (ground, FarmPlot_P1/P2, Sell crates, Shop counter, Bed, Sun, Moon,
                      fence, raised beds, backdrop fields, greenhouse, Frostscape forest, sky, PlayerStarts)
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
   reads the local character every frame via attribute lambdas: money, inventory items,
   player label, hotbar slots (seed count and selected highlight), the GameState day/clock
   (`Gun 1  08:24`) and the last toast message (`LastMessage` / `LastMessageTime`).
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
   the save and resets clock, crops, plots and every connected player.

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

The rose and farm meshes/materials come from the paid **Ultimate Farming** pack and the
**Frostscape** environment pack (CropCraft Studios) and are **not included** in this repository.
The `Content/UltimateFarming` and `Content/Frostscape` folders are git-ignored. To run the game
locally, copy the assets from your own licensed copy of the packs into `Content/UltimateFarming/`
and `Content/Frostscape/`.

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

If the meshes are missing the project still compiles and runs; plants simply have no visible mesh
and the map generator falls back to the engine cube for missing props.
To use your own crops, subclass `APlant` and fill `StageMeshes` / `HarvestedMeshes` in the
constructor or in the editor.

## License

MIT - see [LICENSE](LICENSE).
