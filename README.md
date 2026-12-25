# FarmGame (C++)

A first-person farming game prototype built from scratch in **Unreal Engine 5.8 with C++**.
This repository contains the C++ implementation of the core grid farming loop:

- Raycast from the first-person camera (left mouse button, 300 cm reach, trace complex)
- Plant on surfaces tagged `Soil`
- Snap the hit point to a **50 x 100 cm grid** (Z kept from the ground hit)
- Reject a second plant on an already occupied grid cell
- Seeds are inventory items (`RoseSeed`): planting consumes one, the `Shop` adds one
- Server-authoritative planting and harvesting (works as a listen server for 2-player co-op)
- Rose growth through 3 stages (5 s per stage), harvest when ripe, regrow after 10 s
- RepNotify-based visual sync so every client sees the same plant stage
- Replicated per-player inventory (`UInventoryComponent`: `FInventoryItem` array)
- Money: sell every harvested rose at an actor tagged `Sell` (+10 each),
  buy one seed at an actor tagged `Shop` (-5 each)
- Plant ownership: a planted crop is owned by the player who planted it
  (`SetOwner`) and only that player can harvest it
- Pure C++ Slate HUD (`SFarmHudWidget`): crosshair, money/inventory panel,
  player label, fading toast messages, controls hint

## Controls

| Input | Action |
| --- | --- |
| `W` `A` `S` `D` | Move |
| Mouse | Look |
| `Space` | Jump |
| Left Mouse Button | Plant on `Soil` / harvest a ripe plant / sell at `Sell` / buy seed at `Shop` |

## Project structure

```
Source/FarmGame/
  FarmGameMode.*      GameMode: sets the C++ pawn and HUD
  FarmHUD.*           Hosts the Slate HUD widget in the local player's viewport
  FarmCharacter.*     First-person character: input, raycast, grid snap, sell/buy, RPCs
  InventoryComponent.* UInventoryComponent: replicated item list (FInventoryItem array)
  HUD / UI:           FarmHUD hosts SFarmHudWidget (pure Slate, no UMG asset needed)
  Plant/Plant.*       APlant: growth stages, ripe check, harvest, regrow, replication
  Plant/Rose.*        ARose: data-only subclass with rose stage/harvested meshes
Config/               DefaultEngine / DefaultGame / DefaultInput
Scripts/make_map.py   Editor Python script that creates /Game/Maps/FarmMap
Content/Maps/         FarmMap.umap (Soil floor, Sell crate, Shop stall, sun, sky, PlayerStart)
```

## How it works

1. **Input** - `AFarmCharacter::OnInteractPressed` traces from the camera.
2. **Soil hit** - the impact point is snapped: `Cell = (round(X / 50), round(Y / 100))`,
   `SnapLocation = (Cell.X * 50, Cell.Y * 100, ImpactPoint.Z)`.
3. **ServerPlant (Reliable Server RPC)** - rejects occupied cells (`OccupiedCells`) and players
   without seeds; otherwise spawns an `ARose` at the snapped location.
4. **APlant** - starts at stage 0 and advances every `GrowthInterval` seconds until the last
   stage. `GrowthStage` and `bHarvested` are replicated with `OnRep_VisualState`, which updates
   the static mesh on every client. All timers run only on the server.
5. **Harvest** - the hit plant is sent to the server via `ServerHarvest`. The server checks
   `Plant->CanBeHarvestedBy(this)` (the plant's `Owner` must be the harvester; wild plants without
   an owner are free for all). If `IsRipe()` is true, the harvested mesh is shown, one rose is
   added to the inventory, and a `RegrowDelay` timer restores the ripe stage.
6. **Inventory & money** - the inventory is replicated (`TArray<FInventoryItem>`; Unreal does not
   support replicating `TMap`). `ServerSell` (actor tagged `Sell`) removes all roses and adds
   `count * RoseSellPrice` money; `ServerBuySeed` (actor tagged `Shop`) spends `SeedPrice` and
   adds one `RoseSeed` to the inventory. `Money` is a replicated int on the character.
7. **HUD** - `AFarmHUD` adds `SFarmHudWidget` (Slate) to the local player's viewport. The widget
   reads the local character every frame via attribute lambdas: money, inventory items,
   player label, and the last toast message (`LastMessage` / `LastMessageTime`).

## Co-op test

In the editor click the three dots next to **Play** -> set **Number of Players: 2** and
**Net Mode: Play As Listen Server**, then Play. Two players spawn at `PlayerStart` and
`PlayerStart2`; each has their own money/inventory and can only harvest the plants they
planted themselves.

## Build & run

1. Install Unreal Engine 5.8 and a supported C++ toolchain (Visual Studio 2022+ with the
   "Game development with C++" workload).
2. Right-click `FarmGame.uproject` -> **Generate Visual Studio project files**.
3. Build the `FarmGameEditor` target (or open the project and let the editor compile it).
4. Open `/Game/Maps/FarmMap` and press **Play**.

To regenerate the test map:

```
UnrealEditor-Cmd.exe FarmGame.uproject -ExecutePythonScript=Scripts/make_map.py -unattended -nosplash
```

## Content notice

The rose meshes/materials used by `ARose` come from the paid **Ultimate Farming** pack
(CropCraft Studios) and are **not included** in this repository. The `Content/UltimateFarming`
folder is git-ignored. To run the game locally, copy the following assets from your own licensed
copy of the pack into `Content/UltimateFarming/`:

- `Meshes/SM_Rose_Starter`, `SM_Rose_B`, `SM_Rose_C`, `SM_Rose_C_Harvested`, `SM_Rose_A_Harvested`
- `Materials/` (including `MasterMaterials/M_Foliage`), `MI_Rose*`, `MI_GreenSappling_A`
- The textures referenced by those materials

If the meshes are missing the project still compiles and runs; plants simply have no visible mesh.
To use your own crops, subclass `APlant` and fill `StageMeshes` / `HarvestedMeshes` in the
constructor or in the editor.

## License

MIT - see [LICENSE](LICENSE).
