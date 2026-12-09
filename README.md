<p align="center">
  <img src="docs/images/logo.png" alt="Minecraft Pocket Edition" width="548">
</p>

# Minecraft Pocket Edition 1.0.2.0 Code Restoration

![In-game gameplay](docs/images/ingame.png)

This project aims to restore leaked MCPE 1.0.2.0 code from Minecraft Dungeons to working condition and make it playable on desktop platforms (Linux and Windows).

---

## Screenshots & Gallery

| MCPE 1.0.2.1 JSON-UI Title Screen | The End & Ender Dragon Boss Fight |
| :---: | :---: |
| ![MCPE 1.0.2.1 JSON-UI Title Screen](docs/images/newgui.png) | ![The End & Ender Dragon Boss Fight](docs/images/screenshot-end2.png) |

| In-Game View (Post-implementation of 0.8.1-0.12 code) | Main Menu / UI (Post-implementation of 0.8.1-0.12 code) |
| :---: | :---: |
| ![In-game gameplay](docs/images/ingame.png) | ![Main Menu UI](docs/images/menu.png) |

| First Person View | Top-Down Renderer |
| :---: | :---: |
| ![First person view](docs/images/theworld.png) | ![Seen from above](docs/images/screenshot-renderer.png) |

| Chunk Side Layer | The End |
| :---: | :---: |
| ![Side view of a chunk](docs/images/SideLayer0.bmp) | ![The end](docs/images/screenshot-end.png) |

---

## What Works (Current Progress)

- **Native Desktop Ports:** CMake + GLFW + GLAD support for Linux and Windows (`--console` mode for CLI).
- **Chunk Pipeline, Lighting & Shaders:** Optimized chunk loading/unloading, meshing, world lighting (`WorldLighting`), smooth lighting, transparent liquids, and native MCPE shaders/materials.
- **Multi-Style UI & Native 1.0.2.1 JSON-UI Engine:** Live switching across **PC**, **MCPE 0.8.1**, **MCPE 1.0.2.1 Pocket**, and **MCPE 1.0.2.1 Classic** interfaces, powered by a Bedrock JSON-UI engine with full menus, dual HUDs, `.lang` localization, Skin & Cape Picker (including custom PNG skins/capes), Achievements, Store, and World/Seed screens.
- **Items, Crafting & Containers:** Full 1.0.2.1 item, potion, and enchantment roster with functional UIs for `Crafting Table`, `Chest`/`Ender Chest`, `Furnace`, `Anvil`, `Enchanting Table`, `Brewing Stand`, `Beacon`, `Dispenser`/`Dropper`/`Hopper`, `Sign`, and `Chalkboard`.
- **Redstone & Block Entities:** Native 20 Hz `CircuitSystem` redstone simulation (repeaters, comparators, pistons, rails, lamps, detectors) and 25 `BlockEntity` types with 3D renderers and world lighting.
- **Mobs, AI & Bosses:** All 42 MCPE 1.0.2.1 mobs with data-driven AI/loot tables, natural spawning, taming/riding/breeding, and boss fights (`Wither`, `Ender Dragon` + `EndDragonFight`).
- **Dimensions & Gameplay:** Overworld, Nether, and The End (`PortalForcer`, End Gateways), Elytra gliding and cape physics, 3 camera perspectives (First Person, Third Person Back & Front), combat, projectiles, fishing, TNT, status effects, dropped `ItemEntity` physics, and NameTags.
- **Full Persistence:** LevelDB persistence for worlds, chunks, entities/mobs, `BlockEntity` containers, `EndDragonFight` state, and player data (inventory, Ender Chest, effects, spawn, dimension), plus persistent options, skins, and capes (`options.txt`).

---

## About the Code & Leak Origin
On March 1, 2026, a major Minecraft source code leak occurred, including Legacy Console edition code, PE 0.6.1 code, and the full Minecraft Dungeons development repository. 

The Dungeons codebase contained part of Pocket Edition 1.0.2.0 (dating to 2016-2017). However, the code was partially incomplete because key subsystems had been stripped out and replaced with Unreal Engine 4 code:
- **`lib-deps/Renderer`**: Removed due to Unreal renderer conflicts; shaders, models, and textures have been decompiled/recreated.
- **`src/platform`**: Platform abstraction removed for UE4; partially restored.
- **`network` / `world/entity` / `world/level/block/entity` / `redstone`**: Heavily removed or not yet restored.

---

## Interesting Code Artifacts
- **Farlands (`FarlandsFeature.cpp`):** Intentional farlands implementation (different from Java Edition), mentioned alongside 'underworlds' as chunk post-processing steps.
- **HoloLens Demo Code (`GameType.h`, `Player.h/cpp`):** Leftover code from the HoloLens E3 Minecraft demo, including lighting abilities and special 'viewer' gamemodes.

---

## How to Compile & Run

### Linux
1. Place the `resource_packs` (and assets) from Minecraft Pocket Edition 1.0.0 inside `assets/`.
2. Configure and build from the repository root:
   ```bash
   cmake -S handheld/src -B build
   cmake --build build -j$(nproc)
   rm -f assets/minecraftpe && mv build/minecraftpe assets/minecraftpe
   ```
3. Run from inside `assets/`:
   ```bash
   cd assets && ./minecraftpe
   ```

### Windows
1. Place the assets folder from MCPE 1.0.0 inside the data folder (do not overwrite; include `resource_packs`).
2. Use `build_win32.bat` in `handheld/src` to generate a Visual Studio solution.
3. Compile and launch, then type `render` to go straight to the renderer or use the console.

---

## Optimizations & Performance
- **Greedy Meshing System:** Lossless per-subchunk greedy meshing across opaque blocks, leaves, and still water at all LODs (`RenderChunkBuilder`), with a 1D `GL_TEXTURE_BUFFER` (`TEXTURE_3`) smooth-lighting cell buffer + 0-fetch uniform fast-path, exact per-cell isotropic/directional texture rotation in shaders, and live toggle via Touch/PC UI or the `O` key.
- **Rendering & FPS Pipeline:** Underground un-skylit cave subchunk culling, static GPU cloud VBO (`sCloudVbo`), VAO/texture/material state caching (`Mesh`, `RenderChunk`), entity/item frustum culling, and branchless shader fast-paths.
- **Chunk Builder Pipeline:** Re-engineered `RenderChunkBuilder` and `RenderChunk` to optimize vertex generation, meshing, and prioritize chunk updates around the player.
- **World Lighting:** Refactored light propagation (`WorldLighting`) to eliminate redundant calculations and reduce lag spikes during world generation and block updates.
- **Block Tessellator Cache:** Expanded `BlockTessellatorCache` to reuse geometry data and avoid recalculating identical block faces.
- **JSON-UI Engine (`ui_1021`):** Pre-indexed `O(1)` definition resolution, prototype grid cloning, lazy instantiation for hidden tabs, texture/path caching, and viewport culling.
- **Rendering & Batching:** Improved mesh buffering and shader batching via `Mesh` and `renderer.cpp`, backed by `PerfTimer` telemetry.

---

## Current Limitations & Missing Features
- Online multiplayer / networking support is missing.
- Some items are not yet fully implemented.
- Certain block functionalities need completion.
- Ongoing rendering fixes and edge-case refinements.

---

## Contributing
Contributions are welcome! Create a pull request fixing an issue or restoring a feature. Try to reference Android builds near 1.0.2.0 with debug information when decompiling.

---

## Credits
- **Original Restoration (MCPE 1.0.0):** https://github.com/theaperturecat/MCPE-1.0.0-Restored
- **MCPE 0.8.1:** https://github.com/oldminecraftcommunity/MCPE-0.8.1
- **MCPE 0.12 HAL:** https://github.com/BrentDaMage/mcpe-engine
