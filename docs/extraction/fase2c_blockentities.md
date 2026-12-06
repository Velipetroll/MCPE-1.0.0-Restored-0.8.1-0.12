# Fase 2C — `MovingBlock` (ID 250), 21 `BlockEntity` + Completar `Chest`/`Furnace`/`Sign`, Grupo B, `BlockTessellator` y 12 `BlockEntityRenderer`

> **Fuentes verificadas 1:1 (cero aproximaciones):**
> - `docs/extraction/blocks.md` (§4, §6.3, §7 Grupo B, §8 `[PENDIENTE]` resueltos)
> - Desensamblados verificados en `reference/1.0.2.1/libminecraftpe.so`:
>   - `MovingBlock` (`0x00cb012d..0x00cb0260`)
>   - `BeaconBlockEntity`: `_saveClientSideState` (`0x00c9d2a0`), `_loadClientSideState` (`0x00c9d484`), `_checkShape` (`0x00c9cca8`), `_applyEffects` (`0x00c9ce80`), `getTierEffects` (`0x00c9d938`)
>   - `BaseMobSpawner`: `load` (`0x00c51610`), `save` (`0x00c522d0`), `tick` (`0x00c50e21`)
>   - `BrewingStandBlockEntity::brew` (`0x00ca28c4`) + `PotionBrewing::initPotionBrewing` (`0x00bc7870`)
>   - `PistonBlockEntity`: `tick` (`0x00cb36c8`), `_attachedBlockWalker` (`0x00cb44b4`), `MovingBlockEntity::moveCollidedEntities` (`0x00cb1154`)
>   - `ChalkboardBlockEntity` (`0x00ca4481..0x00ca4e79`)
>   - `BlockEntityRenderDispatcher::init` (`0x0120050c..0x012007a8`) y los 12 `BlockEntityRenderer` (`0x01200bf5..0x01207c51`)
> - Código base inspeccionado: `BlockEntity.{h,cpp}`, `BlockEntityRendererId.h`, `ChestBlockEntity.{h,cpp}`, `FurnaceBlockEntity.{h,cpp}`, `SignBlockEntity.{h,cpp}`, `StructureBlockEntity.h`, `Block.cpp:629,643-644`, `BlockTessellator.cpp:815-867,5232-5376,5725-5741`, y los 17 bloques del Grupo B.

---

## Objetivo de la Sub-fase 2C

1. Implementar `MovingBlock` (ID `250`) y registrarlo en `Block::initBlocks()` (`Block.cpp:644`, reemplazando el placeholder `Block` genérico) + descomentar `StructureVoid` (ID `217`, `Block.cpp:629`).
2. Implementar las **21 clases `BlockEntity` faltantes** (`BlockEntityFactory::createBlockEntity()` completo para los 25 tipos, incluyendo `EnderChest`, `StructureBlock` y `Chalkboard`) + completar `ChestBlockEntity`, `FurnaceBlockEntity` y `SignBlockEntity`.
3. Implementar `PotionBrewing` (`handheld/src/common/world/item/alchemy/PotionBrewing.{h,cpp}`) con las recetas exactas de MCPE 1.0.2.1 para `BrewingStandBlockEntity::brew()`.
4. Reactivar los **17 bloques del Grupo B** (`docs/extraction/blocks.md` §7 Grupo B) y los hooks de `BlockEntity` que quedaron diferidos de 2B (`ComparatorBlockEntity`, `PistonBlockEntity`, `MusicBlockEntity`, `DaylightDetectorBlockEntity`, `ChestBlockEntity`, `DispenserBlockEntity`, `HopperBlockEntity`, `SkullBlockEntity`, `StructureBlockEntity`).
5. Completar `BlockTessellator.cpp` (`tessellateFlowerPotInWorld` con `FlowerPotBlockEntity`, `tessellateCauldronInWorld` con color de `CauldronBlockEntity`, `tessellateStructureVoidInWorld`).
6. Implementar `BlockEntityRenderDispatcher` + `BlockEntityRenderer` base y los **12 renderers** bajo `handheld/src/common/client/renderer/blockentity/` e integrarlos en `renderer.cpp` (para los chunks cargados).

**Criterio de salida**: `cmake --build build -j$(nproc)` verde con código `0`.

---

## Paso 1: `MovingBlock` (ID 250) y `StructureVoid` (ID 217)

### 1.1 Crear `handheld/src/common/world/level/block/MovingBlock.{h,cpp}`
Verificado en `0x00cb012d..0x00cb0260`:
- Hereda de `EntityBlock`.
- Ctor: `MovingBlock(const std::string& nameId, int id)` → `EntityBlock(nameId, id, Material::getMaterial(MaterialType::Dirt))`, `setSolid(false)`, `mBlockEntityType = BlockEntityType::MovingBlock`, `mProperties = BlockProperty::Immovable`, `mRenderLayer = BlockRenderLayer::RENDERLAYER_OPTIONAL_ALPHATEST`, `setDestroyTime(-1.0f)`, `setExplodeable(6000000.0f)`.
- `bool canBeSilkTouched() const override { return false; }`
- `ItemInstance asItemInstance(BlockSource&, const BlockPos&, int) const override { return ItemInstance(); }`
- `const AABB& getVisualShape(BlockSource& region, const BlockPos& pos, AABB& bufferAABB, bool isClipping) const override`: consulta `MovingBlockEntity* mbe = static_cast<MovingBlockEntity*>(region.getBlockEntity(pos))`; si existe y `mbe->getBlock().id != BlockID::AIR`, devuelve la `getVisualShape` del bloque en movimiento (o `AABB::EMPTY`).
- `const AABB& getAABB(...) const override`: delega al bloque en movimiento (o `AABB::EMPTY`).

### 1.2 `handheld/src/common/world/level/block/Block.cpp`
- `L629`: descomentar `mStructureVoid = &registerBlock<StructureVoid>("structure_void", 217).setCategory(CreativeItemCategory::Tools).setExplodeable(6000000);`
- `L643-644`: reemplazar el placeholder `Block` por `mMovingBlock = &registerBlock<MovingBlock>("movingBlock", 250).setDestroyTime(-1).setExplodeable(6000000).setCategory(CreativeItemCategory::None);`

---

## Paso 2: `PotionBrewing` (Recetas 1:1 de MCPE 1.0.2.1)

Crear `handheld/src/common/world/item/alchemy/PotionBrewing.{h,cpp}` (`0x00bc7870..0x00bcc87c`):
- `static void initPotionBrewing();` (idempotente; llamar tras `Potion::initPotions()` y `Item::registerItems()`)
- `static bool isIngredient(const ItemInstance& item);`
- `static bool hasMix(const ItemInstance& source, const ItemInstance& ingredient);`
- `static ItemInstance mix(const ItemInstance& ingredient, const ItemInstance& source);`
- **Contenedores válidos (`mValidContainers`)**: `Item::mPotion`, `Item::mSplash_potion`, `Item::mLingering_potion`.
- **Conversiones de contenedor (`mContainerMixes`)**:
  - `mPotion` + `mSulphur` (gunpowder) → `mSplash_potion` (mismo `auxValue`)
  - `mSplash_potion` + `mDragon_breath` → `mLingering_potion` (mismo `auxValue`)
- **Mezclas de pociones (`mPotionMixes`)** (37 pociones `0..36`, 1:1 con 1.0.2.1):
  - `Water` + `mNether_wart` → `Awkward`
  - `Water` + `mRedStone` → `LongMundane`
  - `Water` + `mYellowDust` (glowstone) → `Thick`
  - `Water` + `mFermented_spider_eye` → `Weakness`
  - `Water` + (`mSugar`/`mRabbitFoot`/`mMagma_cream`/`mSpeckled_melon`/`mSpider_eye`/`mGhast_tear`/`mBlazePowder`) → `Mundane`
  - `Awkward` + `mGoldenCarrot` → `Nightvision` (+ `mRedStone` → `LongNightvision`; + `mFermented_spider_eye` → `Invisibility` / `LongInvisibility`)
  - `Invisibility` + `mRedStone` → `LongInvisibility`
  - `Awkward` + `mRabbitFoot` → `Leaping` (+ `mRedStone` → `LongLeaping`; + `mYellowDust` → `StrongLeaping`; + `mFermented_spider_eye` → `Slowness` / `LongSlowness`)
  - `Awkward` + `mMagma_cream` → `FireResistance` (+ `mRedStone` → `LongFireResistance`)
  - `Awkward` + `mSugar` → `Swiftness` (+ `mRedStone` → `LongSwiftness`; + `mYellowDust` → `StrongSwiftness`; + `mFermented_spider_eye` → `Slowness` / `LongSlowness`)
  - `Slowness` + `mRedStone` → `LongSlowness`
  - `Awkward` + `mFish_raw_pufferfish` → `WaterBreathing` (+ `mRedStone` → `LongWaterBreathing`)
  - `Awkward` + `mSpeckled_melon` → `Healing` (+ `mYellowDust` → `StrongHealing`; + `mFermented_spider_eye` → `Harming` / `StrongHarming`)
  - `Harming` + `mYellowDust` → `StrongHarming`
  - `Awkward` + `mSpider_eye` → `Poison` (+ `mRedStone` → `LongPoison`; + `mYellowDust` → `StrongPoison`; + `mFermented_spider_eye` → `Harming` / `StrongHarming`)
  - `Awkward` + `mGhast_tear` → `Regeneration` (+ `mRedStone` → `LongRegeneration`; + `mYellowDust` → `StrongRegeneration`)
  - `Awkward` + `mBlazePowder` → `Strength` (+ `mRedStone` → `LongStrength`; + `mYellowDust` → `StrongStrength`)
  - `Weakness` + `mRedStone` → `LongWeakness`

---

## Paso 3: Completar los 3 `BlockEntity` Existentes + Crear los 21 Faltantes

### 3.1 Helper de señal comparador para contenedores (`Container` / `BlockEntity`)
Fórmula exacta 1:1 de `Container::getRedstoneSignalFromContainer()`:
```cpp
int items = 0;
float totalFill = 0.0f;
for (int i = 0; i < getContainerSize(); ++i) {
    ItemInstance* item = getItem(i);
    if (item && !item->isNull() && item->getStackSize() > 0) {
        totalFill += static_cast<float>(item->getStackSize()) / static_cast<float>(std::min(getMaxStackSize(), static_cast<int>(item->getMaxStackSize())));
        ++items;
    }
}
totalFill /= static_cast<float>(getContainerSize());
return Math::floor(totalFill * 14.0f) + (items > 0 ? 1 : 0);
```

### 3.2 Completar los 3 existentes (`handheld/src/common/world/level/block/entity/`)
1. **`ChestBlockEntity.{h,cpp}`**:
   - Añadir soporte completo de cofre doble: `pairWith(ChestBlockEntity* chest, bool lead)`, `unpair()`, `isLargeChest() const`, `isMainSubchest() const`, `getPairedChestPosition() const`, `canOpen(BlockSource& region) const` (bloque sólido opaco encima bloquea apertura; `EnderChest` incluido), `openBy(Player& player)`, `getOpenCount() const`, `getOpenness() const`, `getOldOpenness() const`, `triggerEvent(int b0, int b1)` (`b0 == 1` actualiza `mOpenCount = b1`), `getRedstoneSignalFromContainer()`, NBT `"CustomName"`, `"pairx"`, `"pairz"`, `"Items"`.
   - Soportar `BlockEntityType::EnderChest` (instanciado con `TR_ENDERCHEST_RENDERER`).
2. **`FurnaceBlockEntity.{h,cpp}`**:
   - Heredar o exponer interfaz compatible `Container`: `getRedstoneSignalFromContainer()`, `canPullOutItem(int slot, int face, ItemInstance*)` (slot 2 o cubo vacío en slot 1), `canPushInItem(int slot, int face, ItemInstance*)` (cara `UP` → slot 0; lateral → slot 1 si `isFuel`), NBT `"BurnDuration"`, `"CustomName"` además de `"BurnTime"`, `"CookTime"`, `"Items"`.
3. **`SignBlockEntity.{h,cpp}`**:
   - Añadir soporte NBT `"text"` (lectura legacy además de `"Text1".."Text4"`), `getMessage(int line)`, `setMessage(const std::string& fullText)` y `mRendererId = TR_SIGN_RENDERER`.

### 3.3 Crear las 21 clases faltantes (`handheld/src/common/world/level/block/entity/`)

| # | Archivo (`world/level/block/entity/`) | `BlockEntityType` / `RendererId` | Claves NBT verificadas 1:1 | Métodos clave / Mecánicas 1:1 |
|---:|---|---|---|---|
| 1 | `BaseMobSpawner.{h,cpp}` + `MobSpawnerBlockEntity.{h,cpp}` | `MobSpawner` / `TR_MOBSPAWNER_RENDERER` | `EntityId` (int), `Delay` (short), `MinSpawnDelay` (short, 200), `MaxSpawnDelay` (short, 800), `SpawnCount` (short, 4), `MaxNearbyEntities` (short, 6), `RequiredPlayerRange` (short, 16), `SpawnRange` (short, 4), `SpawnData`, `SpawnPotentials` | `getSpawner()`, `setEntityId(EntityType)`, `tick(BlockSource&)` (rango jugador 16, cuenta regresiva `mSpawnDelay`, actualiza ángulo de rotación `mSpin`/`mOSpin` para renderer). |
| 2 | `SkullBlockEntity.{h,cpp}` | `Skull` / `TR_SKULL_RENDERER` | `SkullType` (byte `0..5`), `Rot` (byte `0..15`), `MouthMoving` (bool) | `enum class SkullType { SKELETON=0, WITHER=1, ZOMBIE=2, CHAR=3, CREEPER=4, DRAGON=5 }`, `getSkullType()`, `setSkullType(SkullType)`, `getRotation()`, `setRotation(int)`, `setMouthMoving(bool)`, `getMouthTickCount()`, `tick()` (incrementa `mMouthTickCount` si `mMouthMoving` y Dragon Head). |
| 3 | `FlowerPotBlockEntity.{h,cpp}` | `FlowerPot` / `TR_DEFAULT_RENDERER` | `item` (short BlockID), `mData` (int) | `getPlantItem()` (`const Block*`), `getItemData()`, `setPlantItem(const Block*, int)`. Requerido por `FlowerPotBlock` y `BlockTessellator::tessellateFlowerPotInWorld`. |
| 4 | `BrewingStandBlockEntity.{h,cpp}` | `BrewingStand` / `TR_DEFAULT_RENDERER` | `Items` (4 slots: 0=ingrediente, 1..3=botellas), `Slot`, `CookTime` (short), `CustomName` | `BREW_TIME = 400` ticks (20s), `CONTAINER_SIZE = 4`, `tick()` decrece `mBrewTime` y al llegar a 0 llama `brew()` usando `PotionBrewing::mix()`, `getRedstoneSignalFromContainer()`. |
| 5 | `EnchantingTableEntity.{h,cpp}` | `EnchantingTable` / `TR_ENCHANTER_RENDERER` | `CustomName` | `tick()` (`0x00ca9ee1`): anima `mOpen`/`mOOpen`, `mRot`/`mORot`, `mFlip`/`mOFlip` del libro hacia el jugador más cercano (rango 3.0, factores `0.1f`, `0.02f`, `0.2f`, `0.4f`). |
| 6 | `DaylightDetectorBlockEntity.{h,cpp}` | `DaylightDetector` / `TR_DEFAULT_RENDERER` | *(base)* | `tick()` (`0x00ca8719`): cada 20 ticks (`(mTickCount % 20) == 0`) llama `DaylightDetectorBlock::updateSignalStrength(region, mPosition)`. |
| 7 | `MusicBlockEntity.{h,cpp}` | `Music` / `TR_DEFAULT_RENDERER` | `note` (byte `0..24`) | `bool mOn = false;`, `tune()` (`mNote = (mNote + 1) % 25`), `playNote(BlockSource&, const BlockPos&)` (calcula instrumento `0..4` según `Material` del bloque inferior: Stone→1 bd, Sand→2 snare, Glass→3 hat, Wood→4 bassattack, resto→0 harp; si `pos.above()` es aire llama `block->triggerEvent(region, pos, instrument, mNote)`). |
| 8 | `ComparatorBlockEntity.{h,cpp}` | `Comparator` / `TR_DEFAULT_RENDERER` | `OutputSignal` (int) | `getOutputSignal()`, `setOutputSignal(int)`, `tick(BlockSource&)`: lee `getComparatorSignal` del bloque detrás (o a 2 bloques a través de bloque sólido) y lo inyecta en `ComparatorCapacitor::setAnalogStrength`. |
| 9 | `DispenserBlockEntity.{h,cpp}` | `Dispenser` / `TR_DEFAULT_RENDERER` | `Items` (9 slots), `Slot`, `CustomName` | `CONTAINER_SIZE = 9`, `getRandomSlot()` (selección uniforme entre slots no vacíos, `-1` si vacío), `getRedstoneSignalFromContainer()`, `getItem`/`setItem`/`removeItem`. |
| 10 | `DropperBlockEntity.{h,cpp}` | `Dropper` / `TR_DEFAULT_RENDERER` | *(hereda de `DispenserBlockEntity`)* | `pushOutItems(BlockSource&, const BlockPos&, FacingID)`: intenta insertar 1 ítem en contenedor frontal (`Chest`/`Furnace`/`Hopper`/`Dispenser`/`Dropper`/`BrewingStand`), si no hay contenedor devuelve `false` para que `DropperBlock` lo suelte. |
| 11 | `HopperBlockEntity.{h,cpp}` | `Hopper` / `TR_DEFAULT_RENDERER` | `Items` (5 slots), `Slot`, `CustomName`, `TransferCooldown` (int, 8t) | `CONTAINER_SIZE = 5`, `MOVE_ITEM_SPEED = 8`, `tick(BlockSource&)`: si `HopperBlock::isTurnedOn(data)` y cooldown == 0, ejecuta `pushOutItems` hacia la cara de salida y `pullInItems` desde el contenedor superior; `getRedstoneSignalFromContainer()`, `checkForSmeltEverythingAchievement(BlockSource&)`. |
| 12 | `CauldronBlockEntity.{h,cpp}` | `Cauldron` / `TR_DEFAULT_RENDERER` | `Items`, `Slot`, `PotionId` (short, -1=agua), `IsSplash` (bool), `PotionType` (short), `CustomColor` (int), `CustomName` | `getPotionId()`, `setPotionId(int)`, `getPotionType()`, `setPotionType(Potion::PotionType)`, `hasCustomColor()`, `getCustomColor()`, `setCustomColor(const Color&)`, `getColor()`, `getPotionColor()`, `mixDyes()`. |
| 13 | `ItemFrameBlockEntity.{h,cpp}` | `ItemFrame` / `TR_ITEMFRAME_RENDERER` | `Item` (CompoundTag), `ItemRotation` (float/int 0..7), `ItemDropChance` (float, 1.0f) | `getItem()`, `setItem(BlockSource&, const ItemInstance&)`, `getRotation()`, `rotateFramedItem(BlockSource&)`, `dropFramedItem(BlockSource&, bool)`, `getClockFrame()`, `getComparatorSignal()` (`0` si vacío, `1 + (rot % 8)` si tiene ítem). |
| 14 | `PistonBlockEntity.{h,cpp}` | `PistonArm` / `TR_PISTONARM_RENDERER` | `Progress` (float), `LastProgress` (float), `State` (byte), `NewState` (byte), `Sticky` (bool), `AttachedBlocks` (IntArray/List), `BreakBlocks` (IntArray/List) | `enum class PistonState { Retracted=0, Expanding=1, Expanded=2, Retracting=3 }`, `isSticky()`, `isExpanded()`, `isRetracted()`, `isRetracting()`, `getProgress(float alpha)`, `getFacingDir(BlockSource&)`, `tick(BlockSource&)` (`0x00cb36c8`: paso `0.5f`/tick, consulta `CircuitSystem::getStrength(pos)`, crea `MovingBlock`/`MovingBlockEntity` en `_spawnMovingBlocks`, coloca bloques finales en `_spawnBlocks`), `_attachedBlockWalker(region, pos, curDir, pistonDir)` (`0x00cb44b4`: límite estricto **12 bloques**, respeta `Immovable`/`BreakOnPush`, propaga caras adyacentes en `Block::mSlimeBlock`). |
| 15 | `MovingBlockEntity.{h,cpp}` | `MovingBlock` / `TR_MOVINGBLOCK_RENDERER` | `movingBlockId` (byte), `movingBlockData` (byte), `pistonPosX/Y/Z` (int), `movingEntity` (CompoundTag) | `getBlock()` (`FullBlock`), `getDrawPos(BlockSource&, float alpha)`, `moveCollidedEntities(PistonBlockEntity&, BlockSource&)` (`0x00cb1154`: empuja entidades en dirección del pistón y lanza con rebote si `BlockProperty::Slime`), `tick(BlockSource&)`. |
| 16 | `ChalkboardBlockEntity.{h,cpp}` | `Chalkboard` / `TR_CHALKBOARD_RENDERER` | `BaseX/Y/Z` (int), `Text` (string), `Size` (int), `OnGround` (bool) | `enum class ChalkboardSize { OnebyOne=0, TwobyOne=1, ThreebyTwo=2 }`, `getChalkboardSize()`, `isOnGround()`, `isBaseChalkboard()`, `getBaseChalkboard(BlockSource&)`, `getText()`, `setText()`, `getRotation(BlockSource&)`, `calculateAllBlocks(...)`. |
| 17 | `BeaconBlockEntity.{h,cpp}` | `Beacon` / `TR_BEACON_RENDERER` | `primary` (int), `secondary` (int) *(verificados en `0x00c9d2a0`/`0x00c9d484`)* | `tick(BlockSource&)`: cada 80 ticks (`mTickCount % 80 == 0`) ejecuta `_checkShape()` (pirámide niveles 1..4 de `mIronBlock`/`mGoldBlock`/`mDiamondBlock`/`mEmeraldBlock` + cielo despejado) y `_applyEffects()` (rango `levels*10 + 10`, duración `(9 + levels*2)*20`, `getTierEffects()`: L1 Speed/Haste, L2 Resistance/Jump, L3 Strength, L4 Regeneration); `getLevels()`, `getBeamSections()`, `hasAlphaLayer() = true`. |
| 18 | `EndPortalBlockEntity.{h,cpp}` | `EndPortal` / `TR_DEFAULT_RENDERER` | *(base)* | Contenedor mínimo de `BlockEntityType::EndPortal`. |
| 19 | *(EnderChest usa `ChestBlockEntity`)* | `EnderChest` / `TR_ENDERCHEST_RENDERER` | *(inventario en jugador)* | Instanciado en `BlockEntityFactory::createBlockEntity`: `make_unique<ChestBlockEntity>(BlockEntityType::EnderChest, "EnderChest", TR_ENDERCHEST_RENDERER, pos)`. |
| 20 | `EndGatewayBlockEntity.{h,cpp}` | `EndGateway` / `TR_ENDGATEWAY_RENDERER` | `Age` (int), `ExitPortal` (ListTag 3 ints), `ExactTeleport` (bool) | `tick(BlockSource&)`: incrementa `mAge`, decrementa `mTeleportCooldown`, `canTeleport(const Entity*, BlockSource&)`, `triggerCooldown(BlockSource&)`, `getParticleAmount(BlockSource&, const BlockPos&)`, `isSpawning()` (`mAge < 200`), `isCoolingDown()` (`mTeleportCooldown > 0`). |
| 21 | `StructureBlockEntity.{h,cpp}` *(completar `.h` y crear `.cpp`)* | `StructureBlock` / `TR_STRUCTUREBLOCK_RENDERER` | `data` (int), `x/y/zStructureOffset`, `x/y/zStructureSize`, `structureName`, `metadata`, `ignoreEntities`, `showAir`, `settingsIntegrity`, `settingsMirror`, `settingsRotation`, `settingsSeed`, `showBoundingBox`, `isPowered` | `enum StructureBlockType { DATA=0, SAVE=1, LOAD=2, CORNER=3 }`, `setPowered(BlockSource&, const BlockPos&, bool)`, `getStructureName()`, `getStructureSize()`, `getStructureOffset()`, `getShowBoundingBox()`. |

### 3.4 Activar `BlockEntityFactory::createBlockEntity()` en `BlockEntity.cpp:50-63`
Completar el `switch (type)` para los **25** `BlockEntityType` (incluyendo `PistonArm` que pasa `blockID == Block::mStickyPiston->mID` a `PistonBlockEntity(pos, isSticky)`!).

---

## Paso 4: Reactivar los 17 Bloques del Grupo B + Hooks 2B pendientes + `BlockTessellator`

### 4.1 Bloques del Grupo B (`handheld/src/common/world/level/block/`)
Descomentar las referencias a sus `BlockEntity` (manteniendo comentadas/guardadas únicamente llamadas a UI screens inexistentes tipo `player.openHopper`/`openDispenser`/`openBrewingStand`/`openBeacon`/`openStructureEditor` o `EventPacket`/`Spawner::spawnItem` si no existen aún — sustituir drops `spawnItem` por `popResource(region, pos, *item)` donde corresponda!):
- `BeaconBlock.cpp`, `BrewingStandBlock.cpp` (`getComparatorSignal`, `onRemove`), `CauldronBlock.cpp` (`use`, `handleRain`, `_spawnCauldronEvent`, `_useInventory`), `ChalkboardBlock.cpp` (`getBlockEntity`, `_getShape`, `getVisualShape`, `getAABB`, `neighborChanged`), `ChestBlock.cpp` (`updateSignalStrength`, `getComparatorSignal`, `onLoaded`, `onRemove`, `getSecondPart`), `DispenserBlock.cpp` (`onLoaded`, `onRemove`, `onRedstoneUpdate`, `getComparatorSignal`, `dispenseFrom`), `DropperBlock.cpp` (`dispenseFrom`), `EnchantingTableBlock.cpp`, `EndGatewayBlock.cpp` (`addCollisionShapes`), `EnderChestBlock.cpp`, `FlowerPotBlock.cpp` (`getFlowerPotEntity`, `use`, `playerWillDestroy`, `onRemove`, `neighborChanged`), `FurnaceBlock.cpp` (`getComparatorSignal`, `onRemove`), `HopperBlock.cpp` (`getHopperBlockEntity`, `_installCircuit`, `onLoaded`, `onRemove`, `onRedstoneUpdate`, `getComparatorSignal`), `ItemFrameBlock.cpp` (`_getItemFrame`, `use`, `attack`, `asItemInstance`, `getComparatorSignal`, `playerWillDestroy`, `spawnResources`), `SkullBlock.cpp` (`asItemInstance`, `_witherSkullTester`, `onRemove`, `_updatedDragonCircuit`, `checkMobSpawn`), `StructureBlock.cpp` (`onLoaded`, `onRedstoneUpdate`, `asItemInstance`).
- Y completar los 4 bloques de 2B que esperaban su `BlockEntity`: `ComparatorBlock.cpp` (`ComparatorBlockEntity`), `PistonBlock.cpp` + `PistonArmBlock.cpp` (`PistonBlockEntity`), `NoteBlock.cpp` (`MusicBlockEntity`), `DaylightDetectorBlock.cpp` (`DaylightDetectorBlockEntity`).

### 4.2 `handheld/src/common/client/renderer/block/BlockTessellator.cpp`
1. `tessellateFlowerPotInWorld()` (`L825-864`): descomentar el bloque `FlowerPotBlockEntity` completo (`#include "world/level/block/entity/FlowerPotBlockEntity.h"`).
2. `tessellateCauldronInWorld()` (`L5357-5373`): consultar `CauldronBlockEntity* cbe = static_cast<CauldronBlockEntity*>(mRegion ? mRegion->getBlockEntity(p) : nullptr)`: si tiene poción (`cbe->getPotionId() >= 0`) o color custom (`cbe->hasCustomColor()`), usar `cbe->getColor()` en lugar de `mWaterColor` (y `CAULDRON_WATER` cuando está teñido/poción).
3. `tessellateStructureVoidInWorld()` (`L5725`): ya activo; verificar `L3977` si aplica.

---

## Paso 5: `BlockEntityRenderDispatcher` + 12 `BlockEntityRenderer` (`USEGUI`)

Crear bajo `handheld/src/common/client/renderer/blockentity/` (añadir en el bloque `if(USEGUI)` de `handheld/src/CMakeLists.txt`):

1. **`BlockEntityRenderer.{h,cpp}`** (clase base):
   - `virtual void render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage = -1) = 0;`
   - `virtual void renderAlpha(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks) {}`
2. **`BlockEntityRenderDispatcher.{h,cpp}`** (`0x0120050d`):
   - Singleton `getInstance()` / `destroyInstance()`, mapa `std::map<BlockEntityRendererId, Unique<BlockEntityRenderer>> mRenderers`.
   - `init()` registra los **12** renderers exactos de `0x0120050d`:
     1. `TR_CHEST_RENDERER` & `TR_ENDERCHEST_RENDERER` → `ChestRenderer` (caja base `14×10×14` + tapa animada con `mOpenness` + pestillo `2×4×1`, doble cofre cuando `isLargeChest() && isMainSubchest()`, texturas `textures/entity/chest/{normal,double_normal,trapped,trapped_double,ender}.png`)
     2. `TR_SIGN_RENDERER` → `SignRenderer` (tablero `24×12×2` + poste `2×14×2` en suelo, orientación 16 pasos / pared, texto 4 líneas)
     3. `TR_MOBSPAWNER_RENDERER` → `MobSpawnerRenderer` (indicador giratorio interior con `mSpin`)
     4. `TR_SKULL_RENDERER` → `SkullBlockRenderer` (cabeza `8×8×8` en 16 rotaciones / pared; Dragon Head con boca animada `mMouthTickCount`; texturas `textures/entity/{skeleton/skeleton,skeleton/wither_skeleton,zombie/zombie,steve,creeper/creeper,dragon/dragon}.png`)
     5. `TR_ENCHANTER_RENDERER` → `EnchantingTableRenderer` (libro flotante y giratorio sobre mesa usando `mOpen`/`mRot`/`mFlip`, textura `textures/entity/enchanting_table_book.png`)
     6. `TR_PISTONARM_RENDERER` → `PistonBlockEntityRenderer` (cabeza de pistón extendiéndose según `getProgress(partialTicks)` en dirección `getFacingDir`)
     7. `TR_ITEMFRAME_RENDERER` → `ItemFrameRenderer` (ítem enmarcado con rotación `45° * rot` sobre la cara del bloque)
     8. `TR_MOVINGBLOCK_RENDERER` → `MovingBlockEntityRenderer` (bloque desplazándose en `getDrawPos(region, partialTicks)`)
     9. `TR_CHALKBOARD_RENDERER` → `ChalkboardRenderer` (tablero 1×1 / 2×1 / 3×2 en `isBaseChalkboard()`)
     10. `TR_BEACON_RENDERER` → `BeaconRenderer` (`renderAlpha`: haz vertical traslúcido hasta `y=256` cuando `levels > 0`, textura `textures/entity/beacon_beam.png`, scroll UV vertical + rotación)
     11. `TR_ENDGATEWAY_RENDERER` → `EndGatewayRenderer` (`renderAlpha`: haz magenta/morado cuando `isSpawning() || isCoolingDown()`)
     12. `TR_STRUCTUREBLOCK_RENDERER` → `StructureBlockRenderer` (caja wireframe de límites `mStructureOffset`..`mStructureSize` cuando `showBoundingBox`)
   - `render(BlockSource& region, BlockEntity& entity, const Vec3& cameraPos, float partialTicks)` y `renderAlpha(...)`.
3. **Integración en `renderer.cpp`**:
   - Inicializar `BlockEntityRenderDispatcher::getInstance().init()` tras cargar texturas/GL.
   - En la pasada de renderizado 3D (tras los chunks opacos y en la pasada transparente para `hasAlphaLayer()`), iterar los `lc->getBlockEntities()` de los chunks visibles cercanos (`dx,dz` en `-3..3`) y despachar `BlockEntityRenderDispatcher::getInstance().render(...)` / `renderAlpha(...)` usando la matriz MVP activa de OpenGL (mismo estilo GL ligero y seguro que `MobManager::render()` y `ProjectileTntSystem`).

### `handheld/src/CMakeLists.txt`
- Añadir `MovingBlock.{cpp,h}`, `PotionBrewing.{cpp,h}`, `BaseMobSpawner.{cpp,h}` y los 21 `BlockEntity` nuevos en el bloque común de `minecraftpe`.
- Añadir `BlockEntityRenderer.{cpp,h}`, `BlockEntityRenderDispatcher.{cpp,h}` y los 12 renderers bajo `common/client/renderer/blockentity/` dentro de `if(USEGUI)`.

---

## Checklist de Verificación para Auditoría 2C
1. `cmake --build build -j$(nproc)` compila con código `0`.
2. `Block::mMovingBlock` es instancia real de `MovingBlock` (ID `250`) y `Block::mStructureVoid` (ID `217`) está registrado.
3. `BlockEntityFactory::createBlockEntity()` cubre los **25** `BlockEntityType` sin `return nullptr` en tipos válidos.
4. Claves NBT 1:1 verificadas en todos los `load`/`save` (especialmente `BaseMobSpawner` 10 claves, `Beacon` `primary`/`secondary`, `PistonArm`, `MovingBlock`, `Cauldron`, `BrewingStand`, `Hopper`, `ItemFrame`, `Skull`, `EndGateway`, `StructureBlock`).
5. `PotionBrewing::initPotionBrewing()` y `BrewingStandBlockEntity::brew()` (`400` ticks, 4 slots) conectados.
6. `PistonBlockEntity::_attachedBlockWalker` respeta el límite de 12 bloques, `Immovable`, `BreakOnPush` y `SlimeBlock`.
7. `BlockTessellator` renderiza plantas en `FlowerPot` y tintes/pociones en `Cauldron`.
8. `BlockEntityRenderDispatcher` registra los 12 renderers y se invoca en `renderer.cpp` sin romper shaders/estados GL.
