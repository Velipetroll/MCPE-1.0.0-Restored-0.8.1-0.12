# Verificación QA Independiente — Ronda 2 (Redstone, End Portal, Ítems en Mano y Modelos de Mobs)

**Rama:** `retry`  
**Especificación:** `docs/extraction/bugs_round2_audit.md`  
**Estado:** **APROBADO (100% VERIFICADO EN CÓDIGO, ASSETS Y EJECUCIÓN EN VIVO)**

---

## 1. Compilación y Pruebas Obligatorias en Vivo (Post-Fixes Finales)

| Prueba | Comando | Resultado | Estado |
| :--- | :--- | :--- | :--- |
| Compilación | `cmake --build build -j$(nproc)` | `BUILD_EXIT=0` (`[100%] Built target minecraftpe`) | PASS |
| Test A (Arranque / menú) | `(cd build && timeout 6s ./minecraftpe)` | `TEST_A_EXIT=124` (sin `SIGSEGV`/`SIGABRT`) | PASS |
| Test B (Generación + 30 frames) | `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30) && rm -rf build/worlds/_smoke_test` | `TEST_B_EXIT=0` (0 errores `TileEntityType`/`AABB`/`Unknown category`/crashes) | PASS |
| Auditoría física de texturas | 125 rutas `textures/*.png|.tga` en `MobSystem.cpp`, `renderer.cpp`, `InventoryScreens.cpp` + `end_portal.png` + `end_portal_colors.png` | `125/125` presentes (`MISSING: []`) | PASS |

---

## 2. Verificación por Área

### Área 1 — Redstone (`Repeater`, `Comparator`, `CircuitSystem` y Señales de Contenedores)
- `CircuitSystem.cpp`: verificado `if (mLockGraph) return nullptr;` en `createComponent()` (paridad 1:1 con `0x00dc7a70`).
- `ComparatorBlock.cpp`: verificado `use()` bajo `lockGraph(true)` sobre `region.getBlockID(pos)` con `setMode` + `setNeedsUpdate(true)` + `cacheValues`/`evaluate` antes de `_refreshOutputState()`, y `_refreshOutputState()` preservando `circuit.isLocked()`, sincronizando `mUnpoweredComparator`/`mPoweredComparator` + `OutputLitBit` por `currentId` y actualizando `ComparatorBlockEntity::setOutputSignal`.
- `RepeaterCapacitor.cpp` + `DiodeBlock.cpp`: verificado `mInsertAt % (mDelay + 1)` en `setDelay()`, `setNeedsUpdate(true)` al cambiar `mLocked` en `checkLock()`, y `fireBlockChanged` en `DiodeBlock::onRedstoneUpdate`.
- `CircuitSceneGraph.cpp`: verificado filtrado de `TransporterComponent` perpendicular hacia `RepeaterCapacitor`/`ComparatorCapacitor`/`ConsumerComponent` usando `feedSolid || shouldConnectToRedstone`.
- `DaylightDetectorBlock.cpp`, `DispenserBlock.cpp`, `DetectorRailBlock.{h,cpp}`, `MinecartSystem.h`: verificado `allowAttachments(true)`, `DispenserBlock::getComparatorSignal()` activo, y callbacks de presencia/comparador de minecarts en `DetectorRailBlock`.
- `InventoryScreens.cpp` + `renderer.cpp`: verificados `syncChestDataToBlockEntity`, `syncFurnaceDataToBlockEntity`, `syncLoadedChunkRedstoneAndContainers` (reactivando circuitos y restaurando contenedores al cargar chunks) y sonido `"random.click"` para comparadores.

### Área 2 — Portal del End
- `renderer.cpp:7519-7521`: eliminada la doble inversión de 180° en `Block::mEndPortalFrame` (colocado con `mcDir` para que `EndPortalFrameBlock::onPlace` aplique el único giro hacia el interior del anillo 3×3).
- `renderer.cpp:4948-4963, 9890-9949`: añadidos tanto `portal_base` como `portal_base_fog` en `mptrs`/`uniqueTerrainShaders`, subida de `TIME` a ambos shaders antes de `RenderChunk::beginTerrainPass()`, recolección de `TerrainLayer::EndPortal` y Pass 3 de renderizado con `end_portal.png` y `end_portal_colors.png`.

### Área 3 — Ítems en Mano de Mobs (`MobSystem.cpp`)
- Verificado helper unificado `renderMobHeldItem()` (`MobSystem.cpp:1407-1472`) con bloques 3D (`drawBlock3DModel`), arcos (`Item::mBow`), `isHandEquipped()` (espadas/herramientas empuñadas de canto) e ítems planos usando `GuiComponent::getItemSpritePathAndTint`.
- Conectado a `Zombie`, `Husk`, `PigZombie`, `ZombieVillager` (adulto y bebé), `Skeleton`, `Stray` y `WitherSkeleton` (pose según `Item::mBow`), y poción de `Witch` adjuntada a `witchModel.nose`.

### Área 4 — Modelos de Mobs 1:1 (`MobSystem.cpp`)
- Verificados todos los modelos corregidos: `Guardian`/`ElderGuardian` (5 cubos, `eye`, cola jerárquica `tail0->tail1->tail2`+aleta, 12 púas y `mobScale = 2.35f`), `Horse`/`Donkey`/`Mule`/`SkeletonHorse`/`ZombieHorse` (brida/riendas/`headSaddle` rotando con la cabeza + patas inferiores articuladas como hijas de `leg*A`), `Shulker` (`head` fijo en `y=12`, pivotes `24/24/12`, `lid` sube y gira), `Endermite` (`(0,18)`, `1×2×1`, offsets Z), `EnderMan` (`hat`, `rightArm` en `-3`, mandíbula y pase emisivo de ojos en `head`), `Chicken` (`+headPitchRad`), `MushroomCow` (usando `renderQuadruped`), `Zombie`/`Husk`/`PigZombie` (`hat` 64×32, verificado con dimensiones reales 64×32 de los PNG), `ZombieVillager` (`inflate=0.25f`), `PolarBear` (`mirror=true` oreja derecha), `Ghast` (longitudes de tentáculos), `Blaze` (alturas `-2, 2, 11`) y `Bat`.

---

## 3. Defectos Detectados en QA y Verificados tras Corrección (#64 → #65)

1. **CRÍTICO — `"portal_base_fog"` faltante en `mptrs`/`uniqueTerrainShaders` (`renderer.cpp:4949, 4962, 9890-9898`)**: añadido `chunkPortalFogMaterial` a `mptrs` y subida de `TIME` a ambos shaders antes de `RenderChunk::beginTerrainPass()`.
2. **ALTO — Pase emisivo de `EnderMan` sobre `hat` en lugar de `head` y huecos por `GL_ALPHA_TEST` (`MobSystem.cpp:5670-5687`)**: envuelto `head.render()` con `glDisable/glEnable(GL_ALPHA_TEST)`, cambiado el pase emisivo a `enderManModel.head.render(..., true)` y restaurado `glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)`.
3. **MEDIO-ALTO — `MushroomCow` bebé a tamaño adulto (`MobSystem.cpp:5320`)**: reemplazado el render manual por `renderQuadruped(cowModel.head, cowModel.body, cowModel.leg0, cowModel.leg1, cowModel.leg2, cowModel.leg3, 8.0f, 6.0f)`.
