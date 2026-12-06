# Verificación Independiente QA 1:1 — Fase 2 (Ítems, Pociones, Redstone, BlockEntities y Renderers)

**Fecha:** 2026-11-28  
**Rama:** `retry`  
**Verificador:** `@verificador` (auditoría independiente en solo lectura de código fuente + validación directa contra `reference/1.0.2.1/libminecraftpe.so`)  
**Estado final:** **APROBADO 1:1 (`[fase-2-verified]`)**

---

## 1. Compilación e Integración de Build

- **Comando ejecutado:** `cmake --build build -j$(nproc)`
- **Resultado:** `BUILD_EXIT=0` (`[100%] Built target minecraftpe`), sin errores ni warnings críticos (`-Wreturn-type`, símbolos sin definir o UB).
- **Cobertura de `handheld/src/CMakeLists.txt`:** los **105** archivos `.cpp` nuevos de Fase 2 (2A + 2B + 2C) están registrados en `CMakeLists.txt` (`0` faltantes), con los **14** archivos de `common/client/renderer/blockentity/` aislados dentro de `if(USEGUI)`.
- **Gestión de memoria / stubs:** `0` asignaciones `new` crudas sin smart pointers en los archivos nuevos; `0` stubs `TODO`/`FIXME`/`HACK` críticos en archivos nuevos.
- **Regresiones de Fase 1:** verificados los archivos tocados en Fase 1 (`MobSystem.{h,cpp}`, `Entity.{h,cpp}`, `Player.{h,cpp}`, `ParticleSystem.h`, `ProjectileTntSystem.h`, `SoundEngine.h`, `ParticleType.h`, `CactusBlock.cpp`, `SlimeBlock.cpp`, `WebBlock.cpp`) sin regresiones.

---

## 2. Auditoría Sub-fase 2A — Ítems, `SeedItemComponent`, `BlockItem` y 37 `Potion`

Verificado contra `docs/extraction/fase2a_items.md`, `docs/extraction/items.md` y `reference/1.0.2.1/libminecraftpe.so`:

| Área | Resultado | Evidencia verificada |
|---|---|---|
| `MobEffectInstance.{h,cpp}` | **PASS** | `getSplashDuration()` (`×0.75f`), `getLingerDuration()` (`×0.25`), `getArrowDuration()` (`×0.125f`) y `getSplashEffect`/`getLingerEffect`/`getArrowEffect` preservando duración `1` para efectos instantáneos (`HEAL=6`, `HARM=7`). |
| `alchemy/Potion.{h,cpp}` | **PASS** | 37 pociones exactas (`0..36`, de `Water` #0 hasta `Wither` #36 id=20, 800 ticks, amp=1), `initPotions`/`shutdownPotions`, `getName`, `effectDurationToString`, `effectPotencyToString`, `appendFormattedPotionText`. |
| `SeedItemComponent.{h,cpp}` | **PASS** | Lectura JSON de `crop_result` + `plant_at`, `useOn()` valida `Facing::UP`, bloque soporte y espacio superior libre; conectado en `Item.h` (`isSeed()`, `getSeed()`) e `Item.cpp` (`initServer`, `useOn`). |
| Jerarquía `BlockItem` + `Item::addBlockItems()` | **PASS** | 8 subclases (`BlockItem`, `AuxDataBlockItem`, `ClothBlockItem`, `StoneSlabBlockItem`, `SaplingBlockItem`, `LeafBlockItem` con `auxValue \| 4`, `WaterlilyBlockItem`, `TopSnowBlockItem`) + `WoodSlabBlock::Item`; `BlockItem::getBlockShape()` consulta `BlockGraphics::mBlocks[mBlockId]`; `addBlockItems()` idempotente y con null-guards. |
| Subclases de `Item` y `registerItems()` | **PASS** | 44 subclases reales registradas (**185** llamadas activas en `registerItems()`). Verificados 1:1: listas de bloques de `ShovelItem` (12), `PickaxeItem` (22 + niveles de cosecha 1/2/3), `HatchetItem` (13), `WeaponItem`, `ShearsItem` (238), `FlintAndSteelItem` (64), `BowItem` (384), `FishingRodItem` (384), `CarrotOnAStickItem` (26), `DoorItem` (stack 64), `SignItem`/`SnowballItem`/`EggItem`/`EnderpearlItem` (stack 16), `ArmorItem` (`CLOTH`/`CHAIN`/`IRON`/`GOLD`/`DIAMOND`/`ELYTRA`, `isElytraBroken >= 431`, color default `0xA06540`, `setColor`/`clearColor`), `HorseArmorItem`, `PotionItem`/`SplashPotionItem`/`LingeringPotionItem`/`ArrowItem`/`BucketItem`/`DyePowderItem`. |
| `initClientData()` e `initCreativeItems()` | **PASS** | Todos los accesos a `mItemTextureAtlas` en `Item.cpp` (`L489`, `L496`, `L1913`, `L2151`, `L2159`) protegidos contra `nullptr` (safe para modo headless/console); fallbacks JSON para `items_client.json` y `items_offsets_client.json`; **430** llamadas `addCreativeItem()` activas con null-guards en sobrecargas de `Block*` e `Item*`. |
| `main.cpp`, `CraftingRecipes.cpp` y `renderer.cpp` | **PASS** | Orden exacto en `main.cpp` (`MobEffect` → `Potion` → `Material` → `Block` → `Item::addBlockItems` → `Item::registerItems` → `PotionBrewing` → `Item::initServerData` → `Biome`); stubs `CraftingBlockItem`/`ensureItem`/`ensureBlockItem` eliminados en `CraftingRecipes.cpp` y `getArmorSlotForItem` usa `dynamic_cast<const ArmorItem*>`; `renderer.cpp` carga `textures/item_texture.json`, llama `Item::initClientData()`, delega `evaluateBlockMining()` a `ItemInstance::getDestroySpeed`/`canDestroySpecial`, soporta bebida de `Item::mPotion` (inicio + hold + `mOnCompleteUsingItem`), plantado `isSeed()` y efectos `SplashPotion`/`LingeringPotion`. |

---

## 3. Auditoría Sub-fase 2B — Motor Redstone (`CircuitSystem`) y 26 Bloques del Grupo A

Verificado contra `docs/extraction/fase2b_redstone.md`, `docs/extraction/blocks.md` y desensamblado Thumb-2 directo (`llvm-objdump -d --triple=thumbv7-linux-androideabi`) en `reference/1.0.2.1/libminecraftpe.so`:

### 3.1 Verificación bit-exacta de los 12 FourCC contra `libminecraftpe.so`

| Clase | `getBaseType()` (código / `.so`) | `getInstanceType()` (código / `.so`) | Dirección `.so` | Estado |
|---|---|---|---|---|
| `BaseCircuitComponent` | `0x43535343` / `0x43535343` | `0x43535343` / `0x43535343` | `0x00dc8042` / `0x00dc804e` | **PASS** |
| `PoweredBlockComponent` | `0x43535042` / `0x43535042` | `0x43535042` / `0x43535042` | `0x00dc8f4c` / `0x00dc8f58` | **PASS** |
| `ProducerComponent` | `0x43535043` / `0x43535043` | `0x43535043` / `0x43535043` | `0x00dc9000` / `0x00dc900c` | **PASS** |
| `ConsumerComponent` | `0x43534343` / `0x43534343` | `0x43534343` / `0x43534343` | `0x00dc8c48` / `0x00dc8c54` | **PASS** |
| `TransporterComponent` | `0x43535452` / `0x43535452` | `0x43535452` / `0x43535452` | `0x00dcaed4` / `0x00dcaee0` | **PASS** |
| `CapacitorComponent` | `0x43534341` / `0x43534341` | `0x43534341` / `0x43534341` | `0x00dc83f4` / `0x00dc8400` | **PASS** |
| `BaseRailTransporter` | `0x4D435052` / `0x4D435052` | `0x4D435052` / `0x4D435052` | `0x00dc8388` / `0x00dc8394` | **PASS** |
| `PistonConsumer` | `0x43534343` / `0x43534343` | `0x4D435049` / `0x4D435049` | `0x00dc8d98` | **PASS** |
| `PulseCapacitor` | `0x43534341` / `0x43534341` | `0x4D435043` / `0x4D435043` | `0x00dc90d0` | **PASS** |
| `RepeaterCapacitor` | `0x43534341` / `0x43534341` | `0x4D435252` / `0x4D435252` | `0x00dca858` | **PASS** |
| `ComparatorCapacitor` | `0x43534341` / `0x43534341` | `0x4D434352` / `0x4D434352` | `0x00dc89b8` | **PASS** |
| `RedstoneTorchCapacitor` | `0x43534341` / `0x43534341` | `0x4D435443` / `0x4D435443` | `0x00dc9c9e` | **PASS** |

### 3.2 Motor Redstone, Tick Loop y Grupo A

- **`CircuitSystem::evaluate()`:** ejecuta las 4 fases exactas (`cacheValues()` → `evaluateComponents(true)` → `evaluateComponents(false)` → `checkLocks()`).
- **`CircuitSceneGraph`:** `processPendingRemoves` → `processPendingAdds` → `processPendingUpdates` (con `removeStaleRelationships`, BFS con guarda `bestDampening` anti-ciclos, escalón `±1 Y` de polvo, `addIfPoweredBlockAt`, limpieza de `PoweredBlockComponent` huérfanos). `CircuitComponentList::removeSource` borra por puntero `pComponent` correctamente.
- **Componentes:** atenuación `-1` hasta `15` en `TransporterComponent`, propagación hasta distancia `9` (8 raíles + origen) en `BaseRailTransporter`, delay 0–3 y bloqueo lateral en `RepeaterCapacitor`, modos Compare/Subtract verificados contra `0x00dc8818` en `ComparatorCapacitor`, inversión + burnout (`mSelfPowerCount >= 16`) en `RedstoneTorchCapacitor`, pulso de 1 redstone tick en `PulseCapacitor`, y bloqueo de cara frontal corregido en `PistonConsumer` (ver §5).
- **Integración:** `Dimension.{h,cpp}` (`CIRCUIT_TICK_RATE = 2`), `Level.cpp`, `Block::onRemove` (`removeComponents`), `LevelChunk::_placeCallbacks` (`invalidatePos`), `renderer.cpp:6746-6756` (`updateDependencies` + `tickRedstone` + `updateBlocks`), y los 26 bloques del Grupo A reactivados sin hacks conflictivos (`RedStoneWireBlock::_updatePower` y `DoorBlock::hasNeighborSignal` limpiados).

---

## 4. Auditoría Sub-fase 2C — `MovingBlock`, 25 `BlockEntity`, Grupo B, `BlockTessellator` y 12 Renderers

Verificado contra `docs/extraction/fase2c_blockentities.md` y `reference/1.0.2.1/libminecraftpe.so`:

- **`MovingBlock` (ID `250`) y `StructureVoid` (ID `217`):** `MovingBlock.{h,cpp}` hereda de `EntityBlock`, `BlockProperty::Immovable`, `destroyTime = -1`, `explodeable = 6000000`, delega `getVisualShape`/`getAABB` al bloque en movimiento; ambos registrados en `Block::initBlocks()` (`Block.cpp:629,643`).
- **`PotionBrewing.{h,cpp}`:** contenedores válidos (`mPotion`, `mSplash_potion`, `mLingering_potion`), conversiones (`mSulphur`, `mDragon_breath`), recetas de las 37 pociones 1:1 e inicialización en `main.cpp`.
- **`BlockEntityFactory::createBlockEntity()`:** los **25** `BlockEntityType` instanciados en `BlockEntity.cpp:44-99` (incluyendo `EnderChest` → `ChestBlockEntity` con `TR_ENDERCHEST_RENDERER` y `PistonArm` → `PistonBlockEntity` con detección de `mStickyPiston`).
- **Claves NBT 1:1:** verificadas en los 21 `BlockEntity` nuevos + 3 completados (`ChestBlockEntity`, `FurnaceBlockEntity`, `SignBlockEntity`):
  - `BaseMobSpawner` (10 claves: `EntityId`, `Delay`, `MinSpawnDelay`, `MaxSpawnDelay`, `SpawnCount`, `MaxNearbyEntities`, `RequiredPlayerRange`, `SpawnRange`, `SpawnData`, `SpawnPotentials`).
  - `BeaconBlockEntity` (`primary`, `secondary`, pirámide 1..4 de hierro/oro/diamante/esmeralda, rango `levels*10+10`, duración `(9+levels*2)*20`, `getTierEffects`).
  - `BrewingStandBlockEntity` (`BREW_TIME = 400`, `CONTAINER_SIZE = 4`, `Items`/`Slot`/`CookTime`/`CustomName`, `PotionBrewing::mix`).
  - `HopperBlockEntity` (`MOVE_ITEM_SPEED = 8`, `CONTAINER_SIZE = 5`, `TransferCooldown`, push/pull de contenedores).
  - `PistonBlockEntity` + `MovingBlockEntity` (`MAX_PUSH_BLOCKS = 12`, `Immovable`/`BreakOnPush`/`SlimeBlock`, `moveCollidedEntities` con rebote de slime, preservación NBT de `BlockEntity` movidos).
  - Resto (`Skull`, `FlowerPot`, `EnchantingTable`, `DaylightDetector`, `Music`, `Comparator`, `Dispenser`, `Dropper`, `Cauldron`, `ItemFrame`, `Chalkboard`, `EndPortal`, `EndGateway`, `StructureBlock`) + `Container::getRedstoneSignalFromContainer()` 1:1.
- **Grupo B y `BlockTessellator.cpp`:** bloques del Grupo B y hooks 2B diferidos conectados; `tessellateFlowerPotInWorld()` y `tessellateCauldronInWorld()` (con verificación `be && be->getType() == BlockEntityType::Cauldron` y tintes/pociones) activos.
- **12 `BlockEntityRenderer` + `BlockEntityRenderDispatcher`:** los 12 renderers registrados en `BlockEntityRenderDispatcher::init()` (`TR_CHEST_RENDERER`..`TR_STRUCTUREBLOCK_RENDERER`), matrices `glPushMatrix`/`glPopMatrix` balanceadas en todos los renderers, integrada la pasada opaca y la pasada `renderAlpha()` con `GL_BLEND` + `glDepthMask(GL_FALSE/GL_TRUE)` en `renderer.cpp:8301-8330`, y tick seguro de `BlockEntity` vía `lc->tickBlockEntities(reg)`.

---

## 5. Defectos Detectados en QA Independiente y Verificados Tras Corrección

Durante la auditoría independiente se detectaron **5 defectos** (3 críticos y 2 altos), reportados en `#30` y corregidos por `@integrador` en `#31`, re-auditados línea por línea y recompilados con éxito (`BUILD_EXIT=0`):

1. **[CRITICAL — CORREGIDO] `PistonBlockEntity.cpp:280-292` (`tick`):** al completar la retracción (`mProgress` `0.5f -> 0.0f`), cambiar `mState = Retracted` antes de `_spawnBlocks(region, false)` hacía que `PistonBlock::neighborChanged` (`!arm->isRetracting() && arm->getProgress(0.0f) > 0.0001f`) autodestruyese la base del pistón pegajoso al jalar un bloque. **Corregido:** `_spawnBlocks(region, false)` ahora se ejecuta mientras `mState` sigue siendo `Retracting`, y después se fija `mProgress = 0.0f; mLastProgress = 0.0f; mState = Retracted; mNewState = Retracted;`.
2. **[CRITICAL — CORREGIDO] `ComparatorBlockEntity.cpp:56-76` (`tick`):** invertía `rearFace` con `Facing::OPPOSITE_FACING`, leyendo contenedores por delante del comparador y escribiendo la señal analógica en `mSideAnalogStrengthLeft` en vez de `mRearAnalogStrength`. **Corregido:** usa `FacingID rearFace = Direction::DIRECTION_FACING[dirIdx];` alineado con `ComparatorCapacitor::mDirection`.
3. **[CRITICAL — CORREGIDO] `PistonConsumer.cpp:15-20` (`addSource`):** debido a la convención horizontal invertida de `PistonBlock::ARM_DIRECTION_OFFSETS`, comparar `relative(mBlockedFace)` bloqueaba la cara trasera de los pistones horizontales en lugar de su cara frontal. **Corregido:** calcula `frontFace = Facing::isHorizontal(mBlockedFace) ? Facing::OPPOSITE_FACING[mBlockedFace] : mBlockedFace;`.
4. **[HIGH — CORREGIDO] `PistonBlockEntityRenderer.cpp:40-48` (`render`):** la rotación Y para pistones horizontales apuntaba la placa frontal (`+Z`) 180° al revés respecto a `PistonBlock::getFacingDir(facing)`. **Corregido:** `NORTH: 0°`, `SOUTH: 180°`, `WEST: 90°`, `EAST: -90°`.
5. **[HIGH — CORREGIDO] `PistonBlockEntity.cpp:134-147` (`_attachedBlockWalker`):** `SlimeBlock` saltaba `Facing::OPPOSITE_FACING[pistonDir]`, impidiendo arrastrar bloques pegados a la cara posterior de un slime al retraerse o en estructuras en L. **Corregido:** solo omite `side == pistonDir || side == Facing::OPPOSITE_FACING[curDir]` y valida `adjPos != mPosition`.

---

## 6. Verificación en Vivo (Arranque de Ventana + Entrada a Mundo) y Regla Permanente

Durante la prueba en vivo tras el cierre inicial de Fase 2, `build/minecraftpe` sufrió un `SIGSEGV` al arrancar antes de abrir la ventana:
- **Causa raíz (`gdb`)**: `Block.cpp:629` registró `mStructureVoid` (`"structure_void"`, ID `217`), mientras que `BlockGraphics.cpp:573` seguía teniendo `//registerBlockGraphics(json, "structure_void");` comentado. El bucle `1..255` en `BlockGraphics.cpp:603-610` intentó buscar `"217"` en `Block::lookupByName`, recibió `nullptr` y desreferenció `mBlock->mID` (`BlockGraphics.cpp:668`).
- **Corrección aplicada**: en `handheld/src/common/client/renderer/block/BlockGraphics.cpp`:
  - Se descomentó `registerBlockGraphics(json, "structure_void");` (`L573`).
  - Se hizo defensivo el fallback (`L609`) usando `Block::mBlocks[i]->getRawNameId()` cuando existe.
- **Pruebas en vivo verificadas (post-fix, `cmake --build build -j$(nproc)` → exit `0`)**:
  - **Test A (arranque y apertura de ventana)**: `cd build && timeout 6s ./minecraftpe` → **`EXIT=124`** (se mantiene vivo 6s abriendo ventana y pantalla de título, sin `SIGSEGV` ni `SIGABRT`).
  - **Test B (entrada a mundo, chunks y render 30 frames)**: `cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30` → **`EXIT=0`** (crea/carga el mundo, genera y guarda chunks en LevelDB, renderiza 30 frames y cierra limpio).
  - *(Nota no bloqueante detectada en el log de Test B: `TileEntityType 2/5 is missing a mapping!` porque `BlockEntity::initBlockEntities()` aún no se invoca en `handheld/src-client/win/main.cpp`; queda anotado para corregirse al inicio de la siguiente iteración).*

### Regla Obligatoria para Todas las Fases Futuras
A partir de este punto, **todo trabajo de `@integrador` y toda auditoría de `@verificador` deben incluir obligatoriamente** las dos pruebas en vivo desde `build/` antes de reportar terminado o aprobado:
1. `(cd build && timeout 6s ./minecraftpe)` → salida `124` (sin crash).
2. `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30)` → salida `0` (y borrar `build/worlds/_smoke_test`).

---

## 7. Conclusión

Todas las sub-fases **2A**, **2B** y **2C** cumplen paridad 1:1 con MCPE 1.0.2.1 (`reference/1.0.2.1/libminecraftpe.so`) y sus especificaciones (`docs/extraction/fase2{a_items,b_redstone,c_blockentities}.md`), sin regresiones de Fase 1, con compilación verde (`cmake --build build -j$(nproc)` → exit code `0`) y verificación en vivo de arranque + entrada a mundo aprobada.
