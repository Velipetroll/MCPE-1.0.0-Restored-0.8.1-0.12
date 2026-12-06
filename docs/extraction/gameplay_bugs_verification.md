# Verificación QA Independiente — Gameplay Bugs (Prioridades 1, 2 y 3)

**Rama:** `retry`  
**Especificación:** `docs/extraction/gameplay_bugs_audit.md`  
**Estado:** **APROBADO (100% VERIFICADO EN CÓDIGO, ASSETS Y EJECUCIÓN EN VIVO)**

---

## 1. Compilación y Pruebas Obligatorias en Vivo (Post-Fixes Finales)

| Prueba | Comando | Resultado | Estado |
| :--- | :--- | :--- | :--- |
| Compilación | `cmake --build build -j$(nproc)` | `BUILD_EXIT=0` (`[100%] Built target minecraftpe`) | PASS |
| Test A (Arranque / menú) | `(cd build && timeout 6s ./minecraftpe)` | `TEST_A_EXIT=124` (sin `SIGSEGV`/`SIGABRT`) | PASS |
| Test B (Generación + 30 frames) | `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30) && rm -rf build/worlds/_smoke_test` | `TEST_B_EXIT=0` (sin `TileEntityType`/`AABB`/`Unknown category`/crashes) | PASS |
| Auditoría física de texturas | 143 rutas `textures/*.png|.tga` en `MobSystem.cpp`, `BoatSystem.h`, `MinecartSystem.h`, `ProjectileTntSystem.h`, `renderer.cpp`, `InventoryScreens.cpp` | `143/143` presentes en `assets/` (`MISSING: []`) | PASS |
| Auditoría de eventos de sonido | Eventos de portales, `ItemFrame`, `NoteBlock`, `Cauldron`, `Anvil`, `Orb`, `Ghast` en `assets/sounds/sounds.json` | 100% existentes | PASS |

---

## 2. Cobertura Auditada por Prioridad

### Prioridad 1A — Élitros (Orientación 3D, Física de Planeo y Desgaste)
- `handheld/src-client/win/renderer.cpp`: eliminada inversión doble de élitros en `renderWorldSteve3D`, añadido cabeceo/alabeo en planeo (`mFallFlyTicks + mAlpha`), aerodinámica 1:1 en `Camera::runMobTravel` (`-0.08f + liftForce * 0.06f`, conversión vertical/horizontal, `0.99f`/`0.98f` drag), daño `FlyIntoWall` por colisión horizontal y desgaste de 1 durabilidad cada 20 ticks con soporte de Unbreaking (`id == 17`).
- `handheld/src/common/client/game/MobSystem.cpp`: `renderElytra` 1:1 con `ElytraModel::prepareMobModel` (`k = 1 - pow(-ny, 1.5)` y amortiguación `0.1f`).

### Prioridad 1B — Portales (Nether y The End) y Cambio de Dimensión
- `handheld/src/common/world/level/PortalForcer.{h,cpp}` añadido a `handheld/src/CMakeLists.txt`: `findPortal`, `createPortal`, plataforma segura `4x3` y `createEndSpawnPlatform` en `(100, 48, 0)`.
- `handheld/src-client/win/renderer.cpp`: detección en `Camera::tick` (bloqueado si el jugador monta `Minecart`, `Mob` o `Boat`), cooldown de 10 ticks, espera `1` tick en Creative / `80` ticks en Survival para Nether Portal, transición inmediata en End Portal, `switchDimension` con limpieza de `MinecartSystem`/`BoatSystem`, `computeCelestialInfo`/`updateLightmapTexture` específicos de Nether/TheEnd y cielo/nubes bloqueados por `Dimension::showSky()`.
- `handheld/src/common/world/level/block/EndPortalFrameBlock.cpp`: `addAABBs` movido a coordenadas de mundo, `use()` con `Block::UPDATE_ALL` + `player.useItem`, `createPortal` con `UPDATE_ALL`.

### Prioridad 2 — Interacción de Ítems, Bloques, Pantallas GUI y Mobs
- **Pipeline de click derecho** (`renderer.cpp`): Paso 1 (Boat/Minecart/Mob), Paso 2 (`Block::use` incluyendo `Cauldron`, `NoteBlock`, `DragonEgg`, `EndPortalFrame`, `ItemFrame`, `EnderChest` con clave compartida `INT_MIN,0,INT_MIN` y 5 nuevas pantallas), Paso 3 (`Item::useOn` para `BlockPlanterItem`, `Bucket`, `Bottle`, `Skull`, `DyePowder`, `Waterlily`, `TopSnow`, `Shovel`, `Minecart`, `Boat`, `EndCrystal`), Paso 4 (`Item::use` en el aire para Armadura/Elytra, `EnderEye`, `FishingRod`, `CarrotOnAStick`, `EmptyMap`, Consumibles/MilkBucket y proyectiles), más `flushWorldChangedBlocks` y `Player::mOnAddItem`.
- **5 nuevas pantallas GUI** (`InventoryScreens.cpp`): `ContainerBlockEntityScreen` (Dispenser/Dropper/Hopper/ChestMinecart/HopperMinecart), `BrewingStandScreen`, `AnvilScreen`, `EnchantingScreen` y `BeaconScreen`.
- **Bloques y callbacks**: `CauldronBlock::use` reactivado, `NoteBlock::setNoteSoundCallback` y `Level::setLevelEventCallback` cableados, left-click en `NoteBlock` y `DragonEgg`.

### Prioridad 3 — Mobs, Vehículos y Proyectiles Adicionales
- **5 mobs nuevos** (`MobSystem.cpp`): `EnderMan`, `Guardian`, `ElderGuardian`, `Shulker`, `Endermite` (modelos 3D, texturas verificadas, hitboxes, salud, loot tables).
- **Interacciones de mobs**: `NameTag`, `Creeper` encendido forzado (`igniteForced`) con `FlintAndSteel`/`FireCharge`, `Lead` priorizado, ordeño en Creative, impulso `pigBoostTimer` con `CarrotOnAStick`.
- **Sistemas nuevos**: `BoatSystem.h` (6 tipos de madera, flotabilidad, montaje y render), `MinecartSystem.h` (Chest/Hopper/TNT minecarts + explosiones), `ProjectileTntSystem.h` (`EyeOfEnder`, `AreaEffectCloud` para `LingeringPotion`, `FishingHook`, `EndCrystal`, `TippedArrow` y `SplashPotion` con Weakness sobre `ZombieVillager`).

---

## 3. Defectos Detectados en QA y Verificados tras Corrección (#55 → #58)

1. **Hold-right-click en el mismo frame + regresión de cancelación (`renderer.cpp:7619, 7670-7692`)**: aislado `consumedRightClickThisFrame` dentro del `if (rightHeldNow)` y añadido `mAbilities.mInstabuild = gGuiContext.isCreative;` en Paso 4, evitando tanto comer al plantar/usar bloques como cancelar el uso en el frame 1.
2. **Orientación de `BlockPlanterItem` (`Item.cpp:725, 755, 762`)**: activado `usePlacementData = true` en `Item::mRepeater`, `Item::mItemFrame` e `Item::mComparator`.
3. **Portales montado en bote (`renderer.cpp:1087, 1095`)**: añadido `&& ridingBoatId == 0` a las comprobaciones de End Portal y Nether Portal.
4. **Minado residual en `DragonEgg` en Survival (`renderer.cpp:6236`)**: cambiado `else {` a `else if (!attackedMobThisClick) {`.
5. **Efecto Harming en Creative dentro de `AreaEffectCloud` (`renderer.cpp:8851-8853`)**: separado `else if (eff.getId() == 7) { if (!gGuiContext.isCreative) damagePlayer(...); }`.
6. **Lectura post-`setNull()` en último Bonemeal y último Waterlily (`renderer.cpp:7110, 7207`)**: capturados `dyeAux` e `isWaterlily` antes de `useOn`.
7. **Desgaste indebido de `Shears`/`FlintAndSteel` (`MobSystem.cpp:2723, 2748, 2785` + `renderer.cpp:6530`)**: asignado `outConsumedOne = !isCreative;` en las ramas efectivas de ignición/esquilado y exigido `consumedOne &&` antes de descontar durabilidad.
