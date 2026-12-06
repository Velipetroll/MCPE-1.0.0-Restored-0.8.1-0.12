# Auditoría Técnica Ronda 2 — Redstone (Repeater/Comparator), End Portal, Ítems en Mano de Mobs y Modelos de Mobs

Fecha: 2026-11-28
Rama auditada: `retry`
Referencias contrastadas:
- `reference/1.0.2.1/libminecraftpe.so` (desensamblado Thumb-2)
- `assets/resource_packs/vanilla/models/mobs.json`
- Dimensiones reales de texturas en `assets/resource_packs/vanilla/textures/entity/`

---

## Resumen Ejecutivo

| Área | Causa Raíz Principal (Smoking Gun) | Severidad | Archivos a Modificar |
|---|---|---|---|
| **1. Repeater y Comparator** | `CircuitSystem::createComponent()` **no comprueba `mLockGraph`** (en 1.0.2.1 `0x00dc7a70` retorna `nullptr` si `mLockGraph == true`). Al cambiar de estado (`mUnpowered*` ↔ `mPowered*`) bajo `lockGraph(true)`, `onPlace()` crea un componente nuevo con `mStrength = 0` que destruye el componente activo en el siguiente tick. Además: `LevelChunk::onLoaded()` nunca se llama al cargar chunks, `ComparatorBlock::use()`/`_refreshOutputState()` desincronizan `mID`/`mOldStrength`, y `Chest`/`Furnace`/`Dispenser`/`DetectorRail` siempre devuelven señal comparadora `0`. | **CRÍTICA** | `CircuitSystem.cpp`, `ComparatorBlock.cpp`, `RepeaterCapacitor.cpp`, `CircuitSceneGraph.cpp`, `InventoryScreens.cpp`, `DispenserBlock.cpp`, `DetectorRailBlock.cpp`, `DaylightDetectorBlock.cpp`, `renderer.cpp` |
| **2. Portal del End** | **Doble inversión de 180° en `EndPortalFrame`**: `renderer.cpp:7410-7412` guarda `(mcDir + 2) & 3` y luego `EndPortalFrameBlock::onPlace()` (`EndPortalFrameBlock.cpp:91-103`) lo invierte **una segunda vez** hacia afuera del anillo 3×3 -> `EndPortalShape::isValid()` siempre retorna `false`. **Además**, `renderer.cpp:9690-9797` **nunca renderiza `TerrainLayer::EndPortal`**, haciendo invisibles los 9 bloques de `EndPortalBlock` aunque se generen. | **CRÍTICA** | `renderer.cpp` |
| **3. Ítem en mano de mobs** | `Zombie`/`PigZombie`/`Husk` (`MobSystem.cpp:4719-4731`) y `WitherSkeleton` (`4866-4869`) usan una transformación improvisada de 3 líneas (espada/pala flotando atravesada de lado) en lugar de la cadena 1:1 `HumanoidMobRenderer::additionalRendering` + `ItemInHandRenderer::renderItem` (ya validada en Steve `renderer.cpp:4663-4723`). `ZombieVillager` no dibuja el ítem en absoluto. `Skeleton`/`Stray` bifurcan por tipo de mob en lugar de `Item::mBow`. `Witch` adjunta la poción a `arms` en lugar de `nose`. `getMobHeldItemTexturePath()` solo cubre 6 ítems. | **ALTA** | `MobSystem.cpp` |
| **4. Auditoría de 39 modelos de mobs** | 12 modelos con bugs reales verificados contra `mobs.json` y `libminecraftpe.so`: **Guardian/ElderGuardian** (faltan 4 cubos del cuerpo, ojo, `tailpart2`+aleta, las 12 púas y escala correcta), **Horse/Donkey/Mule/SkeletonHorse/ZombieHorse** (brida/riendas/headSaddle congeladas sin rotar con la cabeza + patas inferiores separadas de las superiores al caminar), **EnderMan** (falta `hat`/mandíbula, `rightArm` desplazado 2px en X, faltan ojos emisivos), **Shulker** (`head` sube con `lid` en lugar de quedarse quieto, pivotes en `(0,0,0)` sin giro de tapa), **Endermite** (UV seg3 `(0,20)` vs `(0,18)`, ancho seg3 `2` vs `1`, offsets Z incorrectos), **Chicken** (`head.xRot` invertido con signo negativo), **MushroomCow bebé** (doble escala `0.25x`), **Zombie/PigZombie/Husk** (falta capa `hat`), **ZombieVillager** (falta `inflate=0.25f` en cabeza/nariz), **PolarBear** (falta `mirror=true` en oreja derecha), **Ghast** (longitudes de tentáculos), **Blaze** (altura de los 3 anillos de varas). | **ALTA** | `MobSystem.cpp` |

---

## Área 1 — Repetidor (`Repeater`) y Comparador (`Comparator`) no funcionan

### Bug 1.1 [CRÍTICO — CAUSA RAÍZ #1]: `CircuitSystem::createComponent()` ignora `mLockGraph`

- **Archivo**: `handheld/src/common/world/redstone/circuit/CircuitSystem.cpp:16-22`
- **Código actual**:
  ```cpp
  BaseCircuitComponent* CircuitSystem::createComponent(const BlockPos& pos, uint8_t direction, Unique<BaseCircuitComponent> newComponent) {
      if (!newComponent) {
          return nullptr;
      }
      newComponent->setDirection(static_cast<FacingID>(direction));
      return mSceneGraph.add(pos, std::move(newComponent));
  }
  ```
- **Prueba binaria 1:1 (`reference/1.0.2.1/libminecraftpe.so`, `CircuitSystem::createComponent` @ `0x00dc7a5c`)**:
  ```asm
  dc7a70: 7830  ldrb r0, [r6]          ; this->mLockGraph
  dc7a72: b150  cbz  r0, 0xdc7a8a      ; if (!mLockGraph) -> mSceneGraph.add(...)
  ; else: destroy newComponent and return nullptr!
  ```
- **Por qué rompe completamente Repeaters, Comparators, Antorchas de Redstone y Lámparas**:
  1. Cuando un Repeater o Comparator se enciende (`mStrength` pasa de `0` a `> 0`), `DiodeBlock::onRedstoneUpdate()` (`DiodeBlock.cpp:56-67`) o `ComparatorBlock::_refreshOutputState()` (`ComparatorBlock.cpp:198-217`) llama a `circuit.lockGraph(true)` y ejecuta `region.setBlockAndData(pos, mPoweredRepeater/mPoweredComparator, data, UPDATE_ALL)`.
  2. `BlockSource::setBlockAndData()` llama a `oldBlock->onRemove()` (ignorado porque `removeComponents()` SÍ comprueba `if (mLockGraph) return;`), y luego llama a `newBlock->onPlace()`.
  3. `RepeaterBlock::onPlace()` / `ComparatorBlock::onPlace()` llama a `circuit.create<RepeaterCapacitor/ComparatorCapacitor>(...)` -> `createComponent()`.
  4. Como `createComponent()` **NO comprueba `mLockGraph`**, encola un componente **nuevo** con `mStrength = 0`, `mOnStates = {OFF}`, `mRearAnalogStrength = -1` en `mPendingAdds[pos]`.
  5. En el siguiente tick, `CircuitSceneGraph::processPendingAdds()` (`CircuitSceneGraph.cpp:257-263`) llama a `removeComponent(pos)` (destruyendo el componente encendido) y lo sustituye por el componente nuevo con `mStrength = 0` e `isFirstTime() = true`.
  6. El nuevo componente inmediatamente vuelve a apagar el bloque (`mUnpowered*`), lo que vuelve a llamar a `onPlace()` y reinicia el bucle. Resultado: **Repeaters y Comparators se resetean / apagan solos en cada cambio de estado y nunca mantienen ni propagan señal de forma estable**.
- **Fix exacto**:
  En `handheld/src/common/world/redstone/circuit/CircuitSystem.cpp:16-22`:
  ```cpp
  BaseCircuitComponent* CircuitSystem::createComponent(const BlockPos& pos, uint8_t direction, Unique<BaseCircuitComponent> newComponent) {
      if (!newComponent) {
          return nullptr;
      }
      newComponent->setDirection(static_cast<FacingID>(direction));
      if (mLockGraph) {
          return nullptr;
      }
      return mSceneGraph.add(pos, std::move(newComponent));
  }
  ```

### Bug 1.2 [CRÍTICO]: `ComparatorBlock::use()` y `ComparatorBlock::_refreshOutputState()` desincronizan `mID` y `mOldStrength`

- **Archivo**: `handheld/src/common/world/level/block/ComparatorBlock.cpp:48-75` y `193-219`
- **Problemas exactos**:
  1. En `ComparatorBlock::use()` (`lines 58-72`):
     - Llama a `_refreshOutputState(region, pos, component->getStrength())` ANTES de que `ComparatorCapacitor::evaluate()` recalcule la fuerza para el nuevo modo (`SUBTRACT_MODE` vs `COMPARE_MODE`).
     - `_refreshOutputState()` llama a `circuit.lockGraph(false)` en línea 217, rompiendo el `lockGraph(true)` externo de línea 61.
     - En línea 72, `region.setBlockAndData(pos, {mID, data}, UPDATE_ALL, &player)` **sobrescribe el ID del bloque con el `mID` viejo** (además con `mLockGraph == false`, destruyendo y recreando el componente si el ID había cambiado) y **nunca** marca `component->setNeedsUpdate(true)` ni invalida el estado de salida para el nuevo modo.
  2. En `ComparatorBlock::_refreshOutputState()` (`lines 199-208`):
     - Comprueba `if (oldStrength > 0 && strength == 0)` / `else if (oldStrength == 0 && strength > 0)` en lugar de comprobar el ID actual del bloque en el mundo (`currentId != Block::mUnpoweredComparator->mID` / `currentId != Block::mPoweredComparator->mID`).
     - Si el bloque y `mOldStrength` divergen (primer tick tras colocar/cargar, o cambio de modo cuando `oldStrength == strength`), el comparador queda permanentemente atascado en estado encendido o apagado.
  3. En `handheld/src-client/win/renderer.cpp:6766-6768`:
     - Solo reproduce `"random.click"` al pulsar clic derecho sobre Repeaters, NO sobre Comparators (`ComparatorBlock::use` emite `broadcastDimensionEvent`, que no reproduce audio en nuestro cliente singleplayer).
- **Fix exacto**:
  1. En `ComparatorBlock::_refreshOutputState()` (`ComparatorBlock.cpp:193-219`):
     - Guardar `const bool wasLocked = circuit.isGraphLocked();` (o usar un pequeño helper RAII / restaurar el estado previo; si no existe getter, solo hacer `lockGraph(true)`/`lockGraph(false)` sin anidamiento destructivo).
     - Leer `BlockID currentId = region.getBlockID(pos);` y actualizar según `strength`:
       ```cpp
       if (strength == 0) {
           if (currentId != Block::mUnpoweredComparator->mID || getBlockState(BlockState::OutputLitBit).getBool(data)) {
               getBlockState(BlockState::OutputLitBit).set(data, false);
               region.setBlockAndData(pos, Block::mUnpoweredComparator->mID, data, UPDATE_ALL);
           }
       } else {
           if (currentId != Block::mPoweredComparator->mID || !getBlockState(BlockState::OutputLitBit).getBool(data)) {
               getBlockState(BlockState::OutputLitBit).set(data, true);
               region.setBlockAndData(pos, Block::mPoweredComparator->mID, data, UPDATE_ALL);
           }
       }
       ```
     - Actualizar siempre `ComparatorBlockEntity::setOutputSignal(strength)`.
  2. En `ComparatorBlock::use()` (`ComparatorBlock.cpp:48-75`):
     - Calcular `bool newSubtract = !subtractBit;` y fijar `OutputSubtractBit = newSubtract` en `data`.
     - Escribir primero `data` al bloque actual (`region.setBlockAndData(pos, {region.getBlockID(pos), data}, UPDATE_ALL, &player)`) **bajo `circuit.lockGraph(true)`** (para no destruir el componente), actualizar `component->setMode(newSubtract ? SUBTRACT_MODE : COMPARE_MODE)`, forzar evaluación o `component->setNeedsUpdate(true)`, y llamar `_refreshOutputState` sin sobrescribir después con `{mID, data}`.
  3. En `renderer.cpp:6766-6768`: añadir `Block::mUnpoweredComparator` y `Block::mPoweredComparator` con sonido `"random.click"` (pitch `0.55f` en modo sustracción, `0.5f` en modo comparación).

### Bug 1.3 [CRÍTICO]: `LevelChunk::onLoaded()` nunca se llama al cargar chunks (todos los circuitos guardados mueren al recargar el mundo)

- **Archivo**: `handheld/src-client/win/renderer.cpp` (búsqueda confirmada: 0 llamadas a `onLoaded` en todo `renderer.cpp`)
- **Causa raíz**:
  - `RepeaterBlock::onLoaded()`, `ComparatorBlock::onLoaded()`, `RedStoneWireBlock::onLoaded()`, `LeverBlock::onLoaded()`, `RedstoneTorchBlock::onLoaded()`, `RedstoneLampBlock::onLoaded()`, `PistonBlock::onLoaded()`, `ButtonBlock::onLoaded()`, `BasePressurePlateBlock::onLoaded()`, `DaylightDetectorBlock::onLoaded()`, `HopperBlock::onLoaded()`, `DispenserBlock::onLoaded()`, `ObserverBlock::onLoaded()`, `DoorBlock::onLoaded()`, `TrapDoorBlock::onLoaded()`, `FenceGateBlock::onLoaded()`, `BaseRailBlock::onLoaded()` registran sus componentes en `CircuitSystem` cuando se carga un chunk desde disco.
  - Al no invocar `Block::onLoaded()` para bloques de redstone al cargar un `LevelChunk`, **cualquier circuito guardado en LevelDB deja de existir en `CircuitSystem` tras guardar y volver a entrar al mundo**.
- **Fix exacto**:
  - Cuando un `LevelChunk` termina de cargarse (`ChunkState::Loaded`, tanto al inicio como en `switchDimension` y al cargar chunks en streaming), ejecutar una sola vez por chunk un escaneo ligero sobre las subsecciones no vacías que invoque `block->onLoaded(region, worldPos)` para los bloques de redstone (o usar un flag `bool mRedstoneLoaded` en `LevelChunk` / `std::unordered_set<ChunkPos>` en `renderer.cpp`, limpiado al descargar chunk o cambiar de dimensión). **Importante**: no ejecutar `onLoaded` sobre bloques recién generados sin redstone (evitar coste en chunks sin redstone filtrando por IDs de redstone / `mHasCircuit` o comprobando `block->isSignalSource()` / lista de bloques con componente de circuito).

### Bug 1.4 [CRÍTICO]: El Comparador siempre lee señal `0` de Cofres, Hornos, Dispensadores, Soltadores y Detector Rails

- **Archivos y causas**:
  1. **Cofres (`ChestBlock` / `ChestScreen`)**:
     - `handheld/src/common/world/level/block/ChestBlock.cpp:78-81` lee `Container::getRedstoneSignalFromContainer(*chest)` sobre `ChestBlockEntity`.
     - Pero `ChestScreen` (`handheld/src-client/win/InventoryScreens.cpp:2803, 2872`) guarda todos los ítems en `gGuiContext.chests[mPrimaryPos]` y **NO sincroniza los slots a `ChestBlockEntity`** -> `ChestBlock::getComparatorSignal()` devuelve **siempre `0`**.
  2. **Hornos (`FurnaceBlock` / `FurnaceScreen`)**:
     - `handheld/src/common/world/level/block/FurnaceBlock.cpp:183-186` lee `Container::getRedstoneSignalFromContainer(*furnace)` sobre `FurnaceBlockEntity`.
     - Pero `FurnaceScreen` (`InventoryScreens.cpp:2458, 2590`) guarda los ítems en `gGuiContext.furnaces[mPos]` y **NO sincroniza a `FurnaceBlockEntity`** -> `FurnaceBlock::getComparatorSignal()` devuelve **siempre `0`**.
  3. **Dispensador y Soltador (`DispenserBlock`)**:
     - `handheld/src/common/world/level/block/DispenserBlock.cpp:176-183`: el cuerpo de `DispenserBlock::getComparatorSignal()` está **comentado** (`// return Container::getRedstoneSignalFromContainer(...)`) y retorna `0` fijo!
  4. **Detector Rail (`DetectorRailBlock`)**:
     - `handheld/src/common/world/level/block/DetectorRailBlock.cpp:66-76`: el cuerpo de `DetectorRailBlock::getComparatorSignal()` está **comentado** y retorna `0` fijo!
  5. **`ComparatorBlockEntity::tick()` (`ComparatorBlockEntity.cpp:39-77`)**:
     - Solo revisa `rearBlock.hasComparatorSignal()` y bloque sólido intermedio + `behindBlock.hasComparatorSignal()`, lo cual está bien, **pero** cuando un cofre/horno/dispensador cambia de contenido o cuando `ComparatorBlockEntity` actualiza `setAnalogStrength`, `ComparatorBlockEntity` solo se crea si el chunk tiene el `BlockEntity` registrado. Verificar que `EntityBlock::onPlace` crea `ComparatorBlockEntity` (confirmado: `ComparatorBlock` hereda de `EntityBlock`, `mBlockEntityType = BlockEntityType::Comparator`, y `BlockEntityFactory::createBlockEntity` debe soportar `BlockEntityType::Comparator` — **verificar que no sea `nullptr` en `BlockEntityFactory.cpp`**).
- **Fix exacto**:
  1. Sincronizar los slots de `gGuiContext.chests[pos]` -> `ChestBlockEntity::setItem(i, item)` y `gGuiContext.furnaces[pos]` -> `FurnaceBlockEntity::setItem(i, item)` al abrir/cerrar/modificar en `InventoryScreens.cpp` (y al cargar el mundo desde guardado), o calcular la señal de contenedor directamente desde `ChestBlockEntity` si está sincronizado.
  2. Descomentar e implementar `DispenserBlock::getComparatorSignal()` (`DispenserBlock.cpp:176-183`) usando `Container::getRedstoneSignalFromContainer(*dispenser)` (y sincronizar `DispenserScreen` / `gGuiContext.dispensers` si el GUI usa mapa propio).
  3. Implementar `DetectorRailBlock::getComparatorSignal()` (si `isPowering` y hay un minecart con cofre/tolva sobre el raíl, calcular su señal analógica).
  4. Verificar en `BlockEntityFactory.cpp` que `BlockEntityType::Comparator` instancia `make_unique<ComparatorBlockEntity>(pos)`.

### Bug 1.5 [ALTO]: Bugs secundarios en `RepeaterCapacitor`, `CircuitSceneGraph` y `DaylightDetectorBlock`

1. **`RepeaterCapacitor::setDelay(int delay)` (`RepeaterCapacitor.cpp:25-27`)**:
   - No ajusta `mInsertAt` al nuevo tamaño de anillo (`mDelay + 1`) ni limpia entradas obsoletas de `mOnStates[]`. Si el jugador cambia el delay de 4 ticks a 1 tick con clic derecho mientras `mInsertAt == 3`, la siguiente escritura en `delayPulse()` escribe en `mOnStates[3]` pero lee `mOnStates[0]`, generando pulsos fantasma o saltados.
   - **Fix**: en `setDelay(delay)`, hacer `mDelay = Math::clamp(delay, 0, 3); mInsertAt = mInsertAt % (mDelay + 1);`.
2. **`RepeaterCapacitor::checkLock()` (`RepeaterCapacitor.cpp:104-121`)**:
   - Cuando `mLocked` cambia de estado (`wasLocked != mLocked`), no llama `setNeedsUpdate(true)` ni provoca reconstrucción del chunk en el borde de subchunk -> la barra de bedrock de bloqueo (`BlockTessellator.cpp:5421`) no se actualiza visualmente si el repetidor lateral está en otro chunk o no cambia `mStrength`.
   - **Fix**: guardar `const bool prevLocked = mLocked;` y si `mLocked != prevLocked`, llamar `setNeedsUpdate(true);` y en `DiodeBlock::onRedstoneUpdate` (o al cambiar bloqueo) marcar el bloque para reconstruir malla.
3. **`CircuitSceneGraph::findRelationships()` (`CircuitSceneGraph.cpp:479-501`)**:
   - Un cable de redstone (`TransporterComponent`) que pasa **perpendicularmente** por detrás de un Repeater/Comparator (sin apuntar hacia él porque conecta en el eje perpendicular) llama `tryVisitNeighbor(cur, np, feedSolid)` incondicionalmente incluso cuando `feedSolid == false`. Como `nextComp` ya existe (`RepeaterCapacitor`/`ComparatorCapacitor`), `tryVisitNeighbor` lo alimenta igualmente!
   - **Fix**: para `TransporterComponent`, si `nextComp` existe en `np` y su tipo es `RepeaterCapacitor` o `ComparatorCapacitor` (o `ConsumerComponent`), solo llamar `tryVisitNeighbor` si `feedSolid` es `true` (o si `region->getBlock(np).shouldConnectToRedstone(*region, np, dir)` es `true` — note que `RepeaterBlock::shouldConnectToRedstone` solo devuelve `true` por delante y por detrás, nunca de lado, y `ComparatorBlock::shouldConnectToRedstone` devuelve `true` por los 4 lados).
4. **`DaylightDetectorBlock::onPlace()` (`DaylightDetectorBlock.cpp:41-46`)**:
   - Falta `producer->allowAttachments(true);` tras crear `ProducerComponent`.

---

## Área 2 — El Portal del End no se abre al colocar los 12 Ojos de Ender

### Bug 2.1 [CRÍTICO — CAUSA RAÍZ #1]: Doble inversión de 180° en la dirección de `EndPortalFrame`

- **Archivos**:
  - `handheld/src-client/win/renderer.cpp:7410-7412`
  - `handheld/src/common/world/level/block/EndPortalFrameBlock.cpp:75-77` y `91-103`
- **Causa raíz exacta (100% demostrada)**:
  1. `EndPortalFrameBlock::getPlacementDataValue()` (`EndPortalFrameBlock.cpp:76`) devuelve la dirección en la que mira el jugador (`mcDir`, apuntando **hacia afuera** del anillo 3×3 cuando el jugador se coloca en el centro y construye el marco alrededor de sí):
     ```cpp
     int EndPortalFrameBlock::getPlacementDataValue(...) const {
         return ((Math::floor(by.mRot.y * 4 / (360) + 0.5f)) & 3);
     }
     ```
  2. Luego, `EndPortalFrameBlock::onPlace()` (`EndPortalFrameBlock.cpp:91-103`) **invierte intencionalmente `Direction` en 180°** para que el marco quede mirando **hacia adentro** del portal (paridad 1:1 con MCPE 1.0.2.1):
     ```cpp
     void EndPortalFrameBlock::onPlace(BlockSource& region, const BlockPos& pos) const {
         FullBlock fullBlock = region.getBlockAndData(pos);
         int dir = dirState.get<int>(fullBlock.data);
         dirState.set(fullBlock.data, Direction::DIRECTION_OPPOSITE[dir]);
         region.setBlockAndData(pos, fullBlock, Block::UPDATE_ALL);
     }
     ```
  3. **EL BUG está en `renderer.cpp:7410-7412`**:
     ```cpp
     } else if (placeBlock == Block::mPumpkin || placeBlock == Block::mLitPumpkin || placeBlock == Block::mEndPortalFrame) {
         placeData = 0;
         placeBlock->getBlockState(BlockState::Direction).set(placeData, (mcDir + 2) & 3);
     ```
     `renderer.cpp` pre-invierte `placeData` a `(mcDir + 2) & 3` (igual que la calabaza) y luego `region.setBlockAndData()` ejecuta `EndPortalFrameBlock::onPlace()`, que lo invierte **UNA SEGUNDA VEZ** de vuelta a `mcDir` (**mirando HACIA AFUERA del anillo 3×3**)!
  4. Al colocar el 12º Ojo de Ender, `EndPortalFrameBlock::use()` construye `EndPortalShape(region, pos)`. El constructor (`EndPortalFrameBlock.cpp:172-207`) avanza 1 paso en `mBlockDirection` (hacia afuera en lugar de hacia el centro del 3×3), `getDistanceUntilEdge()` devuelve `0`, y `isValid()` **siempre retorna `false`**. Nunca se crean los 9 bloques de `EndPortalBlock`.
- **Fix exacto**:
  En `handheld/src-client/win/renderer.cpp:7410-7412`, separar `Block::mEndPortalFrame` de `mPumpkin`/`mLitPumpkin`:
  ```cpp
  } else if (placeBlock == Block::mPumpkin || placeBlock == Block::mLitPumpkin) {
      placeData = 0;
      placeBlock->getBlockState(BlockState::Direction).set(placeData, (mcDir + 2) & 3);
  } else if (placeBlock == Block::mEndPortalFrame) {
      placeData = 0;
      placeBlock->getBlockState(BlockState::Direction).set(placeData, mcDir);
  ```
  *(Nota: `EndPortalShape::isValid()` y `EndPortalFrameBlock::createPortal()` fueron verificados 1:1 contra el desensamblado `0x00c9b150`–`0x00c9b420` en `reference/1.0.2.1/libminecraftpe.so`: coinciden exactamente en patrón, direcciones y colocación de los 9 bloques `Block::mEndPortal->mID`.)*

### Bug 2.2 [CRÍTICO — CAUSA RAÍZ #2]: `TerrainLayer::EndPortal` NUNCA se renderiza en `renderer.cpp`

- **Archivo**: `handheld/src-client/win/renderer.cpp:9690-9797`
- **Causa raíz exacta**:
  - `EndPortalBlock` (`EndPortalBlock.cpp:27`) y `EndGatewayBlock` (`EndGatewayBlock.cpp:21`) usan `mRenderLayer = RENDERLAYER_ENDPORTAL`, que `RenderChunkBuilder.cpp:1763` y `RenderChunkSorter.cpp:32` mapean a `TerrainLayer::EndPortal`.
  - Sin embargo, en `renderer.cpp:9690-9697` (`opaqueLayers[]`) y `9743-9797` (Pass 2 `Blend` y `Water`), **`TerrainLayer::EndPortal` no está en ninguna lista y jamás se dibuja**!
  - Incluso después de corregir el Bug 2.1, los 9 bloques de `EndPortalBlock` creados en el centro del marco serían **100% invisibles** (aunque el teletransporte al tocarlos en `renderer.cpp:1078-1094` sí dispararía).
- **Fix exacto**:
  1. En `renderer.cpp:9690-9797`, recoger también los `RenderChunk*` con `chunkPart->hasLayer(TerrainLayer::EndPortal)` en un bucket `endPortalChunks` (o añadir un Pass 3 dedicado tras `RenderChunk::endTerrainPass()` / dentro del terrain pass).
  2. Verificar qué material/shader usa `RenderChunk::render()` para `TerrainLayer::EndPortal`:
     - `BlockTessellator::tessellateEndPortalInWorld()` (`BlockTessellator.cpp:6542-6571`) emite 17 planos en `y = pos.y + 0.75f` con UVs de una LUT 4×4 y normal+profundidad codificados en vertex color para el shader parallax de End Portal.
     - Si el shader/material de `TerrainLayer::EndPortal` en `RenderChunk.cpp` no existe o deja los planos sin textura válida, añadir soporte en `RenderChunk::render()` (o renderizar un quad/plano negro con la textura estrellada `textures/entity/end_portal.png` con scroll de UV por tiempo y blending aditivo multicapa a `y + 0.75f`, imitando el efecto parallax de MCPE 1.0).
  3. También en `renderer.cpp:6769-6775`: al activar `EndPortalFrame`, el bucle de rebuild usa `ex = -4..4 step 4`, lo que puede saltarse un chunk límite; mejor llamar `flushWorldChangedBlocks(region)` (ya está en línea 6784) + asegurarse de que `createPortal()` en `EndPortalFrameBlock.cpp:283-295` añade los 9 bloques a `sWorldTickChangedBlocks` (lo hace automáticamente vía `region.setBlockAndData(..., UPDATE_ALL)` -> `BlockSourceListener`).

---

## Área 3 — Posición incorrecta de espada / arco / ítems en mano de muchos mobs

### Diagnóstico 1:1 (`MobSystem.cpp` vs `renderer.cpp` Steve 3ª persona / `libminecraftpe.so`)

En `handheld/src-client/win/renderer.cpp:4663-4723` ya existe la cadena matricial exacta 1:1 de `HumanoidMobRenderer::additionalRendering` + `ItemInHandRenderer::renderItem` (validada para Steve en 3ª persona):
```cpp
rightArm.translateTo(kPxScale);
glTranslatef(-1.0f * kPxScale, 7.0f * kPxScale, 1.0f * kPxScale); // (-0.0625, 0.4375, 0.0625)
// (para brazos delgados de Skeleton/Stray/WitherSkeleton: X = 0.0f o -0.5f * kPxScale; en MCPE Skeleton usa -0.0625f igual que Humanoid)
if (isBlock) {
    glTranslatef(0.0f, 0.1875f, -0.3125f);
    glScalef(0.375f, -0.375f, 0.375f);
    glRotatef(20.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
    GuiComponent::drawBlock3DModel(heldItem, light, false);
} else if (isBow) {
    glTranslatef(0.0f, 0.125f, 0.3125f);
    glRotatef(-20.0f, 0.0f, 1.0f, 0.0f);
    glScalef(0.625f, -0.625f, 0.625f);
    glRotatef(-100.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0f, -0.3f, 0.0f);
    glScalef(1.5f, 1.5f, 1.5f);
    glRotatef(50.0f, 0.0f, 1.0f, 0.0f);
    glRotatef(335.0f, 0.0f, 0.0f, 1.0f);
    glTranslatef(-0.9375f, -0.0625f, 0.0f);
    // draw extruded sprite in [0..1]x[0..1] -> si drawMobExtrudedSprite3D dibuja en [-0.5..0.5], compensar con glTranslatef(0.5f, 0.5f, 0.0f)
} else if (isHandEquipped) { // Espadas, palas, picos, hachas, azadas, caña, palo, blaze rod
    glScalef(0.625f, -0.625f, 0.625f);
    glRotatef(-100.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0f, -0.3f, 0.0f);
    glScalef(1.5f, 1.5f, 1.5f);
    glRotatef(50.0f, 0.0f, 1.0f, 0.0f);
    glRotatef(335.0f, 0.0f, 0.0f, 1.0f);
    glTranslatef(-0.9375f, -0.0625f, 0.0f);
    // + glTranslatef(0.5f, 0.5f, 0.0f) si el mesh está centrado en [-0.5..0.5]
} else { // Ítems planos normales (pociones, comida, lingotes, etc.)
    glTranslatef(0.25f, 0.1875f, -0.1875f);
    glScalef(0.375f, -0.375f, 0.375f);
    glRotatef(60.0f, 0.0f, 0.0f, 1.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(20.0f, 0.0f, 0.0f, 1.0f);
}
```
**ATENCIÓN CRÍTICA al origen del mesh en `drawMobExtrudedSprite3D()` (`MobSystem.cpp:321-355`)**:
- `drawMobExtrudedSprite3D()` dibuja el sprite en `[-0.5 .. +0.5]` en X e Y (centrado en `0,0`), mientras que `ItemInHandRenderer::renderItem` de MCPE (y `renderer.cpp:4706`) dibuja el sprite en `[0 .. 1]` en X e Y (con la empuñadura en `(0, 0)` y la punta en `(1, 1)`).
- Comprobarlo en `MobSystem.cpp:4887`: el arco de Skeleton YA compensa eso con `glTranslatef(0.5f, 0.5f, 0.0f)` justo antes de `drawMobExtrudedSprite3D()`!

### Todos los bugs de ítems en mano encontrados en `MobSystem.cpp`

1. **`Zombie`, `Husk`, `PigZombie` (`MobSystem.cpp:4719-4731`)**:
   - Usa una transformación improvisada de 3 líneas:
     ```cpp
     glTranslatef(-0.0625f, 0.5625f, -0.35f);
     glScalef(0.625f, -0.625f, 0.625f);
     glRotatef(-45.0f, 1.0f, 0.0f, 0.0f);
     ```
   - **Efecto visual**: la espada de oro del PigZombie y la espada/pala de hierro del Zombie/Husk flotan 0.35 bloques por delante de la muñeca y aparecen **de plano atravesadas horizontalmente** en lugar de empuñadas verticalmente de canto apuntando hacia adelante.
2. **`WitherSkeleton` (`MobSystem.cpp:4866-4869`)**:
   - Usa exactamente la misma transformación improvisada de 3 líneas para su espada de piedra -> espada atravesada y desprendida de la mano.
3. **`Skeleton` y `Stray` (`MobSystem.cpp:4865-4891`)**:
   - La rama elige espada vs arco según `if (m.type == MobType::WitherSkeleton)` en vez de según el ítem real (`m.heldItem.getId() == Item::mBow->getId()`). Si un Skeleton/Stray recoge una espada o un WitherSkeleton sostiene un arco, usa la matriz equivocada.
   - Además, en el brazo de Skeleton/Stray cuando sostiene el arco (`MobSystem.cpp:4846-4855`): la postura del arco está bien (`rightArm.xRot = -kPi * 0.5f + headPitchRad`), pero verificar que en la cadena del arco el `glTranslatef(-0.9375f, -0.0625f, 0.0f)` + `glTranslatef(0.5f, 0.5f, 0.0f)` coincida exactamente con `renderer.cpp:4684-4706` (en `MobSystem.cpp:4887` tiene `glTranslatef(-0.4375f, 0.4375f, 0.0f)` que es exactamente `-0.9375 + 0.5 = -0.4375` y `-0.0625 + 0.5 = +0.4375` — correcto!).
4. **`ZombieVillager` (`MobSystem.cpp:4760-4805`)**:
   - **No renderiza `m.heldItem` en absoluto** (ni en adulto ni en bebé). Un ZombieVillager que aparece con espada/pala o recoge un arma la tiene invisible.
5. **`Witch` (`MobSystem.cpp:5520-5528`)**:
   - Adjunta la poción a `witchModel.arms` con un offset improvisado (`glTranslatef(0, 2*kPxScale, -4*kPxScale); glScalef(0.55f, -0.55f, 0.55f)`).
   - Verificado en `WitchRenderer::additionalRendering` (`reference/1.0.2.1/libminecraftpe.so` @ `0x0121dc80`): en MCPE 1.0 la bruja levanta la nariz (`nose.xRot = -0.9f` al beber) y adjunta la poción a **`nose`** (con `translate(0.0625, 0.25, 0.0)`, `rotate(30°, X)`, `rotate(-5°, Y)`, `scale(0.375, -0.375, 0.375)`), o bien frente a la nariz/boca usando la matriz de ítem plano estándar.
6. **`getMobHeldItemTexturePath()` (`MobSystem.cpp:1379-1391`)**:
   - Solo mapea **6 ítems** (`mBow`, `mSword_stone`, `mSword_gold`, `mSword_iron`, `mShovel_iron`, `mFishingRod`). Cualquier otro ítem que un mob lleve o recoja (espada de madera/diamante, hachas, picos, bloques, pociones, comida, etc.) devuelve `""` y no se renderiza!
   - **Fix**: usar el mismo resolver de sprites de ítems del juego (`GuiComponent::getItemSpritePathAndTint` o fallback `Item::getIcon` -> `item_texture.json`) y soportar bloques 3D vía `GuiComponent::drawBlock3DModel()`.

### Fix exacto unificado para Área 3

Crear una única función helper en `MobSystem.cpp`:
```cpp
static void renderMobHeldItem(const MobModelPart& rightArm, const ItemInstance& item,
                              float cr, float cg, float cb, float light, bool isBaby);
```
- Usa la cadena matricial 1:1 de `renderer.cpp:4663-4723` (con `glTranslatef(0.5f, 0.5f, 0.0f)` antes de `drawMobExtrudedSprite3D` porque su quad es `[-0.5..0.5]`).
- Bifurca por el ítem real:
  1. `item.isBlock()` -> bloque 3D (`GuiComponent::drawBlock3DModel`).
  2. `Item::mBow && item.getId() == Item::mBow->getId()` -> cadena arco.
  3. `item.getItem()->isHandEquipped()` (espadas, palas, picos, hachas, azadas, caña, palos) -> cadena `HandEquipped` (empuñada verticalmente de canto).
  4. Resto -> cadena ítem plano regular.
- Llamar `renderMobHeldItem` en `Zombie`, `Husk`, `PigZombie`, `ZombieVillager` (adulto y bebé), `Skeleton`, `Stray`, `WitherSkeleton`.
- Corregir `Witch` para adjuntar la poción a `witchModel.nose` con la transformación de `WitchRenderer::additionalRendering` (`0x0121dc80`).

---

## Área 4 — Auditoría Completa 1:1 de TODOS los Modelos de Mobs en `MobSystem.cpp`

Contrastados los **39 tipos de mob** (`MobSystem.cpp:357-976` y `4450-5665`) contra:
- `assets/resource_packs/vanilla/models/mobs.json` (convertido a coordenadas Y-down de `ModelPart`: `pivY_down = 24 - py`, `boxY = py - (oy + sy)`)
- Dimensiones reales de las texturas PNG/TGA en `assets/resource_packs/vanilla/textures/entity/`
- Desensamblado de `reference/1.0.2.1/libminecraftpe.so` para modelos hardcodeados (`ShulkerModel`, `EndermiteModel`, `GuardianModel`)

### Tabla Completa de Auditoría (39 Mobs)

| # | Mob (`MobType`) | Textura (real px vs código) | Estado | Discrepancias encontradas |
|---|---|---|---|---|
| 1 | `Pig` | `pig/pig.png` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.pig` (pivotes, cubos, UVs, escala, bebé). |
| 2 | `Cow` | `cow/cow.png` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.cow`. |
| 3 | `MushroomCow` | `cow/mooshroom.png` 64×32 = 64×32 | **BUG** | **Bebé doble-escalado (`0.25x`)**: línea 4517 pone `mobScale = 0.5f` Y `renderQuadruped` vuelve a escalar el cuerpo bebé por `0.5f`. |
| 4 | `Sheep` | `sheep/sheep.tga` 64×32 = 64×32 | **OK** | Cuerpo, lana `inflate` (`+0.6` cabeza, `+1.75` cuerpo, `+0.5` patas) y animación de comer coinciden 1:1 con `geometry.sheep` / `geometry.sheep.sheared`. |
| 5 | `Chicken` | `chicken.png` 64×32 = 64×32 | **BUG** | **Pitch de cabeza invertido**: líneas 4660/4662/4664 usan `xRot = -headPitchRad` (negado) en `head`, `beak` y `wattle`. Todos los demás mobs usan `+headPitchRad`. |
| 6 | `Zombie` | `zombie/zombie.png` 64×64 = 64×64 | **BUG** | 1) Posición de espada/pala rota (Área 3). 2) Falta capa `hat` (`addBox(-4,-8,-4, 8,8,8, 0.5f)` uv `[32,0]`). |
| 7 | `Husk` | `zombie/husk.png` 64×64 = 64×64 | **BUG** | 1) Posición de ítem en mano rota (Área 3). 2) Falta capa `hat` (Husk usa `hat` en `husk.png` para los vendajes de la cabeza!). |
| 8 | `PigZombie` | `pig/pigzombie.png` 64×64 = 64×64 | **BUG** | 1) Posición de espada de oro rota (Área 3). 2) Falta capa `hat` (PigZombie usa `hat` en `pigzombie.png` para orejas/cráneo!). |
| 9 | `ZombieVillager` | `zombie/zombie_villager.png` 64×64 = 64×64 | **BUG** | 1) No renderiza ítem en mano (Área 3). 2) `head` y `nose` sin `inflate = 0.25f` (`mobs.json`: ambos cubos tienen `inflate: 0.25`). |
| 10 | `Skeleton` | `skeleton/skeleton.png` 64×32 = 64×32 | **BUG menor** | Geometría 1:1 con `geometry.skeleton`, pero rama de ítem en mano comprueba `WitherSkeleton` en lugar de `Item::mBow` (Área 3). |
| 11 | `Stray` | `skeleton/stray.tga` + `stray_overlay.png` 64×32 = 64×32 | **BUG menor** | Geometría y overlay (`+0.25f`) 1:1; mismo detalle de rama de ítem en mano que Skeleton (Área 3). |
| 12 | `WitherSkeleton` | `skeleton/wither_skeleton.png` 64×32 = 64×32 | **BUG** | Escala `1.2f` y geometría 1:1, pero posición de espada de piedra completamente rota (Área 3). |
| 13 | `Creeper` | `creeper/creeper.png` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.creeper` (y flash de explosión + capa cargada). |
| 14 | `Spider` | `spider/spider.png` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.spider` + pase emisivo de ojos. |
| 15 | `CaveSpider` | `spider/cave_spider.png` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.spider` a escala `0.7f` + pase emisivo de ojos. |
| 16 | `Wolf` | `wolf/wolf.tga` / `wolf_tame.tga` / `wolf_angry.tga` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.wolf` (orejas, hocico, melena, cola, sentado, collar teñido, mojado). |
| 17 | `Ocelot` | `cat/ocelot.png` + 3 gatos 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.ocelot` (estados normal/sentado/sigilo/sprint y bebé). |
| 18 | `Rabbit` | `rabbit/*.png` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.rabbit` (escala `0.6f`/`0.4f`, orejas, patas traseras/delanteras, cola, nariz). |
| 19–23 | `Horse`, `Donkey`, `Mule`, `SkeletonHorse`, `ZombieHorse` | `horse/*.png` 128×128 = 128×128 | **BUG GRAVE** | 1) **Brida/riendas/headSaddle congeladas**: `saddleMouthL`, `saddleMouthR`, `saddleMouthLine`, `saddleMouthLineR`, `headSaddle` **nunca** reciben `xRot`/`yRot` en `MobSystem.cpp:5110-5130` -> se quedan flotando desprendidas en el aire cuando el caballo mueve la cabeza! 2) **Rodillas partidas al caminar**: `leg1B/C`..`leg4B/C` tienen pivote propio en `y=16` y rotan alrededor de su propio pivote en lugar de seguir el extremo desplazado de `leg*A` (`y=9`) -> las patas inferiores se separan visualmente de los muslos al andar! |
| 24 | `Squid` | `squid.png` 64×32 = 64×32 | **OK (menor)** | Pivote desplazado 12px arriba en modelo (`y=12`/`y=19` vs `y=24`/`y=31`), pero compensado coherentemente con el `glTranslatef(0, 0.5f, 0)` de rotación corporal; forma y 8 tentáculos correctos. |
| 25 | `Bat` | `bat.png` 64×64 = 64×64 | **BUG menor** | Al descansar colgado (`isResting`), `Bat` rota `body.xRot = kPi` alrededor de su pivote sin desplazar Y (`head`/`body`/`wings` deberían colgar correctamente con `head.yRot = PI - yaw`, `head.xRot = PI - pitch`, y en vuelo falta el offset `glTranslatef(0, -0.1f, 0)`). |
| 26 | `PolarBear` | `polarbear.png` 128×64 = 128×64 | **BUG menor** | Oreja derecha (`MobSystem.cpp:688`, `addBox(2.5,-4,-1, 2,2,1)`) le falta `mirror = true` (en `mobs.json` el 4º cubo de `head` tiene `mirror: true`). |
| 27 | `Villager` | `villager/*.png` 64×64 = 64×64 | **OK** | Coincide 1:1 con `geometry.villager` (túnica `inflate=0.5`, brazos cruzados `xRot=-0.75`, nariz, cabeza bebé). |
| 28 | `Witch` | `witch.png` 64×128 = 64×128 | **BUG** | Geometría del cuerpo/sombrero coincide, pero la **poción al beber** está mal adjuntada a `arms` en lugar de `nose` (Área 3). |
| 29 | `IronGolem` | `iron_golem.png` 128×128 = 128×128 | **OK** | Coincide 1:1 con `geometry.irongolem` (cuerpo, cintura `inflate=0.5`, cabeza+nariz, brazos largos, rosa). |
| 30 | `SnowGolem` | `snow_golem.png` 64×64 = 64×64 | **OK** | Coincide 1:1 con `geometry.snowgolem` (`inflate=-0.5` en todas las piezas + calabaza en cabeza). |
| 31 | `Slime` | `slime/slime.png` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.slime` + `geometry.slime.armor` (capa translúcida externa). |
| 32 | `LavaSlime` | `slime/magmacube.png` 64×32 = 64×32 | **OK** | Coincide 1:1 con `geometry.lavaslime` (8 rodajas + núcleo interno). |
| 33 | `Silverfish` | `silverfish.png` 64×32 = 64×32 | **OK (menor)** | `bodyLayers[2]` tiene `addBox(-3,-2.5,-1, 6,5,2)` vs `mobs.json` `z=-1.5` (diferencia menor de 0.5px en Z). |
| 34 | `Ghast` | `ghast/ghast.png` + `ghast_shooting.png` 64×32 = 64×32 | **BUG menor** | Longitudes de tentáculos en `MobSystem.cpp:880` son `{11,9,13,12,11,10,12,12,9}` vs `mobs.json` `{9,11,8,9,13,11,12,12,13}`. |
| 35 | `Blaze` | `blaze.png` 64×32 = 64×32 | **BUG menor** | En `MobSystem.cpp:5553-5565`, los 3 anillos de varas orbitan a `y = 2, 6, 14` en lugar de `y = -2, 2, 11` (1.0.2.1), dejando el anillo superior por debajo de la cabeza en vez de rodeándola. |
| 36 | `EnderMan` | `enderman/enderman.tga` 64×32 = 64×32 | **BUG** | 1) Falta `hat` (mandíbula/capa exterior de cabeza `uv[0,16]`, `inflate=-0.5f`). 2) `rightArm` en `pos=(-5,-12,0)` en lugar de `mobs.json` `pos=(-3,-12,0)` (2px desplazado). 3) Falta pase emisivo de ojos brillantes (`enderman.tga` usa alfa=emisión igual que Spider). |
| 37–38 | `Guardian`, `ElderGuardian` | `guardian.png` / `guardian_elder.png` 64×64 = 64×64 | **BUG GRAVE** | **Modelo placeholder muy incompleto**: 1) Cuerpo solo tiene 1 cubo `12×12×12` en lugar de los **5 cubos** de `geometry.guardian`. 2) Faltan **completamente**: `eye`, `tailpart2` + aleta caudal, y las **12 púas animadas** (`spikepart0..11`). 3) `tail0` tiene `z=6` en vez de `7`, y `tail1` no es hijo de `tail0`. 4) `ElderGuardian` aplica `glScalef(2.35f)` después del flip Y con offset hackeado `-14*kPxScale` en lugar de `mobScale = 2.35f` en línea 4513. |
| 39 | `Shulker` | `shulker/shulker_purple.png` 64×64 = 64×64 | **BUG GRAVE** | 1) En `MobSystem.cpp:5610-5614`, `glTranslatef(0, -peek, 0)` envuelve tanto `lid` como `head`, levantando la cabeza dentro de la tapa! En 1.0.2.1 (`ShulkerModel` @ `0x0113e3f4`/`0x0113ea54`), **`head` permanece fijo en `pos=(0,12,0)`** y solo sube y gira (`lid.yRot`) la tapa `lid`. 2) `base`, `lid`, `head` tienen pivote `(0,0,0)` en vez de `(0,24,0)`, `(0,24,0)` y `(0,12,0)`. |
| 40 | `Endermite` | `endermite.png` 64×32 = 64×32 | **BUG** | Verificado contra `EndermiteModel::EndermiteModel` (`0x0112fc0c`) y `BODY_SIZES` (`0x01cbca68`): 1) UV de `bodyParts[3]` es `(0, 18)` (`0x12`), NO `(0, 20)`! 2) Tamaño de `bodyParts[3]` es `1×2×1`, NO `2×2×1`! 3) Offsets Z de las cajas son `-d/2` (`-1.0, -2.5, -0.5, -0.5`) y posiciones Z son `(-3.5, 0.0, 3.0, 4.0)` (no `4.5`). |

---

### Especificaciones Exactas 1:1 de los Fixes de Modelos (`MobSystem.cpp`)

#### 4.1 `Guardian` y `ElderGuardian` (`MobSystem.cpp:920-928, 4513, 5588-5605`)
Reemplazar `GuardianModelData` con la geometría completa 1:1 de `mobs.json` (`geometry.guardian`, 64×64):
- **`head` (`pos=(0,0,0)`)** — 5 cubos:
  1. `uv(0, 0)`: `addBox(-6.0f, 10.0f, -8.0f, 12, 12, 16)`
  2. `uv(0, 28)`: `addBox(-8.0f, 10.0f, -6.0f, 2, 12, 12)`
  3. `uv(0, 28)`, `mirror=true`: `addBox(6.0f, 10.0f, -6.0f, 2, 12, 12)`
  4. `uv(16, 40)`, `mirror=true`: `addBox(-6.0f, 8.0f, -6.0f, 12, 2, 12)`
  5. `uv(16, 40)`, `mirror=true`: `addBox(-6.0f, 22.0f, -6.0f, 12, 2, 12)`
- **`eye` (`pos=(0, 0, -8.25f)`)**: `uv(8, 0)`, `addBox(-1.0f, 15.0f, 0.0f, 2, 2, 1)` (hijo de `head`).
- **Cola jerárquica (hijos encadenados `head -> tail0 -> tail1 -> tail2`)**:
  - `tail0`: `uv(40, 0)`, `addBox(-2.0f, 14.0f, 7.0f, 4, 4, 8).setPos(0.0f, 0.0f, 0.0f)`
  - `tail1` (hijo de `tail0`): `uv(0, 54)`, `addBox(0.0f, 14.0f, 0.0f, 3, 3, 7).setPos(-1.5f, 0.5f, 14.0f)`
  - `tail2` (hijo de `tail1`): `uv(41, 32)`, `addBox(0.0f, 14.0f, 0.0f, 2, 2, 6)` + `uv(25, 19)`, `addBox(1.0f, 10.5f, 3.0f, 1, 9, 9)`, `setPos(0.5f, 0.5f, 6.0f)`
  - Animación cola (`GuardianModel::setupAnim`): `tail0.yRot = sin(swim) * PI * 0.05f`, `tail1.yRot = sin(swim) * PI * 0.1f`, `tail2.yRot = sin(swim) * PI * 0.15f`.
- **12 púas (`spikepart[12]`, hijos de `head`)**:
  - Cada una `uv(0, 0)`, `addBox(-1.0f, -4.5f, -1.0f, 2, 9, 2)`.
  - Ángulos base (`xRot, yRot, zRot`) y direcciones radiales estándar de MCPE/Java 1.10 (`GuardianModel`):
    - `spikeX[12] = { 0, 0, 0, 0, -1, 1, 1, -1, -1, 1, 1, -1 }` (multiplicado por `ext`)
    - `spikeY[12] = { 1, 1, -1, -1, 1, 1, -1, -1, 0, 0, 0, 0 }` (offset alrededor de `y = 16.0f`)
    - `spikeZ[12] = { -1, 1, 1, -1, 0, 0, 0, 0, -1, -1, 1, 1 }`
    - Rotaciones `xRotDeg[12] = { 45, 135, 225, 315, 0, 0, 0, 0, 90, 90, 90, 90 }`, `zRotDeg[12] = { 0, 0, 0, 0, 45, -45, -135, 135, 45, -45, -135, 135 }` (extensión `ext = 8.0f + (1.0f - spikeAnim) * 2.0f + sin(age * 1.5f + i) * 0.55f`, `pos = (spikeX[i]*ext, 16.0f + spikeY[i]*ext, spikeZ[i]*ext)`).
- **`ElderGuardian`**: mover `else if (m.type == MobType::ElderGuardian) mobScale = 2.35f;` a línea 4513 y eliminar el bloque `glScalef(2.35f)`/`glTranslatef(0, -14*kPxScale, 0)` de líneas 5590-5594.

#### 4.2 `Horse` / `Donkey` / `Mule` / `SkeletonHorse` / `ZombieHorse` (`MobSystem.cpp:5099-5239`)
1. **Propagar `headXRot` y `headYRot` a los accesorios de la cabeza** (líneas 5110-5130):
   - Copiar `xRot = headXRot; yRot = headYRot;` también a: `horseModel.saddleMouthL`, `horseModel.saddleMouthR`, `horseModel.saddleMouthLine`, `horseModel.saddleMouthLineR`, `horseModel.headSaddle`.
2. **Corregir la articulación de las patas inferiores (`leg*B`, `leg*C`)** (`MobSystem.cpp:5131-5142`):
   - En MCPE `HorseModel`, `leg*B` y `leg*C` se posicionan en el extremo rotado de `leg*A` usando trigonometría (`leg1B.y = leg1A.y + sin(PI/2 + leg1A.xRot) * 7.0f`, `leg1B.z = leg1A.z + cos(PI/2 + leg1A.xRot) * 7.0f` — o más limpio: renderizar `leg*B` y `leg*C` como **hijos** de `leg*A` haciendo `leg1A.translateTo(kPxScale)` con `leg1B`/`leg1C` en coordenadas locales relativas `(0, 7, 0)` y `xRot = 0` o ligero doblado de rodilla!). Esto garantiza que los cascos y espinillas **nunca** se separen de los muslos.

#### 4.3 `Shulker` (`MobSystem.cpp:930-938, 5606-5616`)
Reemplazar `ShulkerModelData` con la geometría 1:1 de `ShulkerModel::ShulkerModel` (`0x0113e3f4`) y `ShulkerModel::setupAnim` (`0x0113ea54`):
- `base`: `uv(0, 28)`, `addBox(-8.0f, -8.0f, -8.0f, 16, 8, 16).setPos(0.0f, 24.0f, 0.0f)`
- `lid`: `uv(0, 0)`, `addBox(-8.0f, -16.0f, -8.0f, 16, 12, 16).setPos(0.0f, 24.0f, 0.0f)`
- `head`: `uv(0, 52)`, `addBox(-3.0f, 0.0f, -3.0f, 6, 6, 6).setPos(0.0f, 12.0f, 0.0f)`
- En render (`5606-5616`):
  - `base.render(...)` en `y = 24`.
  - `head.yRot = netHeadYawRad; head.xRot = headPitchRad; head.render(...)` — **SIN trasladar con `peek`** (se queda dentro de la caja mientras la tapa sube).
  - `lid.yOffset = -peek * 16.0f;` (ej. `peek` en `[0..0.5]` -> sube hasta 8px = 0.5 bloques) y `lid.yRot = (peek > 0.3f) ? ... : 0.0f;` (giro en Y cuando se abre, según `ShulkerModel::setupAnim`), y `lid.render(...)`.

#### 4.4 `Endermite` (`MobSystem.cpp:940-952`)
Reemplazar con los valores exactos de `libminecraftpe.so` (`0x0112fc0c`, `BODY_SIZES` @ `0x01cbca68`):
- UVs: `(0, 0)`, `(0, 5)`, `(0, 14)`, **`(0, 18)`** (64×32)
- Cajas y pivotes:
  - `bodyParts[0]`: `addBox(-2.0f, 0.0f, -1.0f, 4, 3, 2).setPos(0.0f, 21.0f, -3.5f)`
  - `bodyParts[1]`: `addBox(-3.0f, 0.0f, -2.5f, 6, 4, 5).setPos(0.0f, 20.0f, 0.0f)`
  - `bodyParts[2]`: `addBox(-1.5f, 0.0f, -0.5f, 3, 3, 1).setPos(0.0f, 21.0f, 3.0f)`
  - `bodyParts[3]`: `addBox(-0.5f, 0.0f, -0.5f, 1, 2, 1).setPos(0.0f, 22.0f, 4.0f)`

#### 4.5 `EnderMan` (`MobSystem.cpp:905-918, 5573-5587`)
- Añadir `MobModelPart hat(0, 16, 64, 32)`: `hat.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, -0.5f).setPos(0.0f, -14.0f, 0.0f)` (sigue `head.yRot`/`head.xRot`; si `m.isAggressive`, levantar `head.yOffset = -5.0f` dejando `hat` en `0.0f` para abrir la mandíbula!).
- Corregir `rightArm.setPos(-3.0f, -12.0f, 0.0f)` (en lugar de `-5.0f`, verificado 1:1 con `mobs.json:431`).
- Añadir pase emisivo de ojos (como Spider/CaveSpider) o verificar alfa de `enderman.tga`.

#### 4.6 Fixes puntuales restantes en `MobSystem.cpp`
- **`Chicken` (`4660, 4662, 4664`)**: cambiar `-headPitchRad` -> `headPitchRad`.
- **`MushroomCow` bebé (`4517`)**: eliminar `|| m.type == MobType::MushroomCow` de la línea `mobScale = 0.5f;` (ya escala en `renderQuadruped`).
- **`Zombie` / `Husk` / `PigZombie` (`440-453, 4697-4758`)**: añadir `MobModelPart hat(32, 0, 64, 64)` con `addBox(-4, -8, -4, 8, 8, 8, 0.5f).setPos(0, 0, 0)` sincronizado con `head.yRot`/`head.xRot` y renderizado junto a `head` (adulto y bebé).
- **`ZombieVillager` (`825-826`)**: añadir `0.25f` de `inflate` a `head` y `nose` (`mobs.json`).
- **`PolarBear` (`688`)**: marcar el 4º cubo de `head` (oreja derecha `(2.5, -4, -1, 2, 2, 1)`) con `mirror = true` (o crear `MobModelPart` auxiliar / flag `mirror` en `addBox`).
- **`Ghast` (`880`)**: actualizar `len[9]` a `{ 9, 11, 8, 9, 13, 11, 12, 12, 13 }` (`mobs.json`).
- **`Blaze` (`5553-5565`)**: ajustar alturas Y de los 3 anillos de varas de `2, 6, 14` a `-2, 2, 11` (1.0.2.1).
- **`Bat` (`4483-4486, 5295-5337`)**: en vuelo añadir `glTranslatef(0.0f, -0.1f, 0.0f)` + bobbing; en reposo ajustar `head.yOffset`/`body.yOffset` para colgar correctamente boca abajo del techo.

---

## Orden de Implementación Recomendado para `@integrador`

1. **Bloque A — Redstone (`Repeater` y `Comparator`)**:
   - `CircuitSystem.cpp` (`if (mLockGraph) return nullptr;` en `createComponent`).
   - `ComparatorBlock.cpp` (`use()` y `_refreshOutputState()`), `RepeaterCapacitor.cpp` (`setDelay`, `checkLock`), `CircuitSceneGraph.cpp` (wire perpendicular), `DaylightDetectorBlock.cpp` (`allowAttachments`).
   - `renderer.cpp` (`LevelChunk::onLoaded` para circuitos guardados + sonido clic de comparador).
   - `InventoryScreens.cpp` + `DispenserBlock.cpp` + `DetectorRailBlock.cpp` (señal comparadora real de cofres, hornos, dispensadores y detector rails).
2. **Bloque B — Portal del End**:
   - `renderer.cpp:7410-7412` (eliminar doble inversión en `Block::mEndPortalFrame`).
   - `renderer.cpp:9690-9797` (+ `RenderChunk.cpp` si hace falta): renderizar `TerrainLayer::EndPortal` con textura `textures/entity/end_portal.png` animada.
3. **Bloque C — Ítems en mano de mobs**:
   - Helper unificado `renderMobHeldItem()` en `MobSystem.cpp` + resolver genérico de textura/bloque + conectar a `Zombie`/`Husk`/`PigZombie`/`ZombieVillager`/`Skeleton`/`Stray`/`WitherSkeleton` + `Witch` en `nose`.
4. **Bloque D — Modelos de mobs**:
   - `Guardian`/`ElderGuardian` (5 cubos + ojo + cola completa + 12 púas + escala), `Horse` (brida/headSaddle + rodillas articuladas), `Shulker`, `Endermite`, `EnderMan`, `Chicken`, `MushroomCow` bebé, `Zombie`/`Husk`/`PigZombie` `hat`, `ZombieVillager`, `PolarBear`, `Ghast`, `Blaze`, `Bat`.
